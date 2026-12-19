#include "GuiApp.h"
#include "resource.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include <windowsx.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

namespace osim::gui {

// ============================================================
// [L1] 第 1 层：窗口、布局、自绘、按钮、播放、截图
// [L2] 第 2 层：右键进程控制菜单、阻塞/挂起计数
// [L3] 第 3 层：调度算法菜单、时间片、算法对比
// [L4] 第 4 层：同步菜单、P/V 信号量、信号量状态
// [L5] 第 5 层：死锁菜单、银行家算法、资源矩阵与安全序列
// [L6] 第 6 层：内存菜单、分页、页面置换、交换区
// ============================================================

namespace {

std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    int size = WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring toWide(const std::string& text) {
    if (text.empty()) return {};
    int size = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

std::wstring trim(const std::wstring& text) {
    const std::size_t first = text.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) return L"";
    const std::size_t last = text.find_last_not_of(L" \t\r\n");
    return text.substr(first, last - first + 1);
}

bool parseInt(const std::wstring& text, int& value) {
    try {
        std::size_t position = 0;
        int parsed = std::stoi(text, &position);
        if (position != text.size()) return false;
        value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

int GuiApp::run(HINSTANCE instance, int showCommand, bool demoMode,
                const std::wstring& screenshotPath, bool memoryTab,
                bool memoryDemo, bool fileTab, bool threadTab,
                bool deadlockDemo) {

    GuiApp app;
    app.demoMode_ = demoMode;
    app.memoryDemoMode_ = memoryDemo;
    app.threadDemoMode_ = threadTab;
    app.deadlockDemoMode_ = deadlockDemo;
    app.screenshotPath_ = screenshotPath;
    app.bottomTab_ = threadTab ? BottomTab::Thread
                               : (fileTab ? BottomTab::File
                                          : ((memoryTab || memoryDemo)
                                                 ? BottomTab::Memory
                                                 : BottomTab::Gantt));

    if (!app.createWindow(instance, showCommand)) {
        return 1;
    }


    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

int GuiApp::px(int value) const {
    return static_cast<int>(std::lround(value * dpiScale_));
}

bool GuiApp::createWindow(HINSTANCE instance, int showCommand) {
    instance_ = instance;

    HDC screen = GetDC(nullptr);
    dpi_ = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    if (dpi_ <= 0) dpi_ = 96;
    dpiScale_ = static_cast<double>(dpi_) / 96.0;

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = &GuiApp::wndProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = L"OSimGuiWindow";

    HICON largeIcon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_OSIM), IMAGE_ICON, 0, 0,
        LR_DEFAULTSIZE | LR_SHARED));
    HICON smallIcon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_OSIM), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    if (!largeIcon) largeIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!smallIcon) smallIcon = largeIcon;
    windowClass.hIcon = largeIcon;
    windowClass.hIconSm = smallIcon;

    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int workWidth = workArea.right - workArea.left;
    const int workHeight = workArea.bottom - workArea.top;

    RECT frame{0, 0, px(1280), px(800)};
    AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int windowWidth = frame.right - frame.left;
    int windowHeight = frame.bottom - frame.top;
    windowWidth = std::min(windowWidth, workWidth);
    windowHeight = std::min(windowHeight, workHeight);

    const int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    const int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    hwnd_ = CreateWindowExW(
        0,
        L"OSimGuiWindow",
        L"操作系统模拟系统",
        WS_OVERLAPPEDWINDOW,
        (screenWidth - windowWidth) / 2,
        (screenHeight - windowHeight) / 2,
        windowWidth,
        windowHeight,
        nullptr,
        nullptr,
        instance,
        this);

    if (!hwnd_) return false;

    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(largeIcon));
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));

    ShowWindow(hwnd_, showCommand);
    UpdateWindow(hwnd_);

    if (demoMode_) {
        kernel_->advanceTicks(12);

        // [L2] 演示阻塞/挂起：t=13 让 D 上 CPU，然后阻塞 D、挂起 E
        kernel_->advanceTick();
        kernel_->blockProcess(4, BlockReason::Manual, "demo");
        kernel_->suspendProcess(5);

        refreshSnapshot();
        setStatus(L"示例状态：A/B/C 已结束，D 阻塞，E 挂起", color::textSecondary);
        InvalidateRect(hwnd_, nullptr, FALSE);
        UpdateWindow(hwnd_);
    }

    if (!screenshotPath_.empty()) {
        screenshotMode_ = true;
        saveScreenshotBmp(screenshotPath_);
        PostMessage(hwnd_, WM_CLOSE, 0, 0);
    }

    return true;
}

LRESULT CALLBACK GuiApp::wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = static_cast<GuiApp*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }

    auto* self = reinterpret_cast<GuiApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->handleMessage(hwnd, message, wParam, lParam);
}

