#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "GuiTheme.h"
#include "Kernel.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace osim::gui {

// ============================================================
// [L1] 第 1 层：仪表盘、进程表、创建/调度按钮、甘特图
// [L2] 第 2 层：右键进程控制菜单、阻塞/挂起计数
// [L3] 第 3 层：调度算法菜单、时间片、算法对比
// [L4] 第 4 层：信号量菜单、P/V、互斥状态
// [L5] 第 5 层：银行家算法、资源菜单、死锁检测
// [L6] 第 6 层：内存菜单、分页、页面置换、交换
// [L7] 第 7 层：文件菜单、目录、外存块、文件读写
// [L8] 第 8 层：线程菜单、TCB、线程调度
// ============================================================

enum ControlId {
    ID_CREATE = 1001,
    ID_STEP,
    ID_RUN_TEN,
    ID_PLAY,
    ID_TERMINATE,
    ID_RESET,

    ID_EDIT_NAME = 1101,
    ID_EDIT_BURST,
    ID_EDIT_PRIORITY,
    ID_EDIT_MEMORY,

    // [L2] 右键菜单命令
    ID_PROCESS_BLOCK = 2001,
    ID_PROCESS_WAKEUP,
    ID_PROCESS_SUSPEND,
    ID_PROCESS_ACTIVATE,

    // [L3] 顶部“调度”菜单
    ID_ALGO_FCFS = 3001,
    ID_ALGO_RR,
    ID_ALGO_SJF,
    ID_ALGO_PRIORITY,
    ID_QUANTUM_1 = 3011,
    ID_QUANTUM_2,
    ID_QUANTUM_3,
    ID_QUANTUM_4,
    ID_QUANTUM_5,
    ID_COMPARE = 3020,

    // [L4] 顶部“同步”菜单
    ID_SEM_WAIT_MUTEX = 4001,
    ID_SEM_SIGNAL_MUTEX,
    ID_SEM_WAIT_EMPTY,
    ID_SEM_SIGNAL_EMPTY,
    ID_SEM_WAIT_FULL,
    ID_SEM_SIGNAL_FULL,
    ID_SEM_STATUS = 4010,

    // [L4] 生产者-消费者
    ID_PRODUCE_ITEM = 4020,
    ID_CONSUME_ITEM,
    ID_BUFFER_STATUS,

    // [L5] 顶部“死锁”菜单
    ID_RES_INIT = 5001,
    ID_RES_REQ_R1,
    ID_RES_REQ_R2,
    ID_RES_REQ_R3,
    ID_RES_REL_R1,
    ID_RES_REL_R2,
    ID_RES_REL_R3,
    ID_RES_SAFETY = 5010,
    ID_RES_DETECT,
    ID_RES_FORCE_R1,
    ID_RES_STATUS,

    // [L6] 顶部“内存”菜单
    ID_MEM_INIT = 6001,
    ID_MEM_ACCESS_0,
    ID_MEM_ACCESS_1,
    ID_MEM_ACCESS_2,
    ID_MEM_ACCESS_3,
    ID_MEM_READ_0,
    ID_MEM_READ_1,
    ID_MEM_READ_2,
    ID_MEM_READ_3,
    ID_MEM_POLICY_FIFO = 6010,
    ID_MEM_POLICY_LRU,
    ID_MEM_POLICY_CLOCK,
    ID_MEM_SWAPOUT = 6020,
    ID_MEM_STATUS,
    ID_MEM_TRANSLATE,
    // [L6] 底部可视化页签
    ID_TAB_GANTT = 7001,
    ID_TAB_TRACE,
    ID_TAB_MEMORY,
    ID_TAB_FILE,
    ID_TAB_THREAD,

    // [L7] 顶部“文件”菜单
    ID_FILE_INIT = 8001,
    ID_FILE_CREATE,
    ID_FILE_APPEND,
    ID_FILE_READ,
    ID_FILE_DELETE,
    ID_FILE_STATUS,

    // [L8] 顶部“线程”菜单
    ID_THREAD_CREATE = 9001,
    ID_THREAD_TERMINATE,
    ID_THREAD_BLOCK,
    ID_THREAD_WAKEUP,
    ID_THREAD_STATUS,

    // [L4] 通信补充
    ID_MSG_SEND = 10001,
    ID_MSG_RECEIVE,
    ID_MSG_STATUS,
};

enum class BottomTab {
    Gantt,
    Trace,
    Memory,
    File,
    Thread
};

inline constexpr UINT_PTR kPlayTimerId = 1;

struct UiButton {
    int id = 0;
    std::wstring text;
    RECT rect{};
    bool primary = false;
    bool danger = false;
    bool enabled = true;
    bool hover = false;
    bool pressed = false;
};

struct Snapshot {
    TickCount tick = 0;
    ProcessId runningProcessId = -1;
    std::string runningProcessName;
    std::size_t readyCount = 0;
    std::size_t blockedCount = 0;    // [L2]
    std::size_t suspendedCount = 0;  // [L2]
    std::size_t totalCount = 0;
    std::string schedulerName;       // [L3]
    int timeQuantum = 0;             // [L3]
    int dispatchCount = 0;           // [L3]
    std::size_t completedCount = 0;
    double cpuUtilization = 0.0;
    bool hasActive = false;
    std::vector<SemaphoreView> semaphores;   // [L4]
    int bufferSize = 0;                      // [L4]
    int bufferCapacity = 0;                  // [L4]
    std::vector<std::string> bufferItems;    // [L4]
    ResourceSnapshot resources;              // [L5]
    MemorySnapshot memory;                   // [L6]
    FileSystemSnapshot files;                // [L7]
    ThreadSnapshot threads;                  // [L8]