LRESULT GuiApp::handleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        onCreate();
        return 0;

    // [L3] 顶部“调度”菜单命令
    case WM_COMMAND: {
        const int commandId = LOWORD(wParam);
        if ((commandId >= ID_ALGO_FCFS && commandId <= ID_ALGO_PRIORITY) ||
            (commandId >= ID_QUANTUM_1 && commandId <= ID_QUANTUM_5)) {
            onSchedulerCommand(commandId);
            return 0;
        }
        if (commandId == ID_COMPARE) {
            showSchedulingComparison();
            return 0;
        }
        // [L4] 同步菜单
        if (commandId >= ID_SEM_WAIT_MUTEX && commandId <= ID_BUFFER_STATUS) {
            onSemaphoreCommand(commandId);
            return 0;
        }
        // [L4] 通信菜单
        if (commandId >= ID_MSG_SEND && commandId <= ID_MSG_STATUS) {
            onMessageCommand(commandId);
            return 0;
        }
        // [L5] 死锁菜单
        if (commandId >= ID_RES_INIT && commandId <= ID_RES_STATUS) {
            onResourceCommand(commandId);
            return 0;
        }
        // [L6] 内存菜单
        if (commandId >= ID_MEM_INIT && commandId <= ID_MEM_STATUS) {
            onMemoryCommand(commandId);
            return 0;
        }
        // [L7] 文件菜单
        if (commandId >= ID_FILE_INIT && commandId <= ID_FILE_STATUS) {
            onFileCommand(commandId);
            return 0;
        }
        // [L8] 线程菜单
        if (commandId >= ID_THREAD_CREATE && commandId <= ID_THREAD_STATUS) {
            onThreadCommand(commandId);
            return 0;
        }
        break;
    }

    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            layout(LOWORD(lParam), HIWORD(lParam));
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT paintStruct{};
        HDC hdc = BeginPaint(hwnd, &paintStruct);

        RECT client{};
        GetClientRect(hwnd, &client);

        HDC memoryDc = CreateCompatibleDC(hdc);
        HBITMAP bitmap = CreateCompatibleBitmap(hdc, client.right, client.bottom);
        HGDIOBJ oldBitmap = SelectObject(memoryDc, bitmap);

        paint(memoryDc, client);

        BitBlt(hdc, 0, 0, client.right, client.bottom, memoryDc, 0, 0, SRCCOPY);
        SelectObject(memoryDc, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(memoryDc);
        EndPaint(hwnd, &paintStruct);
        return 0;
    }

    case WM_MOUSEMOVE:
        onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_MOUSELEAVE:
        onMouseLeave();
        return 0;

    case WM_LBUTTONDOWN:
        SetCapture(hwnd);
        onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_LBUTTONUP:
        onMouseUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        ReleaseCapture();
        return 0;

    // [L2] 右键进程行：阻塞 / 唤醒 / 挂起 / 激活
    case WM_RBUTTONUP:
        onRightClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            POINT point{};
            GetCursorPos(&point);
            ScreenToClient(hwnd, &point);
            if (hitTest(point.x, point.y)) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
        break;

    case WM_TIMER:
        if (wParam == kPlayTimerId && playing_) {
            if (!kernel_->hasActiveProcesses()) {
                stopPlay();
                setStatus(L"所有进程已结束", color::textMuted);
            } else {
                kernel_->advanceTick();
                refreshSnapshot();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        break;

    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetTextColor(hdc, color::text);
        SetBkColor(hdc, color::card);
        return reinterpret_cast<LRESULT>(editBrush_);
    }

    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        RECT minimum{0, 0, px(1000), px(680)};
        AdjustWindowRectEx(&minimum, WS_OVERLAPPEDWINDOW, FALSE, 0);
        info->ptMinTrackSize.x = minimum.right - minimum.left;
        info->ptMinTrackSize.y = minimum.bottom - minimum.top;
        return 0;
    }

    case WM_DESTROY:
        onDestroy();
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void GuiApp::onCreate() {
    createFonts();
    createEditControls();

    kernel_ = std::make_unique<Kernel>(config_);
    kernel_->createProcess("A", 5, 1, 0);
    kernel_->createProcess("B", 3, 2, 0);

    if (demoMode_) {
        kernel_->createProcess("C", 4, 1, 0);
        kernel_->createProcess("D", 6, 2, 0);
        kernel_->createProcess("E", 2, 3, 0);
    }

    // [L4] 默认信号量 + 有界缓冲区，供“同步”菜单直接演示
    kernel_->initializeBoundedBuffer(3);

    // [L5] 默认资源：R1=10, R2=5, R3=7；每个进程最大需求 3/2/2
    kernel_->initializeResources({10, 5, 7}, {3, 2, 2});

    // [L6] 默认内存：8 帧 × 4KB，LRU
    kernel_->initializeMemory(8, 4, "LRU");

    // [L7] 默认文件系统：32 个块 × 1KB，预置两个文件
    kernel_->initializeFileSystem(32, 1024);
    kernel_->createFile("readme.txt", 3 * 1024);
    kernel_->createFile("data.bin", 5 * 1024);
    selectedFileName_ = "readme.txt";
    fileCounter_ = 1;

    // [L8] --threads 演示：给前两个进程各加一个线程
    if (threadDemoMode_) {
        int decorated = 0;
        for (const ProcessView& process : kernel_->getProcessView()) {
            if (decorated >= 2) break;
            if (process.processState == ProcessState::Terminated) continue;
            kernel_->createThread(process.processId, "T2");
            ++decorated;
        }
        const ThreadSnapshot threads = kernel_->getThreadSnapshot();
        if (!threads.processes.empty() && !threads.processes[0].threads.empty()) {
            selectedThreadId_ = threads.processes[0].threads[0].threadId;
        }
        kernel_->advanceTick();   // 让 A/T1 进入执行态，截图更直观
    }

    if (memoryDemoMode_) {
        setupMemoryDemo();
    }
    if (deadlockDemoMode_) {
        setupDeadlockDemo();
        setStatus(L"资源状态：t=9，P1~P5 各占 2 个 R1，Available R1=0", color::orange);
    }

    // [L3] 顶部“调度”菜单：算法、时间片、对比
    HMENU menuBar = CreateMenu();
    schedulerMenu_ = CreatePopupMenu();
    AppendMenuW(schedulerMenu_, MF_STRING, ID_ALGO_FCFS, L"FCFS");
    AppendMenuW(schedulerMenu_, MF_STRING, ID_ALGO_RR, L"RR（时间片轮转）");
    AppendMenuW(schedulerMenu_, MF_STRING, ID_ALGO_SJF, L"SJF（短作业优先）");
    AppendMenuW(schedulerMenu_, MF_STRING, ID_ALGO_PRIORITY, L"优先级（数字小优先）");

    quantumMenu_ = CreatePopupMenu();
    for (int quantum = 1; quantum <= 5; ++quantum) {
        AppendMenuW(quantumMenu_, MF_STRING, ID_QUANTUM_1 + quantum - 1,
                    (L"q = " + std::to_wstring(quantum)).c_str());
    }

    AppendMenuW(schedulerMenu_, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(schedulerMenu_, MF_POPUP,
                reinterpret_cast<UINT_PTR>(quantumMenu_), L"RR 时间片");
    AppendMenuW(schedulerMenu_, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(schedulerMenu_, MF_STRING, ID_COMPARE, L"算法对比...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(schedulerMenu_), L"调度");

    // [L4] 顶部“同步”菜单：P/V(mutex/empty/full) + 状态
    HMENU syncMenu = CreatePopupMenu();
    AppendMenuW(syncMenu, MF_STRING, ID_SEM_WAIT_MUTEX, L"P(mutex)");
    AppendMenuW(syncMenu, MF_STRING, ID_SEM_SIGNAL_MUTEX, L"V(mutex)");
    AppendMenuW(syncMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(syncMenu, MF_STRING, ID_SEM_WAIT_EMPTY, L"P(empty)");
    AppendMenuW(syncMenu, MF_STRING, ID_SEM_SIGNAL_EMPTY, L"V(empty)");
    AppendMenuW(syncMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(syncMenu, MF_STRING, ID_SEM_WAIT_FULL, L"P(full)");
    AppendMenuW(syncMenu, MF_STRING, ID_SEM_SIGNAL_FULL, L"V(full)");
    AppendMenuW(syncMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(syncMenu, MF_STRING, ID_PRODUCE_ITEM, L"生产一个物品");
    AppendMenuW(syncMenu, MF_STRING, ID_CONSUME_ITEM, L"消费一个物品");
    AppendMenuW(syncMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(syncMenu, MF_STRING, ID_BUFFER_STATUS, L"信号量 / 缓冲区状态...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(syncMenu), L"同步");

    // [L4] 顶部“通信”菜单：信箱 send/receive
    HMENU messageMenu = CreatePopupMenu();
    AppendMenuW(messageMenu, MF_STRING, ID_MSG_SEND, L"发送测试消息");
    AppendMenuW(messageMenu, MF_STRING, ID_MSG_RECEIVE, L"接收选中进程的消息");
    AppendMenuW(messageMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(messageMenu, MF_STRING, ID_MSG_STATUS, L"信箱状态...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(messageMenu), L"通信");

    // [L5] 顶部“死锁”菜单：银行家算法 / 资源 / 检测
    HMENU resourceMenu = CreatePopupMenu();
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_INIT, L"初始化资源 10/5/7");
    AppendMenuW(resourceMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_REQ_R1, L"申请一个 R1");
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_REQ_R2, L"申请一个 R2");
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_REQ_R3, L"申请一个 R3");
    AppendMenuW(resourceMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_REL_R1, L"释放一个 R1");
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_REL_R2, L"释放一个 R2");
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_REL_R3, L"释放一个 R3");
    AppendMenuW(resourceMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_SAFETY, L"安全性检查...");
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_DETECT, L"死锁检测...");
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_FORCE_R1, L"强制分配一个 R1（构造）");
    AppendMenuW(resourceMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(resourceMenu, MF_STRING, ID_RES_STATUS, L"资源状态...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(resourceMenu), L"死锁");

    // [L6] 顶部“内存”菜单：分页、置换、换出、状态
    HMENU memoryMenu = CreatePopupMenu();
    AppendMenuW(memoryMenu, MF_STRING, ID_MEM_INIT, L"初始化内存 8 帧 / 4KB");
    AppendMenuW(memoryMenu, MF_SEPARATOR, 0, nullptr);

    HMENU readMenu = CreatePopupMenu();
    HMENU writeMenu = CreatePopupMenu();
    for (int page = 0; page < 4; ++page) {
        AppendMenuW(readMenu, MF_STRING, ID_MEM_READ_0 + page,
                    (L"读页 " + std::to_wstring(page)).c_str());
        AppendMenuW(writeMenu, MF_STRING, ID_MEM_ACCESS_0 + page,
                    (L"写页 " + std::to_wstring(page)).c_str());
    }
    AppendMenuW(memoryMenu, MF_POPUP,
                reinterpret_cast<UINT_PTR>(readMenu), L"读页");
    AppendMenuW(memoryMenu, MF_POPUP,
                reinterpret_cast<UINT_PTR>(writeMenu), L"写页");
    AppendMenuW(memoryMenu, MF_SEPARATOR, 0, nullptr);
    HMENU policyMenu = CreatePopupMenu();
    AppendMenuW(policyMenu, MF_STRING, ID_MEM_POLICY_FIFO, L"FIFO");
    AppendMenuW(policyMenu, MF_STRING, ID_MEM_POLICY_LRU, L"LRU");
    AppendMenuW(policyMenu, MF_STRING, ID_MEM_POLICY_CLOCK, L"Clock");
    AppendMenuW(memoryMenu, MF_POPUP,
                reinterpret_cast<UINT_PTR>(policyMenu), L"页面置换算法");
    AppendMenuW(memoryMenu, MF_STRING, ID_MEM_SWAPOUT, L"挂起并换出选中进程");
    AppendMenuW(memoryMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(memoryMenu, MF_STRING, ID_MEM_STATUS, L"内存状态...");
    AppendMenuW(memoryMenu, MF_STRING, ID_MEM_TRANSLATE, L"地址变换示例...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(memoryMenu), L"内存");

    // [L7] 顶部“文件”菜单
    HMENU fileMenu = CreatePopupMenu();
    AppendMenuW(fileMenu, MF_STRING, ID_FILE_INIT, L"初始化文件系统");
    AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(fileMenu, MF_STRING, ID_FILE_CREATE, L"创建示例文件");
    AppendMenuW(fileMenu, MF_STRING, ID_FILE_APPEND, L"追加 1KB");
    AppendMenuW(fileMenu, MF_STRING, ID_FILE_READ, L"读取选中文件...");
    AppendMenuW(fileMenu, MF_STRING, ID_FILE_DELETE, L"删除选中文件");
    AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(fileMenu, MF_STRING, ID_FILE_STATUS, L"文件系统状态...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(fileMenu), L"文件");

    // [L8] 顶部“线程”菜单
    HMENU threadMenu = CreatePopupMenu();
    AppendMenuW(threadMenu, MF_STRING, ID_THREAD_CREATE, L"为选中进程创建线程");
    AppendMenuW(threadMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(threadMenu, MF_STRING, ID_THREAD_TERMINATE, L"终止选中线程");
    AppendMenuW(threadMenu, MF_STRING, ID_THREAD_BLOCK, L"阻塞选中线程");
    AppendMenuW(threadMenu, MF_STRING, ID_THREAD_WAKEUP, L"唤醒选中线程");
    AppendMenuW(threadMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(threadMenu, MF_STRING, ID_THREAD_STATUS, L"线程状态...");
    AppendMenuW(menuBar, MF_POPUP,
                reinterpret_cast<UINT_PTR>(threadMenu), L"线程");
    SetMenu(hwnd_, menuBar);

    if (memoryDemoMode_) {
        setStatus(L"内存状态：M1~M3 已访问页 0~3，可看缺页/置换", color::accent);
    } else {
        setStatus(L"示例进程 A(5)、B(3) 已就绪；可单步或运行。", color::textSecondary);
    }

    RECT client{};
    GetClientRect(hwnd_, &client);
    layout(client.right, client.bottom);
    refreshSnapshot();
    updateAlgorithmMenuChecks();

    SetFocus(edits_[0]);
    SendMessageW(edits_[0], EM_SETSEL, 0, -1);
}

void GuiApp::onDestroy() {
    KillTimer(hwnd_, kPlayTimerId);

    HMENU menu = GetMenu(hwnd_);
    if (menu) {
        SetMenu(hwnd_, nullptr);
        DestroyMenu(menu);
    }
    schedulerMenu_ = nullptr;
    quantumMenu_ = nullptr;

    destroyFonts();
    if (editBrush_) {
        DeleteObject(editBrush_);
        editBrush_ = nullptr;
    }
}

void GuiApp::createFonts() {
    auto makeFont = [&](int pointSize, int weight, const wchar_t* face) {
        return CreateFontW(
            -MulDiv(pointSize, dpi_, 72),
            0,
            0,
            0,
            weight,
            FALSE,
            FALSE,
            FALSE,
            DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE,
            face);
    };

    fontTitle_ = makeFont(font_size::title, FW_BOLD, L"微软雅黑");
    fontSubtitle_ = makeFont(font_size::subtitle, FW_NORMAL, L"微软雅黑");
    fontHeading_ = makeFont(font_size::heading, FW_BOLD, L"微软雅黑");
    fontBody_ = makeFont(font_size::body, FW_NORMAL, L"微软雅黑");
    fontSmall_ = makeFont(font_size::caption, FW_NORMAL, L"微软雅黑");
    fontTableHead_ = makeFont(font_size::tableHead, FW_BOLD, L"微软雅黑");
    fontKpi_ = makeFont(font_size::kpi, FW_BOLD, L"微软雅黑");
    fontMono_ = makeFont(font_size::mono, FW_NORMAL, L"Consolas");

    editBrush_ = CreateSolidBrush(color::card);
}

void GuiApp::destroyFonts() {
    const HFONT fonts[] = {
        fontTitle_, fontSubtitle_, fontHeading_, fontBody_,
        fontSmall_, fontTableHead_, fontKpi_, fontMono_,
    };
    for (HFONT font : fonts) {
        if (font) DeleteObject(font);
    }
    fontTitle_ = nullptr;
    fontSubtitle_ = nullptr;
    fontHeading_ = nullptr;
    fontBody_ = nullptr;
    fontSmall_ = nullptr;
    fontTableHead_ = nullptr;
    fontKpi_ = nullptr;
    fontMono_ = nullptr;
}

void GuiApp::createEditControls() {
    const wchar_t* defaults[4] = {L"A", L"5", L"1", L"0"};
    const DWORD styles[4] = {
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER,
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER,
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER,
    };

    for (int index = 0; index < 4; ++index) {
        edits_[index] = CreateWindowExW(
            0,
            L"EDIT",
            defaults[index],
            styles[index],
            0,
            0,
            10,
            10,
            hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_EDIT_NAME + index)),
            instance_,
            nullptr);

        SendMessageW(edits_[index], WM_SETFONT, reinterpret_cast<WPARAM>(fontBody_), TRUE);
        SendMessageW(edits_[index], EM_SETLIMITTEXT, 32, 0);
        SendMessageW(edits_[index], EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                     MAKELPARAM(px(6), px(6)));
    }
}

std::wstring GuiApp::editText(int index) const {
    const int length = GetWindowTextLengthW(edits_[index]);
    if (length <= 0) return L"";

    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    GetWindowTextW(edits_[index], text.data(), length + 1);
    text.resize(static_cast<std::size_t>(length));
    return text;
}

void GuiApp::layout(int width, int height) {
    if (width <= 0 || height <= 0) return;

    const int margin = px(metrics::margin);
    const int headerHeight = px(metrics::headerHeight);
    const int gap = px(metrics::gap);

    const int contentTop = headerHeight + margin;
    const int contentBottom = height - margin;
    const int contentHeight = std::max(0, contentBottom - contentTop);

    const int bottomHeight = std::clamp(
        static_cast<int>(contentHeight * 0.36), px(220), px(340));
    const int mainHeight = std::max(px(300), contentHeight - bottomHeight - gap);

    const int contentWidth = width - margin * 2;
    const int leftWidth = static_cast<int>(contentWidth * 0.60);
    const int rightWidth = contentWidth - leftWidth - gap;
    const int rightX = margin + leftWidth + gap;

    const int controlHeight = px(132);
    const int statsHeight = px(84);
    const int createHeight = std::max(
        px(140), mainHeight - controlHeight - statsHeight - gap * 2);

    processCard_ = {margin, contentTop, margin + leftWidth, contentTop + mainHeight};

    createCard_ = {rightX, contentTop, rightX + rightWidth, contentTop + createHeight};
    controlCard_ = {rightX, createCard_.bottom + gap, rightX + rightWidth,
                    createCard_.bottom + gap + controlHeight};
    statsCard_ = {rightX, controlCard_.bottom + gap, rightX + rightWidth,
                  contentTop + mainHeight};

    bottomCard_ = {margin, contentTop + mainHeight + gap, margin + contentWidth, contentBottom};
    const int tabHeight = px(38);
    bottomContent_ = {bottomCard_.left, bottomCard_.top + tabHeight,
                      bottomCard_.right, bottomCard_.bottom};
    const int fileListWidth =
        static_cast<int>((bottomContent_.right - bottomContent_.left) * 0.42);
    fileListRect_ = {bottomContent_.left + px(16), bottomContent_.top + px(38),
                     bottomContent_.left + px(16) + fileListWidth,
                     bottomContent_.bottom - px(16)};
    threadListRect_ = fileListRect_;   // [L8] 与文件列表共用左侧区域
    ganttCard_ = bottomContent_;
    traceCard_ = bottomContent_;

    updateEditLayout();
    buildButtons();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void GuiApp::updateEditLayout() {
    if (!edits_[0]) return;

    const bool compact = (createCard_.bottom - createCard_.top) < px(180);
    const int pad = px(16);
    const int fieldGap = px(12);
    const int editHeight = px(26);

    const int cardWidth = createCard_.right - createCard_.left;
    const int fieldWidth = (cardWidth - pad * 2 - fieldGap) / 2;

    const int row1Label = createCard_.top + (compact ? px(30) : px(38));
    const int row2Label = createCard_.top + (compact ? px(68) : px(86));
    const int edit1Top = row1Label + px(15);
    const int edit2Top = row2Label + px(15);

    editRects_[0] = {createCard_.left + pad, edit1Top,
                     createCard_.left + pad + fieldWidth, edit1Top + editHeight};
    editRects_[1] = {editRects_[0].right + fieldGap, edit1Top,
                     editRects_[0].right + fieldGap + fieldWidth, edit1Top + editHeight};
    editRects_[2] = {createCard_.left + pad, edit2Top,
                     createCard_.left + pad + fieldWidth, edit2Top + editHeight};
    editRects_[3] = {editRects_[2].right + fieldGap, edit2Top,
                     editRects_[2].right + fieldGap + fieldWidth, edit2Top + editHeight};

    for (int index = 0; index < 4; ++index) {
        const RECT& rect = editRects_[index];
        MoveWindow(edits_[index], rect.left, rect.top, rect.right - rect.left,
                   rect.bottom - rect.top, TRUE);
    }
}

void GuiApp::buildButtons() {
    buttons_.clear();

    // [L6] 底部三个可视化页签
    {
        const int tabWidth = px(96);
        const int tabHeight = px(26);
        const int tabGap = px(6);
        const int tabTop = bottomCard_.top + px(7);
        const int tabLeft = bottomCard_.left + px(14);
        buttons_.push_back({ID_TAB_GANTT, L"甘特图",
                            {tabLeft, tabTop, tabLeft + tabWidth, tabTop + tabHeight},
                            bottomTab_ == BottomTab::Gantt, false, true, false, false});
        buttons_.push_back({ID_TAB_TRACE, L"最近事件",
                            {tabLeft + tabWidth + tabGap, tabTop,
                             tabLeft + tabWidth * 2 + tabGap, tabTop + tabHeight},
                            bottomTab_ == BottomTab::Trace, false, true, false, false});
        buttons_.push_back({ID_TAB_MEMORY, L"内存",
                            {tabLeft + (tabWidth + tabGap) * 2, tabTop,
                             tabLeft + tabWidth * 3 + tabGap * 2, tabTop + tabHeight},
                            bottomTab_ == BottomTab::Memory, false, true, false, false});
        buttons_.push_back({ID_TAB_FILE, L"文件",
                            {tabLeft + (tabWidth + tabGap) * 3, tabTop,
                             tabLeft + tabWidth * 4 + tabGap * 3, tabTop + tabHeight},
                            bottomTab_ == BottomTab::File, false, true, false, false});
        buttons_.push_back({ID_TAB_THREAD, L"线程",
                            {tabLeft + (tabWidth + tabGap) * 4, tabTop,
                             tabLeft + tabWidth * 5 + tabGap * 4, tabTop + tabHeight},
                            bottomTab_ == BottomTab::Thread, false, true, false, false});
    }

    // 创建进程
    {
        const int pad = px(16);
        const int width = px(120);
        const int height = px(30);
        RECT rect{createCard_.right - pad - width, createCard_.bottom - px(38),
                  createCard_.right - pad, createCard_.bottom - px(8)};
        buttons_.push_back({ID_CREATE, L"创建进程", rect, true, false, true, false, false});
    }

    bool canTerminate = false;
    if (selectedProcessId_ >= 0) {
        for (const ProcessView& process : snapshot_.processes) {
            if (process.processId == selectedProcessId_ &&
                process.processState != ProcessState::Terminated) {
                canTerminate = true;
                break;
            }
        }
    }

    const int pad = px(16);
    const int gap = px(8);
    const int height = px(30);
    const int innerWidth = (controlCard_.right - controlCard_.left) - pad * 2;
    const int row1Y = controlCard_.top + px(38);

    const int width1 = (innerWidth - gap * 2) / 3;
    buttons_.push_back({ID_STEP, L"单步", {controlCard_.left + pad, row1Y,
                                           controlCard_.left + pad + width1, row1Y + height},
                        false, false, true, false, false});
    buttons_.push_back({ID_RUN_TEN, L"运行 10", {controlCard_.left + pad + width1 + gap, row1Y,
                                                 controlCard_.left + pad + width1 * 2 + gap,
                                                 row1Y + height},
                        true, false, true, false, false});
    buttons_.push_back({ID_PLAY, playing_ ? L"暂停" : L"播放",
                        {controlCard_.left + pad + width1 * 2 + gap * 2, row1Y,
                         controlCard_.left + pad + width1 * 3 + gap * 2, row1Y + height},
                        false, false, true, false, false});

    const int row2Y = row1Y + height + gap;
    const int width2 = (innerWidth - gap) / 2;
    buttons_.push_back({ID_TERMINATE, L"终止选中",
                        {controlCard_.left + pad, row2Y,
                         controlCard_.left + pad + width2, row2Y + height},
                        false, true, canTerminate, false, false});
    buttons_.push_back({ID_RESET, L"重置",
                        {controlCard_.left + pad + width2 + gap, row2Y,
                         controlCard_.left + pad + width2 * 2 + gap, row2Y + height},
                        false, false, true, false, false});
}

void GuiApp::refreshSnapshot() {
    snapshot_.tick = kernel_->getCurrentTick();
    snapshot_.runningProcessId = kernel_->getRunningProcessId();
    snapshot_.runningProcessName =
        snapshot_.runningProcessId >= 0 ? kernel_->getProcessName(snapshot_.runningProcessId) : "";
    snapshot_.readyCount = kernel_->getReadyCount();
    snapshot_.blockedCount = kernel_->getBlockedCount();       // [L2]
    snapshot_.suspendedCount = kernel_->getSuspendedCount();   // [L2]
    snapshot_.processes = kernel_->getProcessView();
    snapshot_.totalCount = snapshot_.processes.size();
    snapshot_.statistics = kernel_->getStatistics();
    snapshot_.completedCount = snapshot_.statistics.size();
    snapshot_.cpuUtilization = kernel_->getCpuUtilization();
    snapshot_.hasActive = kernel_->hasActiveProcesses();
    snapshot_.schedulerName = kernel_->getSchedulerName();   // [L3]
    snapshot_.timeQuantum = kernel_->getTimeQuantum();       // [L3]
    snapshot_.dispatchCount = kernel_->getTotalDispatchCount();  // [L3]
    snapshot_.semaphores = kernel_->getSemaphoreViews();     // [L4]
    snapshot_.bufferSize = kernel_->getBufferSize();         // [L4]
    snapshot_.bufferCapacity = kernel_->getBufferCapacity(); // [L4]
    snapshot_.bufferItems = kernel_->getBufferItems();       // [L4]
    snapshot_.resources = kernel_->getResourceSnapshot();     // [L5]
    snapshot_.memory = kernel_->getMemorySnapshot();          // [L6]
    snapshot_.files = kernel_->getFileSnapshot();             // [L7]
    snapshot_.threads = kernel_->getThreadSnapshot();         // [L8]
    snapshot_.timeline = kernel_->getTimeline();
    snapshot_.trace = kernel_->getTraceRecords();

    if (selectedProcessId_ >= 0) {
        bool found = false;
        for (const ProcessView& process : snapshot_.processes) {
            if (process.processId == selectedProcessId_) {
                found = true;
                break;
            }
        }
        if (!found) selectedProcessId_ = -1;
    }

    if (!selectedFileName_.empty()) {
        bool found = false;
        for (const FileView& file : snapshot_.files.files) {
            if (file.name == selectedFileName_) {
                found = true;
                break;
            }
        }
        if (!found) selectedFileName_.clear();
    }

    if (selectedThreadId_ >= 0) {
        bool found = false;
        for (const ProcessThreadView& process : snapshot_.threads.processes) {
            for (const ThreadView& thread : process.threads) {
                if (thread.threadId == selectedThreadId_) found = true;
            }
        }
        if (!found) selectedThreadId_ = -1;
    }
}

void GuiApp::paint(HDC hdc, const RECT& client) {
    refreshSnapshot();

    HBRUSH background = CreateSolidBrush(color::background);
    FillRect(hdc, &client, background);
    DeleteObject(background);

    drawDashboard(hdc, client);
}

void GuiApp::drawDashboard(HDC hdc, const RECT& client) {
    drawHeader(hdc, client);
    drawProcessCard(hdc, processCard_);
    drawCreateCard(hdc, createCard_);
    drawControlCard(hdc, controlCard_);
    drawStatsCard(hdc, statsCard_);

    // [L6] 底部整块卡片 + 三个页签，内容区共用一个卡片
    drawCardShell(hdc, bottomCard_);
    if (bottomTab_ == BottomTab::Gantt) {
        drawGanttCard(hdc, bottomContent_, false);
    } else if (bottomTab_ == BottomTab::Trace) {
        drawTraceCard(hdc, bottomContent_, false);
    } else if (bottomTab_ == BottomTab::Memory) {
        drawMemoryCard(hdc, bottomContent_);
    } else if (bottomTab_ == BottomTab::File) {
        drawFileCard(hdc, bottomContent_);   // [L7]
    } else {
        drawThreadCard(hdc, bottomContent_); // [L8]
    }

    for (const UiButton& button : buttons_) {
        drawButton(hdc, button);
    }
}

void GuiApp::onButton(int id) {
    switch (id) {
    case ID_TAB_GANTT:
        bottomTab_ = BottomTab::Gantt;
        break;

    case ID_TAB_TRACE:
        bottomTab_ = BottomTab::Trace;
        break;

    case ID_TAB_MEMORY:
        bottomTab_ = BottomTab::Memory;
        break;

    case ID_TAB_FILE:
        bottomTab_ = BottomTab::File;
        break;

    case ID_TAB_THREAD:
        bottomTab_ = BottomTab::Thread;
        break;

    case ID_CREATE:
        createProcessFromForm();
        break;

    case ID_STEP:
        if (!kernel_->hasActiveProcesses()) {
            setStatus(L"没有可运行的进程", color::textMuted);
        } else {
            kernel_->advanceTick();
            setStatus(L"已推进 1 tick，当前 t=" + std::to_wstring(kernel_->getCurrentTick()),
                      color::green);
        }
        break;

    case ID_RUN_TEN:
        if (!kernel_->hasActiveProcesses()) {
            setStatus(L"没有可运行的进程", color::textMuted);
        } else {
            const TickCount before = kernel_->getCurrentTick();
            kernel_->advanceTicks(10);
            const TickCount advanced = kernel_->getCurrentTick() - before;
            setStatus(L"已推进 " + std::to_wstring(advanced) + L" tick，当前 t=" +
                          std::to_wstring(kernel_->getCurrentTick()),
                      color::green);
        }
        break;

    case ID_PLAY:
        togglePlay();
        break;

    case ID_TERMINATE:
        terminateSelected();
        break;

    case ID_RESET:
        resetKernel();
        break;

    default:
        break;
    }

    refreshSnapshot();
    buildButtons();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void GuiApp::createProcessFromForm() {
    const std::wstring name = trim(editText(0));
    int burst = 0;
    int priority = 0;
    int memory = 0;

    if (name.empty()) {
        setStatus(L"进程名不能为空", color::red);
        return;
    }
    if (!parseInt(editText(1), burst) || burst <= 0) {
        setStatus(L"总需 CPU 必须是正整数", color::red);
        return;
    }
    if (!parseInt(editText(2), priority)) {
        setStatus(L"优先级必须是整数", color::red);
        return;
    }
    if (!parseInt(editText(3), memory) || memory < 0) {
        setStatus(L"内存必须是 0 或正整数", color::red);
        return;
    }

    const ProcessId processId = kernel_->createProcess(toUtf8(name), burst, priority, memory);
    if (processId < 0) {
        setStatus(L"创建失败", color::red);
        return;
    }

    selectedProcessId_ = processId;
    setStatus(L"已创建 P" + std::to_wstring(processId) + L"（" + name + L"）", color::green);

    SetFocus(edits_[0]);
    SendMessageW(edits_[0], EM_SETSEL, 0, -1);
}

void GuiApp::terminateSelected() {
    if (selectedProcessId_ < 0) {
        setStatus(L"请先在进程表里选中一个进程", color::textMuted);
        return;
    }

    const ProcessId processId = selectedProcessId_;
    if (kernel_->terminateProcess(processId)) {
        setStatus(L"已终止 P" + std::to_wstring(processId), color::red);
        selectedProcessId_ = -1;
        if (!kernel_->hasActiveProcesses()) {
            stopPlay();
        }
    } else {
        setStatus(L"进程不存在或已经终止", color::red);
    }
}

void GuiApp::resetKernel() {
    stopPlay();
    kernel_ = std::make_unique<Kernel>(config_);
    kernel_->initializeBoundedBuffer(config_.bufferCapacity);   // [L4]
    kernel_->initializeResources({10, 5, 7}, {3, 2, 2});        // [L5]
    kernel_->initializeMemory(8, 4, "LRU");                    // [L6]
    kernel_->initializeFileSystem(32, 1024);                    // [L7]
    kernel_->createFile("readme.txt", 3 * 1024);
    kernel_->createFile("data.bin", 5 * 1024);
    selectedFileName_ = "readme.txt";
    fileCounter_ = 1;
    producedItemCounter_ = 0;                                  // [L4]
    selectedProcessId_ = -1;
    setStatus(L"已重置，可以创建新进程", color::textSecondary);
}

void GuiApp::togglePlay() {
    if (playing_) {
        stopPlay();
        return;
    }

    if (!kernel_->hasActiveProcesses()) {
        setStatus(L"没有可运行的进程", color::textMuted);
        return;
    }

    playing_ = true;
    SetTimer(hwnd_, kPlayTimerId, 250, nullptr);
    setStatus(L"自动运行中，每 250ms 推进 1 tick", color::accent);
    buildButtons();
}

void GuiApp::stopPlay() {
    if (!playing_) return;
    playing_ = false;
    KillTimer(hwnd_, kPlayTimerId);
    buildButtons();
}

void GuiApp::setStatus(const std::wstring& text, COLORREF color) {
    statusText_ = text;
    statusColor_ = color;
}

UiButton* GuiApp::hitTest(int x, int y) {
    const POINT point{x, y};
    for (UiButton& button : buttons_) {
        if (PtInRect(&button.rect, point)) return &button;
    }
    return nullptr;
}

void GuiApp::onMouseMove(int x, int y) {
    UiButton* hovered = hitTest(x, y);
    bool changed = false;

    for (UiButton& button : buttons_) {
        const bool hover = (&button == hovered) && button.enabled;
        if (button.hover != hover) {
            button.hover = hover;
            changed = true;
        }
    }

    SetCursor(LoadCursorW(nullptr, hovered && hovered->enabled ? IDC_HAND : IDC_ARROW));

    if (!trackingMouse_) {
        TRACKMOUSEEVENT track{};
        track.cbSize = sizeof(track);
        track.dwFlags = TME_LEAVE;
        track.hwndTrack = hwnd_;
        TrackMouseEvent(&track);
        trackingMouse_ = true;
    }

    if (changed) InvalidateRect(hwnd_, nullptr, FALSE);
}

void GuiApp::onMouseLeave() {
    trackingMouse_ = false;
    bool changed = false;
    for (UiButton& button : buttons_) {
        if (button.hover) {
            button.hover = false;
            changed = true;
        }
    }
    if (changed) InvalidateRect(hwnd_, nullptr, FALSE);
}

void GuiApp::onMouseDown(int x, int y) {
    UiButton* button = hitTest(x, y);
    if (button && button->enabled) {
        button->pressed = true;
        InvalidateRect(hwnd_, &button->rect, FALSE);
        return;
    }

    onTableClick(x, y);
}

void GuiApp::onMouseUp(int x, int y) {
    UiButton* clicked = nullptr;
    for (UiButton& button : buttons_) {
        if (button.pressed) {
            button.pressed = false;
            if (PtInRect(&button.rect, POINT{x, y}) && button.enabled) {
                clicked = &button;
            }
            InvalidateRect(hwnd_, &button.rect, FALSE);
        }
    }

    if (clicked) {
        onButton(clicked->id);
    }
}

void GuiApp::onTableClick(int x, int y) {
    const POINT point{x, y};

    // [L7] “文件”页签：点击文件列表选文件
    if (bottomTab_ == BottomTab::File && PtInRect(&fileListRect_, point)) {
        const int rowTop = fileListRect_.top + px(26);
        const int rowHeight = px(26);
        if (y < rowTop) return;
        const int index = (y - rowTop) / rowHeight;
        if (index < 0 ||
            index >= static_cast<int>(snapshot_.files.files.size())) {
            return;
        }
        selectedFileName_ =
            snapshot_.files.files[static_cast<std::size_t>(index)].name;
        setStatus(L"已选中文件 " + toWide(selectedFileName_), color::textSecondary);
        buildButtons();
        InvalidateRect(hwnd_, &bottomCard_, FALSE);
        return;
    }

    // [L8] “线程”页签：点击线程列表选线程
    if (bottomTab_ == BottomTab::Thread && PtInRect(&threadListRect_, point)) {
        const int rowTop = threadListRect_.top + px(26);
        const int rowHeight = px(26);
        if (y < rowTop) return;
        const int index = (y - rowTop) / rowHeight;

        int flatIndex = 0;
        for (const ProcessThreadView& process : snapshot_.threads.processes) {
            for (const ThreadView& thread : process.threads) {
                if (flatIndex == index) {
                    selectedThreadId_ = thread.threadId;
                    setStatus(L"已选中线程 " + toWide(thread.name),
                              color::textSecondary);
                    buildButtons();
                    InvalidateRect(hwnd_, &bottomCard_, FALSE);
                    return;
                }
                ++flatIndex;
            }
        }
        return;
    }

    if (!PtInRect(&processCard_, point)) return;

    const int pad = px(16);
    const int headerTop = processCard_.top + px(42);
    const int rowTop = headerTop + px(26);
    const int rowHeight = snapshot_.processes.size() > 5 ? px(22) : px(28);

    if (y < rowTop) return;

    const int index = (y - rowTop) / rowHeight;
    if (index < 0 || index >= static_cast<int>(snapshot_.processes.size())) return;

    selectedProcessId_ = snapshot_.processes[static_cast<std::size_t>(index)].processId;
    setStatus(L"已选中 P" + std::to_wstring(selectedProcessId_), color::textSecondary);
    buildButtons();
    InvalidateRect(hwnd_, &processCard_, FALSE);
}

// [L2] 右键进程行，按当前状态启用/禁用四个原语
void GuiApp::onRightClick(int x, int y) {
    const POINT point{x, y};
    if (!PtInRect(&processCard_, point)) return;

    onTableClick(x, y);
    if (selectedProcessId_ < 0) return;

    refreshSnapshot();

    ProcessState state = ProcessState::Terminated;
    bool found = false;
    for (const ProcessView& process : snapshot_.processes) {
        if (process.processId == selectedProcessId_) {
            state = process.processState;
            found = true;
            break;
        }
    }
    if (!found) return;

    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING, ID_PROCESS_BLOCK, L"阻塞");
    AppendMenuW(menu, MF_STRING, ID_PROCESS_WAKEUP, L"唤醒");
    AppendMenuW(menu, MF_STRING, ID_PROCESS_SUSPEND, L"挂起");
    AppendMenuW(menu, MF_STRING, ID_PROCESS_ACTIVATE, L"激活");

    auto enable = [&](int id, bool enabled) {
        EnableMenuItem(menu, id, MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
    };
    enable(ID_PROCESS_BLOCK, state == ProcessState::Running);
    enable(ID_PROCESS_WAKEUP,
           state == ProcessState::Blocked || state == ProcessState::BlockedSuspend);
    enable(ID_PROCESS_SUSPEND,
           state == ProcessState::Ready || state == ProcessState::Running ||
               state == ProcessState::Blocked);
    enable(ID_PROCESS_ACTIVATE,
           state == ProcessState::ReadySuspend || state == ProcessState::BlockedSuspend);

    POINT cursor{};
    GetCursorPos(&cursor);
    const int command = TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
        cursor.x, cursor.y, 0, hwnd_, nullptr);

    DestroyMenu(menu);
    if (command) onProcessAction(command);
}

// [L2] 执行右键菜单命令
void GuiApp::onProcessAction(int commandId) {
    if (selectedProcessId_ < 0) return;
    const ProcessId processId = selectedProcessId_;

    bool ok = false;
    switch (commandId) {
    case ID_PROCESS_BLOCK:
        ok = kernel_->blockProcess(processId, BlockReason::Manual, "GUI");
        setStatus(ok ? L"已阻塞 P" + std::to_wstring(processId)
                     : L"只有正在运行的进程才能主动阻塞",
                  ok ? color::orange : color::red);
        break;

    case ID_PROCESS_WAKEUP:
        ok = kernel_->wakeupProcess(processId);
        setStatus(ok ? L"已唤醒 P" + std::to_wstring(processId)
                     : L"进程不在阻塞态",
                  ok ? color::green : color::red);
        break;

    case ID_PROCESS_SUSPEND:
        ok = kernel_->suspendProcess(processId);
        setStatus(ok ? L"已挂起 P" + std::to_wstring(processId)
                     : L"当前状态不能挂起",
                  ok ? color::orange : color::red);
        break;

    case ID_PROCESS_ACTIVATE:
        ok = kernel_->activateProcess(processId);
        setStatus(ok ? L"已激活 P" + std::to_wstring(processId)
                     : L"进程不在挂起态",
                  ok ? color::green : color::red);
        break;

    default:
        return;
    }

    refreshSnapshot();
    buildButtons();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// [L3] 切换算法或时间片
void GuiApp::onSchedulerCommand(int commandId) {
    if (commandId >= ID_QUANTUM_1 && commandId <= ID_QUANTUM_5) {
        const int quantum = commandId - ID_QUANTUM_1 + 1;
        kernel_->setTimeQuantum(quantum);
        setStatus(L"RR 时间片已设置为 " + std::to_wstring(quantum),
                  color::textSecondary);
    } else {
        const char* algorithm = nullptr;
        switch (commandId) {
        case ID_ALGO_FCFS:     algorithm = "fcfs"; break;
        case ID_ALGO_RR:       algorithm = "rr"; break;
        case ID_ALGO_SJF:      algorithm = "sjf"; break;
        case ID_ALGO_PRIORITY: algorithm = "priority"; break;
        default: return;
        }

        if (kernel_->setScheduler(algorithm)) {
            const std::string name = kernel_->getSchedulerName();
            setStatus(L"调度算法已切换为 " + std::wstring(name.begin(), name.end()),
                      color::accent);
        } else {
            setStatus(L"调度算法切换失败", color::red);
        }
    }

    refreshSnapshot();
    buildButtons();
    updateAlgorithmMenuChecks();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// [L3] 在消息框里展示四种算法的同一组进程对比
void GuiApp::showSchedulingComparison() {
    const std::vector<SchedulingComparison> rows = kernel_->compareSchedulers();
    if (rows.empty()) {
        MessageBoxW(hwnd_, L"还没有进程，先在右侧创建几个。",
                    L"调度算法对比", MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wostringstream text;
    text << L"同一组进程在四种算法下的结果\n\n";
    text << L"算法        平均周转   平均带权   平均等待   调度次数\n";
    text << L"----------------------------------------------------\n";
    for (const SchedulingComparison& row : rows) {
        text << std::left << std::setw(12)
             << std::wstring(row.algorithm.begin(), row.algorithm.end())
             << std::fixed << std::setprecision(2)
             << std::setw(10) << row.averageTurnaround
             << std::setw(10) << row.averageWeightedTurnaround
             << std::setw(10) << row.averageWait
             << std::setw(8) << row.dispatchCount << L"\n";
    }

    MessageBoxW(hwnd_, text.str().c_str(), L"调度算法对比",
                MB_OK | MB_ICONINFORMATION);
}

// [L3] 菜单单选项跟随当前算法/时间片
void GuiApp::updateAlgorithmMenuChecks() {
    if (!schedulerMenu_) return;

    int algorithmId = ID_ALGO_FCFS;
    if (snapshot_.schedulerName.rfind("RR", 0) == 0) {
        algorithmId = ID_ALGO_RR;
    } else if (snapshot_.schedulerName.rfind("SJF", 0) == 0) {
        algorithmId = ID_ALGO_SJF;
    } else if (snapshot_.schedulerName.rfind("PRIO", 0) == 0) {
        algorithmId = ID_ALGO_PRIORITY;
    }
    CheckMenuRadioItem(schedulerMenu_, ID_ALGO_FCFS, ID_ALGO_PRIORITY,
                       algorithmId, MF_BYCOMMAND);

    if (quantumMenu_) {
        const int quantum = std::clamp(snapshot_.timeQuantum, 1, 5);
        CheckMenuRadioItem(quantumMenu_, ID_QUANTUM_1, ID_QUANTUM_5,
                           ID_QUANTUM_1 + quantum - 1, MF_BYCOMMAND);
    }
}

// [L4] 同步菜单：P/V、生产者-消费者、查看信号量
void GuiApp::onSemaphoreCommand(int commandId) {
    if (commandId == ID_SEM_STATUS || commandId == ID_BUFFER_STATUS) {
        showSemaphoreStatus();
        return;
    }

    if (commandId == ID_PRODUCE_ITEM || commandId == ID_CONSUME_ITEM) {
        if (selectedProcessId_ < 0) {
            setStatus(L"先在进程表里选中一个正在运行的进程", color::red);
            refreshSnapshot();
            buildButtons();
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }

        auto stateOf = [&](ProcessId processId) {
            for (const ProcessView& process : kernel_->getProcessView()) {
                if (process.processId == processId) return process.processState;
            }
            return ProcessState::Terminated;
        };

        if (commandId == ID_PRODUCE_ITEM) {
            const std::string item = "item-" + std::to_string(producedItemCounter_ + 1);
            const bool ok = kernel_->produce(selectedProcessId_, item);
            const ProcessState state = stateOf(selectedProcessId_);

            if (!ok) {
                setStatus(L"生产失败：进程不在执行态，或缓冲区尚未初始化", color::red);
            } else if (state != ProcessState::Running) {
                setStatus(L"缓冲区满，P" + std::to_wstring(selectedProcessId_) +
                              L" 已阻塞在 empty 上",
                          color::orange);
            } else {
                ++producedItemCounter_;
                setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" 生产 " +
                              std::wstring(item.begin(), item.end()),
                          color::green);
            }
        } else {
            std::string item;
            const bool ok = kernel_->consume(selectedProcessId_, &item);
            const ProcessState state = stateOf(selectedProcessId_);

            if (!ok) {
                setStatus(L"消费失败：进程不在执行态，或缓冲区尚未初始化", color::red);
            } else if (state != ProcessState::Running) {
                setStatus(L"缓冲区空，P" + std::to_wstring(selectedProcessId_) +
                              L" 已阻塞在 full 上",
                          color::orange);
            } else {
                setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" 消费 " +
                              std::wstring(item.begin(), item.end()),
                          color::accent);
            }
        }

        refreshSnapshot();
        buildButtons();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    const char* name = nullptr;
    bool isWait = false;
    switch (commandId) {
    case ID_SEM_WAIT_MUTEX:   name = "mutex"; isWait = true; break;
    case ID_SEM_SIGNAL_MUTEX: name = "mutex"; isWait = false; break;
    case ID_SEM_WAIT_EMPTY:   name = "empty"; isWait = true; break;
    case ID_SEM_SIGNAL_EMPTY: name = "empty"; isWait = false; break;
    case ID_SEM_WAIT_FULL:    name = "full"; isWait = true; break;
    case ID_SEM_SIGNAL_FULL:  name = "full"; isWait = false; break;
    default: return;
    }

    if (isWait) {
        if (selectedProcessId_ < 0) {
            setStatus(L"先在进程表里选中一个正在运行的进程", color::red);
        } else if (kernel_->semaphoreWait(selectedProcessId_, name)) {
            setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" P(" +
                          std::wstring(name, name + std::strlen(name)) + L")",
                      color::orange);
        } else {
            setStatus(L"P 失败：进程不在执行态，或信号量不存在", color::red);
        }
    } else {
        if (kernel_->semaphoreSignal(name)) {
            setStatus(L"V(" + std::wstring(name, name + std::strlen(name)) + L")",
                      color::green);
        } else {
            setStatus(L"信号量不存在", color::red);
        }
    }

    refreshSnapshot();
    buildButtons();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// [L4] 消息框展示信号量值 + 等待队列
void GuiApp::showSemaphoreStatus() {
    const std::vector<SemaphoreView> views = kernel_->getSemaphoreViews();
    if (views.empty()) {
        MessageBoxW(hwnd_, L"还没有信号量。", L"信号量状态",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wostringstream text;
    text << L"名称        值     等待队列\n";
    text << L"--------------------------------\n";
    for (const SemaphoreView& view : views) {
        text << std::left << std::setw(12)
             << std::wstring(view.name.begin(), view.name.end())
             << std::setw(6) << view.value;

        if (view.waitingProcessIds.empty()) {
            text << L"（空）";
        } else {
            for (ProcessId processId : view.waitingProcessIds) {
                text << L"P" << processId << L" ";
            }
        }
        text << L"\n";
    }

    const std::vector<std::string> items = kernel_->getBufferItems();
    text << L"\n缓冲区 " << kernel_->getBufferSize() << L"/"
         << kernel_->getBufferCapacity() << L"：";
    if (items.empty()) {
        text << L"（空）";
    } else {
        for (const std::string& item : items) {
            text << std::wstring(item.begin(), item.end()) << L" ";
        }
    }
    text << L"\n";

    MessageBoxW(hwnd_, text.str().c_str(), L"信号量 / 缓冲区状态",
                MB_OK | MB_ICONINFORMATION);
}

// [L5] 死锁菜单：资源请求/释放、安全检查、检测、状态
void GuiApp::onResourceCommand(int commandId) {
    if (commandId == ID_RES_INIT) {
        kernel_->initializeResources({10, 5, 7}, {3, 2, 2});
        setStatus(L"资源已初始化：R1=10 R2=5 R3=7", color::accent);
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (commandId == ID_RES_STATUS) {
        showResourceStatus();
        return;
    }
    if (commandId == ID_RES_SAFETY) {
        showSafetyCheck();
        return;
    }
    if (commandId == ID_RES_DETECT) {
        showDeadlockDetection();
        return;
    }

    if (selectedProcessId_ < 0) {
        setStatus(L"先在进程表里选中一个正在运行的进程", color::red);
        return;
    }

    const wchar_t* resourceNames[] = {L"R1", L"R2", L"R3"};
    std::vector<int> request(3, 0);

    if (commandId == ID_RES_FORCE_R1) {
        request[0] = 1;
        const ResourceRequestResult result =
            kernel_->requestResources(selectedProcessId_, request, true);
        if (result == ResourceRequestResult::Granted) {
            const bool safe = kernel_->checkResourceSafety().safe;
            setStatus(L"已强制分配 R1；系统" + std::wstring(safe ? L"仍安全" : L"已不安全"),
                      safe ? color::orange : color::red);
        } else {
            setStatus(L"强制分配失败：资源不足或进程不在执行态", color::red);
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (commandId >= ID_RES_REQ_R1 && commandId <= ID_RES_REQ_R3) {
        const int index = commandId - ID_RES_REQ_R1;
        request[index] = 1;

        const ResourceRequestResult result =
            kernel_->requestResources(selectedProcessId_, request);
        switch (result) {
        case ResourceRequestResult::Granted:
            setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" 获得 " +
                          resourceNames[index] + L"；系统安全",
                      color::green);
            break;
        case ResourceRequestResult::Unsafe:
            setStatus(L"银行家拒绝：分配后不安全，已回滚", color::red);
            break;
        case ResourceRequestResult::Denied:
            setStatus(L"拒绝：超过 need 或当前 available", color::orange);
            break;
        case ResourceRequestResult::Invalid:
            setStatus(L"资源未初始化，或进程不在执行态", color::red);
            break;
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (commandId >= ID_RES_REL_R1 && commandId <= ID_RES_REL_R3) {
        const int index = commandId - ID_RES_REL_R1;
        request[index] = 1;

        if (kernel_->releaseResources(selectedProcessId_, request)) {
            setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" 释放 " +
                          resourceNames[index],
                      color::accent);
        } else {
            setStatus(L"释放失败：进程没有持有该资源", color::red);
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// [L5] 资源矩阵对话框
void GuiApp::showResourceStatus() {
    const ResourceSnapshot view = kernel_->getResourceSnapshot();
    if (!view.initialized) {
        MessageBoxW(hwnd_, L"资源尚未初始化。先点击“初始化资源 10/5/7”。",
                    L"资源状态", MB_OK | MB_ICONINFORMATION);
        return;
    }

    auto formatVector = [](const std::vector<int>& values) {
        std::wstring text;
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (!text.empty()) text += L",";
            text += std::to_wstring(values[index]);
        }
        return text;
    };

    std::wostringstream text;
    text << L"资源总量：" << formatVector(view.total) << L"\n";
    text << L"当前可用：" << formatVector(view.available) << L"\n\n";
    text << L"PID  名称     Allocation   Max      Need\n";
    text << L"-----------------------------------------------\n";
    for (const ProcessResourceView& process : view.processes) {
        text << L"P" << process.processId << L"   "
             << toWide(kernel_->getProcessName(process.processId)) << L"   "
             << formatVector(process.allocation) << L"   "
             << formatVector(process.maxDemand) << L"   "
             << formatVector(process.need) << L"\n";
    }

    MessageBoxW(hwnd_, text.str().c_str(), L"资源状态",
                MB_OK | MB_ICONINFORMATION);
}

// [L5] 安全性检查
void GuiApp::showSafetyCheck() {
    if (!kernel_->getResourceSnapshot().initialized) {
        MessageBoxW(hwnd_, L"资源尚未初始化。", L"安全性检查",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }

    const SafetyResult result = kernel_->checkResourceSafety();
    std::wostringstream text;

    if (result.safe) {
        text << L"系统当前安全。\n\n安全序列：";
        for (std::size_t index = 0; index < result.safeSequence.size(); ++index) {
            if (index > 0) text << L" -> ";
            text << L"P" << result.safeSequence[index];
        }
    } else {
        text << L"系统当前不安全，找不到安全序列。\n\n无法完成的进程：";
        for (ProcessId processId : result.unfinished) {
            text << L"P" << processId << L" ";
        }
        text << L"\n\n可以终止其中一个进程释放资源，再重新检查。";
    }

    MessageBoxW(hwnd_, text.str().c_str(), L"安全性检查",
                MB_OK | MB_ICONINFORMATION);
}

// [L5] 死锁/不安全检测
void GuiApp::showDeadlockDetection() {
    if (!kernel_->getResourceSnapshot().initialized) {
        MessageBoxW(hwnd_, L"资源尚未初始化。", L"死锁检测",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }

    const std::vector<ProcessId> deadlocked = kernel_->detectDeadlockedProcesses();
    std::wostringstream text;
    if (deadlocked.empty()) {
        text << L"未检测到死锁/不安全状态。\n系统仍可找到安全序列。";
    } else {
        text << L"检测到可能死锁/不安全，以下进程无法完成：\n";
        for (ProcessId processId : deadlocked) {
            text << L"P" << processId << L" ";
        }
        text << L"\n\n可在进程表里选中其中一个，右键终止，释放它占用的资源。";
    }

    MessageBoxW(hwnd_, text.str().c_str(), L"死锁检测",
                MB_OK | MB_ICONINFORMATION);
}

// [L6] 截图/演示用：构造 3 个 16KB 进程，依次访问 0~3 页，制造缺页和置换
void GuiApp::setupMemoryDemo() {
    for (const ProcessView& process : kernel_->getProcessView()) {
        kernel_->terminateProcess(process.processId);
    }

    const ProcessId first = kernel_->createProcess("M1", 100, 1, 16);
    const ProcessId second = kernel_->createProcess("M2", 100, 1, 16);
    const ProcessId third = kernel_->createProcess("M3", 100, 1, 16);
    const ProcessId ids[] = {first, second, third};

    kernel_->setScheduler("RR");
    kernel_->setTimeQuantum(2);

    for (ProcessId processId : ids) {
        for (int page = 0; page < 4; ++page) {
            int guard = 0;
            while (kernel_->getRunningProcessId() != processId && guard++ < 100) {
                kernel_->advanceTick();
            }
            if (kernel_->getRunningProcessId() == processId) {
                kernel_->accessMemoryPage(processId, page, true);
            }
        }
    }
    selectedProcessId_ = third;
}

// [L5] 答辩演示：构造 5 个进程各占 2 个 R1 的不安全状态
void GuiApp::setupDeadlockDemo() {
    for (const ProcessView& process : kernel_->getProcessView()) {
        kernel_->terminateProcess(process.processId);
    }

    std::vector<ProcessId> processIds;
    for (int index = 1; index <= 5; ++index) {
        processIds.push_back(kernel_->createProcess(
            "P" + std::to_string(index), 10, 1, 0));
    }

    kernel_->setScheduler("RR");
    kernel_->setTimeQuantum(2);

    for (int tick = 1; tick <= 9; ++tick) {
        kernel_->advanceTick();
        if (tick % 2 == 0) continue;

        const ProcessId running = kernel_->getRunningProcessId();
        if (running < 0) continue;
        kernel_->requestResources(running, {1, 0, 0}, true);
        kernel_->requestResources(running, {1, 0, 0}, true);
    }

    selectedProcessId_ = processIds.back();
}

// [L6] 内存菜单：分页访问、置换算法、换出、状态
void GuiApp::onMemoryCommand(int commandId) {
    if (commandId == ID_MEM_INIT) {
        kernel_->initializeMemory(8, 4, "LRU");
        setStatus(L"内存已初始化：8 帧 × 4KB，LRU", color::accent);
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (commandId == ID_MEM_STATUS) {
        showMemoryStatus();
        return;
    }
    if (commandId == ID_MEM_TRANSLATE) {
        showAddressTranslation();
        return;
    }
    if (commandId == ID_MEM_POLICY_FIFO || commandId == ID_MEM_POLICY_LRU ||
        commandId == ID_MEM_POLICY_CLOCK) {
        const bool fifo = commandId == ID_MEM_POLICY_FIFO;
        const bool clock = commandId == ID_MEM_POLICY_CLOCK;
        kernel_->setPageReplacementPolicy(fifo ? "FIFO" : (clock ? "CLOCK" : "LRU"));
        setStatus(fifo ? L"页面置换算法：FIFO"
                       : (clock ? L"页面置换算法：Clock"
                                : L"页面置换算法：LRU"),
                  color::accent);
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (selectedProcessId_ < 0) {
        setStatus(L"先在进程表里选中一个进程", color::red);
        return;
    }

    if (commandId == ID_MEM_SWAPOUT) {
        // [L6] 换出必须和挂起一起做，否则进程仍是活动状态，右键无法激活
        if (kernel_->suspendProcess(selectedProcessId_)) {
            setStatus(L"P" + std::to_wstring(selectedProcessId_) +
                          L" 已挂起并换出；右键“激活”可恢复",
                      color::orange);
        } else {
            setStatus(L"挂起失败：进程可能已经挂起或终止", color::red);
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    int page = -1;
    bool writeAccess = true;
    if (commandId >= ID_MEM_ACCESS_0 && commandId <= ID_MEM_ACCESS_3) {
        page = commandId - ID_MEM_ACCESS_0;
        writeAccess = true;
    } else if (commandId >= ID_MEM_READ_0 && commandId <= ID_MEM_READ_3) {
        page = commandId - ID_MEM_READ_0;
        writeAccess = false;
    }

    if (page >= 0) {
        const MemoryAccessResult result =
            kernel_->accessMemoryPage(selectedProcessId_, page, writeAccess);
        const std::wstring action = writeAccess ? L"写页 " : L"读页 ";
        switch (result) {
        case MemoryAccessResult::Hit:
            setStatus(action + std::to_wstring(page) + L" 命中",
                      color::green);
            break;
        case MemoryAccessResult::Fault:
            setStatus(action + std::to_wstring(page) +
                          L" 缺页，页已换入，进程阻塞 2 tick",
                      color::orange);
            break;
        case MemoryAccessResult::SwapFull:
            setStatus(L"交换区已满，缺页无法换入", color::red);
            break;
        case MemoryAccessResult::Invalid:
            setStatus(L"访问非法：进程不在执行态，或页号超出页表", color::red);
            break;
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// [L6] 逻辑地址 -> 页号/偏移 -> 帧号/物理地址（固定示例，便于课堂演示）
void GuiApp::showAddressTranslation() {
    if (selectedProcessId_ < 0) {
        MessageBoxW(hwnd_, L"先在进程表里选中一个进程。", L"地址变换",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }

    const int addresses[] = {0, 4096, 5000, 8192};
    std::wostringstream text;
    text << L"P" << selectedProcessId_ << L"（页大小 4KB）\n\n";

    for (int address : addresses) {
        const AddressTranslationResult result =
            kernel_->translateAddress(selectedProcessId_, address);
        text << L"逻辑地址 " << address << L"：";
        if (result.pageNumber < 0) {
            text << L"越界\n";
            continue;
        }

        text << L"页" << result.pageNumber << L"，偏移 " << result.offset;
        if (result.valid) {
            text << L" -> 帧" << result.frame << L"，物理地址 "
                 << result.physicalAddress;
        } else if (result.swapped) {
            text << L" -> 页在交换区，缺页后换入";
        } else {
            text << L" -> 页未加载，缺页";
        }
        text << L"\n";
    }

    text << L"\n公式：页号=地址/4096，偏移=地址%4096，"
            L"物理地址=帧号×4096+偏移。";
    MessageBoxW(hwnd_, text.str().c_str(), L"地址变换示例",
                MB_OK | MB_ICONINFORMATION);
}

// [L6] 内存状态：帧、页表、交换槽、命中/缺页统计
void GuiApp::showMemoryStatus() {
    const MemorySnapshot view = kernel_->getMemorySnapshot();
    if (!view.initialized) {
        MessageBoxW(hwnd_, L"内存尚未初始化。", L"内存状态",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wostringstream text;
    text << L"物理内存：" << view.totalFrames << L" 帧 × "
         << view.frameSizeKb << L"KB，空闲 " << view.freeFrames << L" 帧\n";
    text << L"置换算法："
         << (view.policy == PageReplacementPolicy::Fifo
                 ? L"FIFO"
                 : (view.policy == PageReplacementPolicy::Clock ? L"Clock" : L"LRU"))
         << L"    命中 " << view.hits << L"，缺页 " << view.pageFaults
         << L"，置换 " << view.replacements << L"，换出 " << view.swapOuts << L"\n\n";

    text << L"物理帧：\n";
    if (view.frames.empty()) {
        text << L"  （全部空闲）\n";
    } else {
        for (const FrameView& frame : view.frames) {
            text << L"  F" << frame.frame << L" -> P" << frame.processId
                 << L" 页" << frame.page << (frame.dirty ? L" [脏]" : L"") << L"\n";
        }
    }

    text << L"\n页表：\n";
    for (const ProcessMemoryView& process : view.processes) {
        text << L"  P" << process.processId << L" "
             << toWide(kernel_->getProcessName(process.processId)) << L"：";
        for (std::size_t page = 0; page < process.pages.size(); ++page) {
            const PageTableEntryView& entry = process.pages[page];
            if (page > 0) text << L"  ";
            text << L"页" << page << L"=";
            if (entry.valid) {
                text << L"F" << entry.frame;
                if (entry.dirty) text << L"脏";
            } else if (entry.swapSlot >= 0) {
                text << L"S" << entry.swapSlot;
            } else {
                text << L"-";
            }
        }
        text << L"\n";
    }

    text << L"\n交换区（" << view.swapSlots.size() << L"/" << view.swapCapacity << L"）：";
    if (view.swapSlots.empty()) {
        text << L"空";
    } else {
        for (const SwapSlotView& slot : view.swapSlots) {
            text << L" S" << slot.slot << L"<-P" << slot.processId
                 << L"页" << slot.page;
        }
    }

    MessageBoxW(hwnd_, text.str().c_str(), L"内存状态",
                MB_OK | MB_ICONINFORMATION);
}

// [L7] 文件菜单：创建/追加/读取/删除，选中文件由“文件”页签点击
void GuiApp::onFileCommand(int commandId) {
    if (commandId == ID_FILE_INIT) {
        kernel_->initializeFileSystem(32, 1024);
        kernel_->createFile("readme.txt", 3 * 1024);
        kernel_->createFile("data.bin", 5 * 1024);
        selectedFileName_ = "readme.txt";
        fileCounter_ = 1;
        setStatus(L"文件系统已初始化：32 块 × 1KB", color::accent);
        refreshSnapshot();
        buildButtons();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (commandId == ID_FILE_STATUS) {
        showFileStatus();
        return;
    }

    if (commandId == ID_FILE_CREATE) {
        std::string name;
        do {
            name = "file" + std::to_string(fileCounter_++) + ".txt";
        } while (kernel_->getFileSnapshot().files.size() > 0 &&
                 [&]() {
                     for (const FileView& file : kernel_->getFileSnapshot().files) {
                         if (file.name == name) return true;
                     }
                     return false;
                 }());

        if (kernel_->createFile(name, 4 * 1024)) {
            selectedFileName_ = name;
            setStatus(L"已创建 " + toWide(name) + L"（4KB）", color::green);
        } else {
            setStatus(L"创建失败：磁盘空间不足或文件名重复", color::red);
        }
        refreshSnapshot();
        buildButtons();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (selectedFileName_.empty()) {
        setStatus(L"先在“文件”页签里选中一个文件", color::red);
        return;
    }

    if (commandId == ID_FILE_APPEND) {
        if (kernel_->appendFile(selectedFileName_, 1024)) {
            setStatus(L"已向 " + toWide(selectedFileName_) + L" 追加 1KB",
                      color::green);
        } else {
            setStatus(L"追加失败：磁盘空间不足", color::red);
        }
    } else if (commandId == ID_FILE_READ) {
        std::string content;
        if (kernel_->readFile(selectedFileName_, &content)) {
            std::wstring text = toWide(content);
            if (text.size() > 600) text = text.substr(0, 600) + L"\n...";
            MessageBoxW(hwnd_, text.c_str(), L"读取文件",
                        MB_OK | MB_ICONINFORMATION);
        } else {
            setStatus(L"读取失败：文件不存在", color::red);
        }
    } else if (commandId == ID_FILE_DELETE) {
        if (kernel_->deleteFile(selectedFileName_)) {
            setStatus(L"已删除 " + toWide(selectedFileName_), color::orange);
            selectedFileName_.clear();
        } else {
            setStatus(L"删除失败：文件不存在", color::red);
        }
    }

    refreshSnapshot();
    buildButtons();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// [L7] 文件系统状态：目录、块位图、空闲块
void GuiApp::showFileStatus() {
    const FileSystemSnapshot view = kernel_->getFileSnapshot();
    if (!view.initialized) {
        MessageBoxW(hwnd_, L"文件系统尚未初始化。", L"文件系统状态",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }

    std::wostringstream text;
    text << L"外存：" << view.blockCount << L" 块 × " << view.blockSize
         << L"B，空闲 " << view.freeBlocks << L" 块\n\n";
    text << L"文件目录：\n";
    if (view.files.empty()) {
        text << L"  （空）\n";
    } else {
        for (const FileView& file : view.files) {
            text << L"  " << toWide(file.name) << L"  " << file.sizeBytes
                 << L"B，首块 " << file.firstBlock << L"，块链 ";
            for (std::size_t index = 0; index < file.blocks.size(); ++index) {
                if (index > 0) text << L" -> ";
                text << file.blocks[index];
            }
            text << L"\n";
        }
    }

    text << L"\n磁盘块位图：\n";
    for (int index = 0; index < view.blockCount; ++index) {
        if (index > 0 && index % 16 == 0) text << L"\n";
        text << (view.blocks[static_cast<std::size_t>(index)].used ? L"■" : L"□");
    }
    text << L"\n（■ 已用，□ 空闲）";

    MessageBoxW(hwnd_, text.str().c_str(), L"文件系统状态",
                MB_OK | MB_ICONINFORMATION);
}

// [L8] 线程菜单：创建/终止/阻塞/唤醒
void GuiApp::onThreadCommand(int commandId) {
    auto stateName = [](ThreadState state) {
        switch (state) {
        case ThreadState::Ready: return L"就绪";
        case ThreadState::Running: return L"执行";
        case ThreadState::Blocked: return L"阻塞";
        case ThreadState::Terminated: return L"终止";
        }
        return L"?";
    };

    if (commandId == ID_THREAD_STATUS) {
        showThreadStatus();
        return;
    }

    if (commandId == ID_THREAD_CREATE) {
        if (selectedProcessId_ < 0) {
            setStatus(L"先在进程表里选中一个进程", color::red);
            return;
        }
        if (kernel_->createThread(selectedProcessId_)) {
            bottomTab_ = BottomTab::Thread;
            refreshSnapshot();
            for (const ProcessThreadView& process : snapshot_.threads.processes) {
                if (process.processId != selectedProcessId_) continue;
                if (!process.threads.empty()) {
                    selectedThreadId_ = process.threads.back().threadId;
                }
            }
            setStatus(L"已为 P" + std::to_wstring(selectedProcessId_) +
                          L" 创建线程",
                      color::green);
        } else {
            setStatus(L"创建线程失败", color::red);
        }
        refreshSnapshot();
        buildButtons();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (selectedThreadId_ < 0) {
        setStatus(L"先在“线程”页签里选中一个线程", color::red);
        return;
    }

    const ThreadState state = kernel_->getThreadSnapshot().processes.empty()
                                  ? ThreadState::Terminated
                                  : [&]() {
                                        for (const ProcessThreadView& process :
                                             kernel_->getThreadSnapshot().processes) {
                                            for (const ThreadView& thread :
                                                 process.threads) {
                                                if (thread.threadId == selectedThreadId_) {
                                                    return thread.state;
                                                }
                                            }
                                        }
                                        return ThreadState::Terminated;
                                    }();

    if (commandId == ID_THREAD_TERMINATE) {
        if (kernel_->terminateThread(selectedThreadId_)) {
            setStatus(L"线程已终止（最后一个线程会带动进程终止）", color::orange);
            selectedThreadId_ = -1;
        } else {
            setStatus(L"终止失败", color::red);
        }
    } else if (commandId == ID_THREAD_BLOCK) {
        if (kernel_->blockThread(selectedThreadId_)) {
            setStatus(L"线程已阻塞（原状态 " + std::wstring(stateName(state)) + L"）",
                      color::orange);
        } else {
            setStatus(L"阻塞失败：只有运行态线程才能阻塞（就绪线程不能自己阻塞）", color::red);
        }
    } else if (commandId == ID_THREAD_WAKEUP) {
        if (kernel_->wakeupThread(selectedThreadId_)) {
            setStatus(L"线程已唤醒", color::green);
        } else {
            setStatus(L"唤醒失败：线程不是阻塞态", color::red);
        }
    }

    refreshSnapshot();
    buildButtons();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// [L8] 线程状态对话框
void GuiApp::showThreadStatus() {
    const ThreadSnapshot view = kernel_->getThreadSnapshot();
    std::wostringstream text;
    text << L"线程总数：" << view.totalThreads
         << L"，当前执行：" << view.runningThreads << L"\n\n";

    for (const ProcessThreadView& process : view.processes) {
        text << L"P" << process.processId << L" "
             << toWide(kernel_->getProcessName(process.processId)) << L"：\n";
        for (const ThreadView& thread : process.threads) {
            text << L"  " << toWide(thread.name) << L"  ";
            switch (thread.state) {
            case ThreadState::Ready: text << L"就绪"; break;
            case ThreadState::Running: text << L"执行"; break;
            case ThreadState::Blocked: text << L"阻塞"; break;
            case ThreadState::Terminated: text << L"终止"; break;
            }
            text << L"  cpu=" << thread.cpuTicks << L" tick\n";
        }
    }

    MessageBoxW(hwnd_, text.str().c_str(), L"线程状态",
                MB_OK | MB_ICONINFORMATION);
}

// [L4] 通信菜单：发送测试消息、接收、查看信箱
void GuiApp::onMessageCommand(int commandId) {
    if (commandId == ID_MSG_STATUS) {
        showMessageStatus();
        return;
    }

    if (selectedProcessId_ < 0) {
        setStatus(L"先在进程表里选中一个进程", color::red);
        return;
    }

    if (commandId == ID_MSG_SEND) {
        ProcessId receiver = -1;
        for (const ProcessView& process : snapshot_.processes) {
            if (process.processId == selectedProcessId_) continue;
            if (process.processState == ProcessState::Terminated) continue;
            receiver = process.processId;
            break;
        }
        if (receiver < 0) {
            setStatus(L"没有其他可接收消息的进程", color::red);
            return;
        }

        const std::string text = "hello from P" + std::to_string(selectedProcessId_) +
                                 " to P" + std::to_string(receiver);
        if (kernel_->sendMessage(selectedProcessId_, receiver, text)) {
            setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" → P" +
                          std::to_wstring(receiver) + L"：已发送",
                      color::green);
        } else {
            setStatus(L"发送失败：进程不存在或已终止", color::red);
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    if (commandId == ID_MSG_RECEIVE) {
        MessageView message;
        if (kernel_->receiveMessage(selectedProcessId_, &message)) {
            const std::wstring text = L"来自 P" + std::to_wstring(message.from) +
                                      L"：\n\n" + toWide(message.text);
            MessageBoxW(hwnd_, text.c_str(), L"接收消息", MB_OK | MB_ICONINFORMATION);
            setStatus(L"P" + std::to_wstring(selectedProcessId_) + L" 收到 1 条消息",
                      color::green);
        } else {
            setStatus(L"信箱为空", color::orange);
        }
        refreshSnapshot();
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// [L4] 信箱状态
void GuiApp::showMessageStatus() {
    const std::vector<MailboxView> mailboxes = kernel_->getMailboxSnapshot();
    std::wostringstream text;
    if (mailboxes.empty()) {
        text << L"所有信箱都为空。\n\n发送测试消息：先选中发送进程，通信 → 发送测试消息。";
    } else {
        for (const MailboxView& mailbox : mailboxes) {
            text << L"P" << mailbox.owner << L" "
                 << toWide(kernel_->getProcessName(mailbox.owner)) << L"：\n";
            for (const MessageView& message : mailbox.messages) {
                text << L"  来自 P" << message.from << L"："
                     << toWide(message.text) << L"\n";
            }
        }
    }
    MessageBoxW(hwnd_, text.str().c_str(), L"信箱状态",
                MB_OK | MB_ICONINFORMATION);
}

void GuiApp::saveScreenshotBmp(const std::wstring& path) {
    RECT client{};
    GetClientRect(hwnd_, &client);
    const int width = client.right;
    const int height = client.bottom;
    if (width <= 0 || height <= 0) return;


    HDC screen = GetDC(hwnd_);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, width, height);
    HGDIOBJ oldBitmap = SelectObject(memory, bitmap);

    paint(memory, client);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    std::vector<unsigned char> pixels(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    GetDIBits(memory, bitmap, 0, height, pixels.data(), &info, DIB_RGB_COLORS);

    BITMAPFILEHEADER fileHeader{};
    fileHeader.bfType = 0x4D42;
    fileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    fileHeader.bfSize =
        fileHeader.bfOffBits + static_cast<DWORD>(pixels.size());

    std::ofstream output(std::filesystem::path(path), std::ios::binary);
    if (output) {
        output.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
        output.write(reinterpret_cast<const char*>(&info.bmiHeader),
                     sizeof(BITMAPINFOHEADER));
        output.write(reinterpret_cast<const char*>(pixels.data()),
                     static_cast<std::streamsize>(pixels.size()));
    }

    SelectObject(memory, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(hwnd_, screen);
}

} // namespace osim::gui