    std::vector<ProcessView> processes;
    std::vector<ProcessStatistics> statistics;
    std::vector<std::pair<TickCount, ProcessId>> timeline;
    std::vector<TraceRecord> trace;
};

class GuiApp {
public:
    static int run(HINSTANCE instance, int showCommand, bool demoMode,
                   const std::wstring& screenshotPath, bool memoryTab = false,
                   bool memoryDemo = false, bool fileTab = false,
                   bool threadTab = false, bool deadlockDemo = false);

private:
    GuiApp() = default;
    ~GuiApp() = default;

    bool createWindow(HINSTANCE instance, int showCommand);
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    void onCreate();
    void onDestroy();
    void layout(int width, int height);
    void updateEditLayout();
    void buildButtons();
    void refreshSnapshot();

    void paint(HDC hdc, const RECT& client);
    void drawDashboard(HDC hdc, const RECT& client);
    void drawHeader(HDC hdc, const RECT& client);
    void drawCard(HDC hdc, const RECT& card, const std::wstring& title);
    void drawCardShell(HDC hdc, const RECT& card);
    void drawProcessCard(HDC hdc, const RECT& card);
    void drawCreateCard(HDC hdc, const RECT& card);
    void drawControlCard(HDC hdc, const RECT& card);
    void drawStatsCard(HDC hdc, const RECT& card);
    void drawGanttCard(HDC hdc, const RECT& card, bool chrome = true);
    void drawTraceCard(HDC hdc, const RECT& card, bool chrome = true);
    void drawMemoryCard(HDC hdc, const RECT& card);   // [L6]
    void drawFileCard(HDC hdc, const RECT& card);     // [L7]
    void drawThreadCard(HDC hdc, const RECT& card);   // [L8]
    void drawButton(HDC hdc, const UiButton& button);
    void drawStateChip(HDC hdc, const RECT& rect, ProcessState state);

    void onButton(int id);
    void onTableClick(int x, int y);
    void onRightClick(int x, int y);          // [L2]
    void onProcessAction(int commandId);      // [L2]
    void onSchedulerCommand(int commandId);   // [L3]
    void showSchedulingComparison();          // [L3]
    void updateAlgorithmMenuChecks();         // [L3]
    void onSemaphoreCommand(int commandId);   // [L4]
    void showSemaphoreStatus();               // [L4]
    void onResourceCommand(int commandId);     // [L5]
    void showResourceStatus();                 // [L5]
    void showSafetyCheck();                    // [L5]
    void showDeadlockDetection();              // [L5]
    void onMemoryCommand(int commandId);       // [L6]
    void showMemoryStatus();                   // [L6]
    void showAddressTranslation();             // [L6]
    void setupMemoryDemo();                    // [L6] 截图/演示用
    void setupDeadlockDemo();                  // [L5] 答辩演示
    void onFileCommand(int commandId);         // [L7]
    void showFileStatus();                     // [L7]
    void onThreadCommand(int commandId);       // [L8]
    void showThreadStatus();                   // [L8]
    void onMessageCommand(int commandId);      // [L4] 通信
    void showMessageStatus();                  // [L4] 通信
    void onMouseMove(int x, int y);
    void onMouseLeave();
    void onMouseDown(int x, int y);
    void onMouseUp(int x, int y);
    UiButton* hitTest(int x, int y);

    void createProcessFromForm();
    void terminateSelected();
    void resetKernel();
    void togglePlay();
    void stopPlay();
    void setStatus(const std::wstring& text, COLORREF color);
    void saveScreenshotBmp(const std::wstring& path);

    void createFonts();
    void destroyFonts();
    void createEditControls();
    std::wstring editText(int index) const;
    int px(int value) const;

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    HMENU schedulerMenu_ = nullptr;   // [L3]
    HMENU quantumMenu_ = nullptr;     // [L3]
    int producedItemCounter_ = 0;     // [L4]
    bool demoMode_ = false;
    bool memoryDemoMode_ = false;   // [L6]
    bool threadDemoMode_ = false;   // [L8]
    bool deadlockDemoMode_ = false; // [L5] 答辩演示
    bool screenshotMode_ = false;
    std::wstring screenshotPath_;

    Config config_;
    std::unique_ptr<Kernel> kernel_;
    Snapshot snapshot_;

    int dpi_ = 96;
    double dpiScale_ = 1.0;

    RECT processCard_{};
    RECT createCard_{};
    RECT controlCard_{};
    RECT statsCard_{};
    RECT ganttCard_{};
    RECT traceCard_{};
    RECT bottomCard_{};       // [L6] 底部整块卡片（含页签）
    RECT bottomContent_{};    // [L6] 页签下方的绘制区
    RECT fileListRect_{};     // [L7] 文件列表点击区
    RECT threadListRect_{};   // [L8] 线程列表点击区
    BottomTab bottomTab_ = BottomTab::Gantt;   // [L6]
    std::string selectedFileName_;             // [L7]
    int fileCounter_ = 1;                      // [L7]
    int selectedThreadId_ = -1;                // [L8]

    RECT editRects_[4]{};
    HWND edits_[4]{};

    std::vector<UiButton> buttons_;
    int selectedProcessId_ = -1;
    bool playing_ = false;
    bool trackingMouse_ = false;

    std::wstring statusText_;
    COLORREF statusColor_ = color::textSecondary;

    HFONT fontTitle_ = nullptr;
    HFONT fontSubtitle_ = nullptr;
    HFONT fontHeading_ = nullptr;
    HFONT fontBody_ = nullptr;
    HFONT fontSmall_ = nullptr;
    HFONT fontTableHead_ = nullptr;
    HFONT fontKpi_ = nullptr;
    HFONT fontMono_ = nullptr;
    HBRUSH editBrush_ = nullptr;
};

} // namespace osim::gui
