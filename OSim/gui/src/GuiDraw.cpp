#include "GuiApp.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>

namespace osim::gui {

// ============================================================
// [L1] 第 1 层：仪表盘、进程表、创建表单、甘特图、trace
// [L2] 第 2 层：阻塞/挂起状态色、L2 事件色、右键操作提示
// [L3] 第 3 层：算法名、时间片、preempt 事件色、调度次数
// [L4] 第 4 层：信号量状态、P/V 提示、sem_wait 事件色
// [L5] 第 5 层：资源可用量、银行家算法/死锁菜单提示
// [L6] 第 6 层：内存帧数、缺页/置换事件色
// ============================================================

namespace {

std::wstring toWide(const std::string& text) {
    if (text.empty()) return L"";
    const int size = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

std::wstring formatDouble(double value, int decimals) {
    std::wostringstream output;
    output << std::fixed << std::setprecision(decimals) << value;
    return output.str();
}

void fillRect(HDC hdc, const RECT& rect, COLORREF color) {
    HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(DC_BRUSH)));
    SetDCBrushColor(hdc, color);
    RECT copy = rect;
    FillRect(hdc, &copy, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SelectObject(hdc, oldBrush);
}

void fillRoundRect(HDC hdc, const RECT& rect, int radius, COLORREF fill, COLORREF border) {
    HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(DC_BRUSH)));
    HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(DC_PEN)));
    SetDCBrushColor(hdc, fill);
    SetDCPenColor(hdc, border);
    RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, radius * 2, radius * 2);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
}

void drawLine(HDC hdc, int x1, int y1, int x2, int y2, COLORREF color) {
    HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, GetStockObject(DC_PEN)));
    SetDCPenColor(hdc, color);
    MoveToEx(hdc, x1, y1, nullptr);
    LineTo(hdc, x2, y2);
    SelectObject(hdc, oldPen);
}

void drawText(HDC hdc, const std::wstring& text, RECT rect, HFONT font,
              COLORREF color, UINT flags) {
    if (!font) return;
    HFONT oldFont = static_cast<HFONT>(SelectObject(hdc, font));
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, text.c_str(), -1, &rect, flags | DT_NOPREFIX);
    SelectObject(hdc, oldFont);
}

COLORREF eventColor(const std::string& eventName) {
    if (eventName == "create") return color::accent;
    if (eventName == "dispatch") return color::green;
    if (eventName == "terminate") return color::red;
    // [L2] 四个进程控制原语
    if (eventName == "block") return color::orange;
    if (eventName == "wakeup") return color::green;
    if (eventName == "suspend") return RGB(96, 125, 68);
    if (eventName == "activate") return color::accent;
    // [L3] 时间片用完
    if (eventName == "preempt") return color::orange;
    // [L4] 信号量 P 操作
    if (eventName == "sem_wait") return color::accent;
    // [L6] 缺页 / 换出
    if (eventName == "page_fault") return color::orange;
    if (eventName == "swap_out") return RGB(96, 125, 68);
    return color::textMuted;
}

} // namespace

void GuiApp::drawCardShell(HDC hdc, const RECT& card) {
    RECT shadow = card;
    OffsetRect(&shadow, 0, px(2));
    fillRoundRect(hdc, shadow, px(metrics::cardRadius), color::cardShadow, color::cardShadow);
    fillRoundRect(hdc, card, px(metrics::cardRadius), color::card, color::border);
}

void GuiApp::drawCard(HDC hdc, const RECT& card, const std::wstring& title) {
    drawCardShell(hdc, card);

    RECT accent{card.left + px(14), card.top + px(13),
                card.left + px(17), card.top + px(31)};
    fillRoundRect(hdc, accent, px(1), color::accent, color::accent);

    RECT titleRect{card.left + px(24), card.top + px(8),
                   card.right - px(16), card.top + px(36)};
    drawText(hdc, title, titleRect, fontHeading_, color::text,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

void GuiApp::drawHeader(HDC hdc, const RECT& client) {
    RECT header{0, 0, client.right, px(metrics::headerHeight)};
    fillRect(hdc, header, color::header);

    // 浅色顶栏 + 一条绿色品牌线，避免大面积深色压迫感
    RECT accentLine{0, header.bottom - px(3), client.right, header.bottom};
    fillRect(hdc, accentLine, color::accent);

    RECT titleRect{px(20), px(4), client.right - px(480), px(38)};
    drawText(hdc, L"操作系统模拟系统", titleRect, fontTitle_, color::headerText,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    RECT subtitleRect{px(22), px(38), client.right - px(480), px(62)};
    drawText(hdc, L"多进程运行与管理模拟",
             subtitleRect, fontSubtitle_, color::headerSub,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

    const int blockWidth = px(118);
    int x = client.right - px(16);

    auto drawKpi = [&](const wchar_t* label, const std::wstring& value) {
        x -= blockWidth;

        COLORREF accent = color::green;
        if (wcscmp(label, L"CPU") == 0) accent = color::teal;
        else if (wcscmp(label, L"就绪/阻塞") == 0) accent = color::amber;
        else if (wcscmp(label, L"完成") == 0) accent = color::slate;

        RECT dot{x + px(4), px(12), x + px(10), px(18)};
        fillRoundRect(hdc, dot, px(2), accent, accent);

        RECT labelRect{x + px(14), px(9), x + blockWidth - px(8), px(27)};
        drawText(hdc, label, labelRect, fontSmall_, color::headerSub,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        RECT valueRect{x + px(14), px(27), x + blockWidth - px(8), px(58)};
        drawText(hdc, value, valueRect, fontHeading_, color::headerText,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        drawLine(hdc, x + blockWidth - px(5), px(14),
                 x + blockWidth - px(5), px(58), color::headerDivider);
    };

    drawKpi(L"完成", std::to_wstring(snapshot_.completedCount) + L"/" +
                         std::to_wstring(snapshot_.totalCount));
    drawKpi(L"就绪/阻塞", std::to_wstring(snapshot_.readyCount) + L"/" +
                              std::to_wstring(snapshot_.blockedCount));

    std::wstring cpuText = L"空闲";
    if (snapshot_.runningProcessId >= 0) {
        cpuText = L"P" + std::to_wstring(snapshot_.runningProcessId) + L" " +
                  toWide(snapshot_.runningProcessName);
    }
    drawKpi(L"CPU", cpuText);
    drawKpi(L"虚拟时间", L"t = " + std::to_wstring(snapshot_.tick));
}

void GuiApp::drawProcessCard(HDC hdc, const RECT& card) {
    drawCard(hdc, card, L"进程表");

    const int pad = px(16);
    const int tableTop = card.top + px(42);
    const int headerHeight = px(26);
    const int rowHeight = snapshot_.processes.size() > 5 ? px(22) : px(28);

    const int widths[9] = {
        px(46), px(170), px(90), px(56), px(56), px(56), px(56), px(56), px(56),
    };
    const wchar_t* headers[9] = {
        L"PID", L"名称", L"状态", L"线程", L"优先级", L"总需", L"剩余", L"到达", L"完成",
    };

    RECT headerRect{card.left + pad, tableTop, card.right - pad, tableTop + headerHeight};
    fillRoundRect(hdc, headerRect, px(4), RGB(236, 244, 225), RGB(236, 244, 225));

    int x = headerRect.left;
    for (int column = 0; column < 9; ++column) {
        RECT cell{x, headerRect.top, x + widths[column], headerRect.bottom};
        drawText(hdc, headers[column], cell, fontTableHead_, color::text,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        if (column > 0) {
            drawLine(hdc, x, headerRect.top + px(5), x, headerRect.bottom - px(5),
                     color::grid);
        }
        x += widths[column];
    }

    const int rowsTop = tableTop + headerHeight;
    const bool showFooter = (card.bottom - rowsTop) > px(230);
    const int footerSpace = showFooter ? px(170) : 0;
    const int maxRows = (card.bottom - pad - footerSpace - rowsTop) / rowHeight;

    if (snapshot_.processes.empty()) {
        RECT emptyRect{card.left + pad, rowsTop, card.right - pad, rowsTop + px(60)};
        drawText(hdc, L"还没有进程，先在右侧创建一个", emptyRect, fontBody_,
                 color::textMuted, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        return;
    }

    for (std::size_t index = 0;
         index < snapshot_.processes.size() && static_cast<int>(index) < maxRows;
         ++index) {
        const ProcessView& process = snapshot_.processes[index];
        const int top = rowsTop + static_cast<int>(index) * rowHeight;
        RECT row{card.left + pad, top, card.right - pad, top + rowHeight};

        const bool selected = (process.processId == selectedProcessId_);
        COLORREF rowColor = index % 2 == 0 ? color::card : color::rowAlt;
        if (process.isRunning) rowColor = RGB(237, 246, 225);
        if (selected) rowColor = color::selection;
        fillRect(hdc, row, rowColor);

        if (selected || process.isRunning) {
            RECT bar{row.left, row.top, row.left + px(3), row.bottom};
            fillRect(hdc, bar, selected ? color::accent : color::green);
        }

        int cellX = row.left;

        RECT pidCell{cellX, row.top, cellX + widths[0], row.bottom};
        drawText(hdc, std::to_wstring(process.processId), pidCell, fontBody_, color::text,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        cellX += widths[0];

        RECT nameCell{cellX + px(8), row.top, cellX + widths[1], row.bottom};
        drawText(hdc, toWide(process.processName), nameCell, fontBody_, color::text,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        cellX += widths[1];

        RECT chip{cellX + (widths[2] - px(76)) / 2,
                  row.top + (rowHeight - px(20)) / 2,
                  cellX + (widths[2] + px(76)) / 2,
                  row.top + (rowHeight + px(20)) / 2};
        drawStateChip(hdc, chip, process.processState);
        cellX += widths[2];

        int threadCount = 0;
        for (const ProcessThreadView& group : snapshot_.threads.processes) {
            if (group.processId == process.processId) {
                threadCount = static_cast<int>(group.threads.size());
                break;
            }
        }
        RECT threadCell{cellX, row.top, cellX + widths[3], row.bottom};
        drawText(hdc, std::to_wstring(threadCount), threadCell, fontBody_,
                 threadCount > 0 ? color::purple : color::textMuted,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        cellX += widths[3];

        auto drawNumber = [&](int value, int width) {
            RECT cell{cellX, row.top, cellX + width, row.bottom};
            drawText(hdc, std::to_wstring(value), cell, fontBody_, color::textSecondary,
                     DT_CENTER | DT_SINGLELINE | DT_VCENTER);
            cellX += width;
        };

        drawNumber(process.priority, widths[4]);
        drawNumber(process.totalCpuTime, widths[5]);
        drawNumber(process.remainingCpuTime, widths[6]);
        drawNumber(static_cast<int>(process.arrivalTime), widths[7]);

        RECT finishCell{cellX, row.top, cellX + widths[8], row.bottom};
        drawText(hdc, process.finishTime < 0 ? L"-" : std::to_wstring(process.finishTime),
                 finishCell, fontBody_, color::textSecondary,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER);

        drawLine(hdc, row.left, row.bottom - 1, row.right, row.bottom - 1, color::grid);
    }

    if (static_cast<int>(snapshot_.processes.size()) > maxRows) {
        RECT more{card.left + pad, rowsTop + maxRows * rowHeight,
                  card.right - pad, rowsTop + maxRows * rowHeight + px(22)};
        drawText(hdc, L"+ " + std::to_wstring(snapshot_.processes.size() - maxRows) +
                          L" 个未显示",
                 more, fontSmall_, color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }

    if (showFooter) {
        const int footerTop = card.bottom - px(112);

        // 状态分布：用辅助色把进程状态拆开，填掉表格与调度状态之间的空白
        int distRunning = 0;
        int distReady = 0;
        int distBlocked = 0;
        int distSuspended = 0;
        int distTerminated = 0;
        for (const ProcessView& process : snapshot_.processes) {
            switch (process.processState) {
            case ProcessState::Running: ++distRunning; break;
            case ProcessState::Ready: ++distReady; break;
            case ProcessState::Blocked: ++distBlocked; break;
            case ProcessState::ReadySuspend:
            case ProcessState::BlockedSuspend: ++distSuspended; break;
            case ProcessState::Terminated: ++distTerminated; break;
            default: break;
            }
        }

        const int distY = footerTop - px(46);
        drawText(hdc, L"状态分布",
                 {card.left + pad, distY, card.left + pad + px(72), distY + px(22)},
                 fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        int distX = card.left + pad + px(78);
        auto drawDistribution = [&](const wchar_t* label, int count,
                                    COLORREF fill, COLORREF textColor) {
            RECT pill{distX, distY, distX + px(94), distY + px(22)};
            fillRoundRect(hdc, pill, px(11), fill, fill);
            drawText(hdc, std::wstring(label) + L" " + std::to_wstring(count),
                     pill, fontSmall_, textColor, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
            distX += px(100);
        };
        drawDistribution(L"执行", distRunning, color::greenLight, color::green);
        drawDistribution(L"就绪", distReady, color::tealLight, color::teal);
        drawDistribution(L"阻塞", distBlocked, color::orangeLight, color::orange);
        drawDistribution(L"挂起", distSuspended, color::purpleLight, color::purple);
        drawDistribution(L"终止", distTerminated, color::grayLight, color::textMuted);

        drawLine(hdc, card.left + pad, footerTop, card.right - pad, footerTop, color::grid);

        drawText(hdc, L"调度状态",
                 {card.left + pad, footerTop + px(4), card.right - pad, footerTop + px(24)},
                 fontTableHead_, color::text, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        const bool running = snapshot_.runningProcessId >= 0;
        RECT cpuBox{card.left + pad, footerTop + px(28),
                    card.left + pad + px(168), footerTop + px(70)};
        fillRoundRect(hdc, cpuBox, px(6),
                      running ? color::greenLight : color::grayLight,
                      running ? color::green : color::border);

        drawText(hdc, L"CPU",
                 {cpuBox.left + px(8), cpuBox.top + px(2),
                  cpuBox.right - px(8), cpuBox.top + px(18)},
                 fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        const std::wstring cpuValue =
            running ? L"P" + std::to_wstring(snapshot_.runningProcessId) + L" " +
                          toWide(snapshot_.runningProcessName)
                    : L"空闲";
        drawText(hdc, cpuValue,
                 {cpuBox.left + px(8), cpuBox.top + px(16),
                  cpuBox.right - px(8), cpuBox.bottom - px(2)},
                 fontBody_, running ? color::green : color::textSecondary,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        const int queueLabelX = cpuBox.right + px(22);
        drawText(hdc, L"就绪队列",
                 {queueLabelX, footerTop + px(28), card.right - pad, footerTop + px(44)},
                 fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        int chipX = queueLabelX + px(62);
        const int chipY = footerTop + px(44);
        int readyCount = 0;
        for (const ProcessView& process : snapshot_.processes) {
            if (process.processState != ProcessState::Ready) continue;
            if (readyCount >= 5) break;

            RECT chip{chipX, chipY, chipX + px(52), chipY + px(22)};
            fillRoundRect(hdc, chip, px(4), color::tealLight, color::tealLight);
            drawText(hdc, L"P" + std::to_wstring(process.processId), chip, fontSmall_,
                     color::teal, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
            chipX += px(58);
            ++readyCount;
        }
        if (readyCount == 0) {
            drawText(hdc, L"空",
                     {queueLabelX + px(62), chipY, card.right - pad, chipY + px(22)},
                     fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        }

        const std::wstring strategyText =
            L"策略 " + toWide(snapshot_.schedulerName);
        drawText(hdc, strategyText,
                 {card.right - pad - px(170), footerTop + px(6), card.right - pad,
                  footerTop + px(24)},
                 fontSmall_, color::accent,
                 DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        std::wstring resourceText;
        for (const SemaphoreView& semaphore : snapshot_.semaphores) {
            if (!resourceText.empty()) resourceText += L"  ";
            resourceText += toWide(semaphore.name) + L"=" +
                            std::to_wstring(semaphore.value);
        }
        if (snapshot_.bufferCapacity > 0) {
            if (!resourceText.empty()) resourceText += L"  ";
            resourceText += L"缓冲 " + std::to_wstring(snapshot_.bufferSize) +
                            L"/" + std::to_wstring(snapshot_.bufferCapacity);
        }
        if (snapshot_.resources.initialized) {
            if (!resourceText.empty()) resourceText += L"  ";
            resourceText += L"资源 ";
            for (std::size_t index = 0; index < snapshot_.resources.available.size();
                 ++index) {
                if (index > 0) resourceText += L",";
                resourceText += std::to_wstring(snapshot_.resources.available[index]);
            }
        }
        if (snapshot_.memory.initialized) {
            if (!resourceText.empty()) resourceText += L"  ";
            resourceText += L"内存 " + std::to_wstring(snapshot_.memory.freeFrames) +
                            L"/" + std::to_wstring(snapshot_.memory.totalFrames) +
                            L"帧 缺页" + std::to_wstring(snapshot_.memory.pageFaults);
        }

        std::wstring detail = resourceText.empty()
                                  ? L"右键进程行：阻塞 / 唤醒 / 挂起 / 激活"
                                  : resourceText + L" · 右键进程操作";
        for (const ProcessView& process : snapshot_.processes) {
            if (process.processId != selectedProcessId_) continue;
            detail = L"选中 P" + std::to_wstring(process.processId) + L" " +
                     toWide(process.processName) + L" · " +
                     toWide(getStateName(process.processState)) + L" · 优先级 " +
                     std::to_wstring(process.priority) + L" · 剩余 " +
                     std::to_wstring(process.remainingCpuTime) + L"/" +
                     std::to_wstring(process.totalCpuTime);
            if (process.processState == ProcessState::Blocked) {
                detail += std::wstring(L" · 原因 ") +
                          toWide(getBlockReasonName(process.blockReason));
            }
            break;
        }
        drawText(hdc, detail,
                 {card.left + pad, footerTop + px(78), card.right - pad,
                  footerTop + px(100)},
                 fontSmall_, color::textSecondary,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }
}

void GuiApp::drawStateChip(HDC hdc, const RECT& rect, ProcessState state) {
    COLORREF fill = color::grayLight;
    COLORREF text = color::textMuted;

    switch (state) {
    case ProcessState::New:
        break;
    case ProcessState::Ready:
        fill = color::tealLight;
        text = color::teal;
        break;
    case ProcessState::Running:
        fill = color::greenLight;
        text = color::green;
        break;
    case ProcessState::Blocked:
        fill = color::orangeLight;
        text = color::orange;
        break;
    case ProcessState::ReadySuspend:
    case ProcessState::BlockedSuspend:
        fill = color::purpleLight;
        text = color::purple;
        break;
    case ProcessState::Terminated:
        break;
    }

    fillRoundRect(hdc, rect, px(10), fill, fill);
    drawText(hdc, toWide(getStateName(state)), rect, fontSmall_, text,
             DT_CENTER | DT_SINGLELINE | DT_VCENTER);
}

void GuiApp::drawCreateCard(HDC hdc, const RECT& card) {
    drawCard(hdc, card, L"创建进程");
    if (!edits_[0]) return;

    const int pad = px(16);
    const wchar_t* labels[4] = {L"名称", L"总需 CPU", L"优先级", L"内存 KB"};

    for (int index = 0; index < 4; ++index) {
        const RECT& edit = editRects_[index];
        RECT label{edit.left, edit.top - px(15), edit.right, edit.top - px(2)};
        drawText(hdc, labels[index], label, fontSmall_, color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }

    // 截图模式下没有子窗口 EDIT，手动把输入框画出来
    if (screenshotMode_) {
        for (int index = 0; index < 4; ++index) {
            const RECT& edit = editRects_[index];
            fillRoundRect(hdc, edit, px(4), color::card, color::border);

            RECT valueRect{edit.left + px(6), edit.top, edit.right - px(6), edit.bottom};
            drawText(hdc, editText(index), valueRect, fontBody_, color::text,
                     DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        }
    }

    if (card.bottom - card.top >= px(190)) {
        RECT hint{card.left + pad, card.bottom - px(34), card.right - px(160),
                  card.bottom - px(12)};
        drawText(hdc, L"名称支持中文；内存可填 0", hint, fontSmall_, color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }
}

void GuiApp::drawControlCard(HDC hdc, const RECT& card) {
    drawCard(hdc, card, L"调度控制");

    const int pad = px(16);
    RECT status{card.left + pad, card.bottom - px(22), card.right - pad, card.bottom - px(4)};
    drawText(hdc, statusText_, status, fontSmall_, statusColor_,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

void GuiApp::drawStatsCard(HDC hdc, const RECT& card) {
    // [L3] 标题里带当前算法和调度次数，避免和四个 KPI 抢空间
    drawCard(hdc, card, L"运行统计 · " + toWide(snapshot_.schedulerName) +
                             L" · 调度 " + std::to_wstring(snapshot_.dispatchCount) +
                             L" 次");

    if (snapshot_.statistics.empty()) {
        RECT empty{card.left + px(16), card.top + px(38), card.right - px(16),
                   card.top + px(64)};
        drawText(hdc, L"还没有完成的进程", empty, fontSmall_, color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        return;
    }

    double sumTurnaround = 0.0;
    double sumWeighted = 0.0;
    for (const ProcessStatistics& statistic : snapshot_.statistics) {
        sumTurnaround += statistic.turnaroundTime;
        sumWeighted += statistic.weightedTurnaroundTime;
    }

    const double count = static_cast<double>(snapshot_.statistics.size());
    const std::wstring values[4] = {
        formatDouble(sumTurnaround / count, 1),
        formatDouble(sumWeighted / count, 2),
        std::to_wstring(snapshot_.completedCount) + L"/" +
            std::to_wstring(snapshot_.totalCount),
        formatDouble(snapshot_.cpuUtilization, 0) + L"%",
    };
    const wchar_t* labels[4] = {L"平均周转", L"平均带权", L"已完成", L"CPU 利用率"};

    const int pad = px(16);
    const int innerWidth = (card.right - card.left) - pad * 2;
    const int columnWidth = innerWidth / 4;
    const COLORREF valueColors[4] = {
        color::green, color::teal, color::amber, color::slate,
    };

    for (int index = 0; index < 4; ++index) {
        const int x = card.left + pad + index * columnWidth;

        RECT label{x + px(4), card.top + px(36), x + columnWidth - px(4), card.top + px(52)};
        drawText(hdc, labels[index], label, fontSmall_, color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        RECT value{x + px(4), card.top + px(50), x + columnWidth - px(4), card.top + px(76)};
        drawText(hdc, values[index], value, fontKpi_, valueColors[index],
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }
}

void GuiApp::drawGanttCard(HDC hdc, const RECT& card, bool chrome) {
    if (chrome) drawCard(hdc, card, L"甘特图");

    const int pad = px(16);
    const int contentTop = card.top + (chrome ? px(44) : px(14));
    const int contentBottom = card.bottom - px(14);
    const int labelWidth = px(76);
    const int plotLeft = card.left + pad + labelWidth;
    const int plotRight = card.right - pad;
    const int axisHeight = px(18);
    const int plotTop = contentTop + axisHeight;
    const int plotBottom = contentBottom;

    if (snapshot_.tick <= 0 || snapshot_.processes.empty()) {
        RECT empty{card.left + pad, contentTop, card.right - pad, contentTop + px(60)};
        drawText(hdc, L"运行几个 tick 后，这里会出现甘特图", empty, fontBody_,
                 color::textMuted, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        return;
    }

    const int maxTick = std::max(1, static_cast<int>(snapshot_.tick));
    const int tickWidth = std::max(1, (plotRight - plotLeft) / maxTick);
    const int step = std::max(1, maxTick / 8);

    for (int tick = 0; tick <= maxTick; tick += step) {
        const int x = plotLeft + tick * tickWidth;
        drawLine(hdc, x, plotTop, x, plotBottom, color::grid);

        RECT label{x - px(22), contentTop, x + px(22), contentTop + axisHeight};
        drawText(hdc, std::to_wstring(tick), label, fontSmall_, color::textMuted,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }

    const int rowCount = static_cast<int>(snapshot_.processes.size());
    const int rowHeight = std::min(
        px(22), std::max(px(12), (plotBottom - plotTop) / std::max(1, rowCount)));

    for (int index = 0; index < rowCount; ++index) {
        const ProcessView& process = snapshot_.processes[static_cast<std::size_t>(index)];
        const int top = plotTop + index * rowHeight;
        const int bottom = top + rowHeight;
        if (bottom > plotBottom) break;

        if (index % 2 == 1) {
            RECT band{plotLeft, top, plotRight, bottom};
            fillRect(hdc, band, color::rowAlt);
        }

        RECT nameRect{card.left + pad, top, plotLeft - px(8), bottom};
        drawText(hdc, toWide(process.processName), nameRect, fontSmall_, color::text,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        const COLORREF barColor =
            processPalette[process.processId % processPaletteSize];

        int runStart = -1;
        auto drawSegment = [&](int startTick, int endTick) {
            RECT bar{plotLeft + (startTick - 1) * tickWidth, top + px(3),
                     plotLeft + endTick * tickWidth, bottom - px(3)};
            if (bar.right - bar.left < px(2)) bar.right = bar.left + px(2);
            fillRoundRect(hdc, bar, px(3), barColor, barColor);
        };

        for (int tick = 1; tick <= maxTick; ++tick) {
            const bool ran =
                (tick - 1) < static_cast<int>(snapshot_.timeline.size()) &&
                snapshot_.timeline[static_cast<std::size_t>(tick - 1)].second ==
                    process.processId;

            if (ran && runStart < 0) runStart = tick;
            if (!ran && runStart >= 0) {
                drawSegment(runStart, tick - 1);
                runStart = -1;
            }
        }
        if (runStart >= 0) drawSegment(runStart, maxTick);

        drawLine(hdc, plotLeft, bottom - 1, plotRight, bottom - 1, color::grid);
    }

    drawLine(hdc, plotLeft, plotTop, plotLeft, plotBottom, color::textMuted);
    drawLine(hdc, plotLeft, plotBottom, plotRight, plotBottom, color::textMuted);

    const int currentX = plotLeft + maxTick * tickWidth;
    drawLine(hdc, currentX, plotTop, currentX, plotBottom, color::red);
}

void GuiApp::drawTraceCard(HDC hdc, const RECT& card, bool chrome) {
    if (chrome) drawCard(hdc, card, L"最近事件");

    const int pad = px(16);
    const int contentTop = card.top + (chrome ? px(44) : px(14));
    const int rowHeight = px(26);

    if (snapshot_.trace.empty()) {
        RECT empty{card.left + pad, contentTop, card.right - pad, contentTop + px(50)};
        drawText(hdc, L"暂无事件", empty, fontBody_, color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        return;
    }

    const int availableHeight = static_cast<int>(card.bottom - px(12) - contentTop);
    const int maxRows = std::max(1, availableHeight / rowHeight);
    int rowIndex = 0;

    for (int index = static_cast<int>(snapshot_.trace.size()) - 1;
         index >= 0 && rowIndex < maxRows; --index, ++rowIndex) {
        const TraceRecord& record = snapshot_.trace[static_cast<std::size_t>(index)];
        RECT row{card.left + pad, contentTop + rowIndex * rowHeight,
                 card.right - pad, contentTop + (rowIndex + 1) * rowHeight};

        RECT timeRect{row.left, row.top, row.left + px(46), row.bottom};
        drawText(hdc, L"t=" + std::to_wstring(record.time), timeRect, fontMono_,
                 color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        RECT pidRect{row.left + px(48), row.top, row.left + px(92), row.bottom};
        drawText(hdc, L"P" + std::to_wstring(record.processId), pidRect, fontSmall_,
                 color::textSecondary, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        std::wstring transition =
            toWide(std::string(getStateName(record.fromState)) + " -> " +
                   getStateName(record.toState));
        RECT transitionRect{row.left + px(96), row.top, row.right - px(72), row.bottom};
        drawText(hdc, transition, transitionRect, fontSmall_, color::textSecondary,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        RECT eventRect{row.right - px(64), row.top, row.right, row.bottom};
        drawText(hdc, toWide(record.eventName), eventRect, fontSmall_,
                 eventColor(record.eventName),
                 DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        drawLine(hdc, row.left, row.bottom - 1, row.right, row.bottom - 1, color::grid);
    }
}

void GuiApp::drawMemoryCard(HDC hdc, const RECT& card) {
    const int pad = px(16);
    if (!snapshot_.memory.initialized) {
        drawText(hdc, L"内存尚未初始化：菜单“内存 → 初始化内存 8 帧 / 4KB”",
                 {card.left + pad, card.top + px(14), card.right - pad, card.top + px(40)},
                 fontBody_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        return;
    }

    const MemorySnapshot& memory = snapshot_.memory;
    int y = card.top + px(8);

    // 最近一次访问摘要
    std::wstring eventText = L"还没有页面访问记录";
    const MemoryAccessEvent& event = memory.lastAccess;
    if (event.processId >= 0) {
        eventText = L"P" + std::to_wstring(event.processId) + L" 页" +
                    std::to_wstring(event.pageNumber) +
                    (event.write ? L"（写）" : L"（读）") + L"：";
        if (event.result == MemoryAccessResult::Hit) {
            eventText += L"命中 F" + std::to_wstring(event.targetFrame);
        } else if (event.result == MemoryAccessResult::Fault) {
            eventText += L"缺页";
            if (event.victimFrame >= 0) {
                eventText += L"；淘汰 P" + std::to_wstring(event.victimProcessId) +
                             L" 页" + std::to_wstring(event.victimPage) +
                             L"(F" + std::to_wstring(event.victimFrame) + L")";
            }
            if (event.wroteBack && event.swapSlot >= 0) {
                eventText += L"；写回 S" + std::to_wstring(event.swapSlot);
            }
            if (event.targetFrame >= 0) {
                eventText += L"；装入 F" + std::to_wstring(event.targetFrame);
            }
        } else if (event.result == MemoryAccessResult::SwapFull) {
            eventText += L"交换区已满，换入失败";
        } else {
            eventText += L"访问非法";
        }
    }

    RECT eventRect{card.left + pad, y, card.right - pad, y + px(22)};
    drawText(hdc, eventText, eventRect, fontSmall_, color::text,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    y += px(28);

    // [L6] 算法状态带：FIFO 队首 / LRU 最久未用 / Clock 指针
    const int stripHeight = px(52);
    const int stripLabelWidth = px(96);
    const int stripGap = px(5);
    const int slotCount = std::max(1, memory.totalFrames);
    const int slotWidth =
        (card.right - card.left - pad * 2 - stripLabelWidth - stripGap * (slotCount - 1)) /
        slotCount;

    std::wstring policyName;
    std::wstring policyHint;
    COLORREF policyColor = color::green;
    COLORREF policyLight = color::greenLight;
    if (memory.policy == PageReplacementPolicy::Fifo) {
        policyName = L"FIFO";
        policyHint = L"红标=最早装入";
        policyColor = color::slate;
        policyLight = color::slateLight;
    } else if (memory.policy == PageReplacementPolicy::Clock) {
        policyName = L"Clock";
        policyHint = L"指针 + 访问位";
        policyColor = color::purple;
        policyLight = color::purpleLight;
    } else {
        policyName = L"LRU";
        policyHint = L"红标=最久未用";
        policyColor = color::teal;
        policyLight = color::tealLight;
    }

    RECT policyBadge{card.left + pad, y, card.left + pad + px(58), y + px(18)};
    fillRoundRect(hdc, policyBadge, px(9), policyLight, policyLight);
    drawText(hdc, policyName, policyBadge, fontSmall_, policyColor,
             DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    drawText(hdc, policyHint,
             {card.left + pad, y + px(19), card.left + pad + stripLabelWidth, y + px(37)},
             fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    std::vector<const FrameView*> byFrame(static_cast<std::size_t>(slotCount), nullptr);
    for (const FrameView& frame : memory.frames) {
        if (frame.frame >= 0 && frame.frame < slotCount) {
            byFrame[static_cast<std::size_t>(frame.frame)] = &frame;
        }
    }

    // 物理帧 F0~F7 位置固定；只计算“下一个淘汰”的帧，红标跟着它走
    int nextVictimFrame = -1;
    if (memory.policy == PageReplacementPolicy::Fifo ||
        memory.policy == PageReplacementPolicy::Lru) {
        bool first = true;
        for (const FrameView* frame : byFrame) {
            if (!frame) continue;
            if (first) {
                nextVictimFrame = frame->frame;
                first = false;
                continue;
            }
            const FrameView* current =
                nextVictimFrame >= 0 ? byFrame[static_cast<std::size_t>(nextVictimFrame)]
                                     : nullptr;
            if (!current) continue;
            const bool earlier =
                memory.policy == PageReplacementPolicy::Fifo
                    ? (frame->loadedAt < current->loadedAt ||
                       (frame->loadedAt == current->loadedAt &&
                        frame->frame < current->frame))
                    : (frame->lastUsed < current->lastUsed ||
                       (frame->lastUsed == current->lastUsed &&
                        frame->frame < current->frame));
            if (earlier) nextVictimFrame = frame->frame;
        }
    } else {
        for (int offset = 0; offset < slotCount; ++offset) {
            const int frameIndex = (memory.clockHand + offset) % slotCount;
            const FrameView* frame = byFrame[static_cast<std::size_t>(frameIndex)];
            if (frame && !frame->referenced) {
                nextVictimFrame = frameIndex;
                break;
            }
        }
    }

    int chipX = card.left + pad + stripLabelWidth;
    for (int index = 0; index < slotCount; ++index) {
        const FrameView* frame = byFrame[static_cast<std::size_t>(index)];
        RECT chip{chipX, y, chipX + slotWidth, y + stripHeight};

        COLORREF fill = frame ? color::card : color::grayLight;
        COLORREF border = frame ? policyColor : color::border;
        COLORREF text = frame ? color::text : color::textMuted;
        if (frame && event.targetFrame == frame->frame) {
            fill = color::greenLight;
            border = color::green;
        }
        if (frame && event.victimFrame == frame->frame) {
            fill = color::redLight;
            border = color::red;
        }
        const bool handHere = memory.policy == PageReplacementPolicy::Clock &&
                              index == (memory.clockHand % slotCount);
        if (handHere) border = color::purple;
        fillRoundRect(hdc, chip, px(5), fill, border);

        if (frame && frame->frame == nextVictimFrame) {
            RECT victimBar{chip.left, chip.top + px(3), chip.left + px(3),
                           chip.bottom - px(3)};
            fillRect(hdc, victimBar, color::red);
        }

        RECT topLine{chip.left + px(5), chip.top + px(1), chip.right - px(4),
                     chip.top + px(17)};
        std::wstring frameLabel =
            frame ? L"F" + std::to_wstring(frame->frame) : L"-";
        if (memory.policy == PageReplacementPolicy::Clock && handHere) {
            frameLabel = L"▶ " + frameLabel;
        }
        drawText(hdc, frameLabel, topLine, fontSmall_,
                 frame ? policyColor : color::textMuted,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        if (memory.policy == PageReplacementPolicy::Clock) {
            const bool refSet = frame && frame->referenced;
            RECT refRect{chip.right - px(45), chip.top + px(2), chip.right - px(5),
                         chip.top + px(16)};
            fillRoundRect(hdc, refRect, px(7),
                          refSet ? color::greenLight : color::orangeLight,
                          refSet ? color::green : color::orange);
            drawText(hdc, frame ? (refSet ? L"R=1" : L"R=0") : L"R=-",
                     refRect, fontTableHead_,
                     refSet ? color::green : color::orange,
                     DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        }

        RECT body{chip.left + px(5), chip.top + px(17), chip.right - px(4),
                  chip.bottom - px(1)};
        if (frame) {
            drawText(hdc, L"P" + std::to_wstring(frame->processId) + L"/" +
                              std::to_wstring(frame->page),
                     body, fontMono_, text,
                     DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
            if (frame->dirty) {
                RECT dirty{chip.right - px(14), chip.top + px(17), chip.right - px(3),
                           chip.bottom - px(1)};
                drawText(hdc, L"脏", dirty, fontSmall_, color::orange,
                         DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
            }
        } else {
            drawText(hdc, L"空闲", body, fontSmall_, color::textMuted,
                     DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        }

        chipX += slotWidth + stripGap;
    }

    y += stripHeight + px(8);

    // 页表 + 交换区
    const int lowerBottom = card.bottom - px(26);
    const int totalWidth = card.right - card.left - pad * 2;
    const int leftWidth = static_cast<int>(totalWidth * 0.56);
    const int rightX = card.left + pad + leftWidth + px(12);

    drawText(hdc, L"页表", {card.left + pad, y, card.left + pad + leftWidth, y + px(16)},
             fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    drawText(hdc, L"交换区", {rightX, y, card.right - pad, y + px(16)},
             fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    y += px(18);

    int row = 0;
    for (const ProcessMemoryView& process : memory.processes) {
        if (y + row * px(17) > lowerBottom) break;
        std::wstring line = L"P" + std::to_wstring(process.processId) + L" ";
        for (std::size_t page = 0; page < process.pages.size(); ++page) {
            if (page > 0) line += L" ";
            const PageTableEntryView& entry = process.pages[page];
            if (entry.valid) {
                line += L"F" + std::to_wstring(entry.frame);
            } else if (entry.swapSlot >= 0) {
                line += L"S" + std::to_wstring(entry.swapSlot);
            } else {
                line += L"-";
            }
        }
        RECT lineRect{card.left + pad, y + row * px(17),
                      card.left + pad + leftWidth, y + (row + 1) * px(17)};
        drawText(hdc, line, lineRect, fontMono_, color::text,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        ++row;
    }

    row = 0;
    for (const SwapSlotView& slot : memory.swapSlots) {
        if (y + row * px(17) > lowerBottom) break;
        const std::wstring line = L"S" + std::to_wstring(slot.slot) + L" ← P" +
                                  std::to_wstring(slot.processId) + L"/" +
                                  std::to_wstring(slot.page);
        RECT lineRect{rightX, y + row * px(17), card.right - pad,
                      y + (row + 1) * px(17)};
        drawText(hdc, line, lineRect, fontMono_, color::text,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        ++row;
    }

    const std::wstring stats =
        L"命中 " + std::to_wstring(memory.hits) +
        L"  缺页 " + std::to_wstring(memory.pageFaults) +
        L"  置换 " + std::to_wstring(memory.replacements) +
        L"  换出 " + std::to_wstring(memory.swapOuts) +
        L"  " + (memory.policy == PageReplacementPolicy::Fifo
                     ? L"FIFO"
                     : (memory.policy == PageReplacementPolicy::Clock ? L"Clock"
                                                                      : L"LRU"));
    drawText(hdc, stats,
             {card.left + pad, card.bottom - px(22), card.right - pad, card.bottom - px(4)},
             fontSmall_, color::textMuted,
             DT_RIGHT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}

// [L7] 文件系统页签：目录、外存块位图、选中文件信息
void GuiApp::drawFileCard(HDC hdc, const RECT& card) {
    const int pad = px(16);
    if (!snapshot_.files.initialized) {
        drawText(hdc, L"文件系统尚未初始化：菜单“文件 → 初始化文件系统”",
                 {card.left + pad, card.top + px(14), card.right - pad, card.top + px(40)},
                 fontBody_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        return;
    }

    const FileSystemSnapshot& files = snapshot_.files;

    RECT header{card.left + pad, card.top + px(4), card.right - pad, card.top + px(24)};
    drawText(hdc, L"文件系统：" + std::to_wstring(files.blockCount) + L" 块 × " +
                       std::to_wstring(files.blockSize) + L"B，空闲 " +
                       std::to_wstring(files.freeBlocks) + L" 块",
             header, fontSmall_, color::textMuted,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // 左侧文件目录
    fillRoundRect(hdc, fileListRect_, px(6), color::background, color::border);
    RECT listHeader{fileListRect_.left + px(10), fileListRect_.top + px(2),
                    fileListRect_.right - px(10), fileListRect_.top + px(24)};
    drawText(hdc, L"文件名", listHeader, fontSmall_, color::textMuted,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    drawText(hdc, L"大小 / 首块", {fileListRect_.left + px(160), fileListRect_.top + px(2),
                                    fileListRect_.right - px(10), fileListRect_.top + px(24)},
             fontSmall_, color::textMuted, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    const int rowHeight = px(26);
    int rowTop = fileListRect_.top + rowHeight;
    for (std::size_t index = 0; index < files.files.size(); ++index) {
        if (rowTop + rowHeight > fileListRect_.bottom) break;
        const FileView& file = files.files[index];
        RECT row{fileListRect_.left + px(6), rowTop, fileListRect_.right - px(6),
                 rowTop + rowHeight};
        const bool selected = file.name == selectedFileName_;
        if (selected) fillRoundRect(hdc, row, px(4), color::selection, color::selection);

        RECT nameRect{row.left + px(6), row.top, row.left + px(154), row.bottom};
        drawText(hdc, toWide(file.name), nameRect, fontSmall_,
                 selected ? color::green : color::text,
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        RECT sizeRect{row.left + px(160), row.top, row.right - px(4), row.bottom};
        drawText(hdc, std::to_wstring(file.sizeBytes) + L"B  /  " +
                          std::to_wstring(file.firstBlock),
                 sizeRect, fontSmall_, color::textMuted,
                 DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
        rowTop += rowHeight;
    }
    if (files.files.empty()) {
        drawText(hdc, L"（空目录）", {fileListRect_.left + px(12), rowTop,
                                      fileListRect_.right - px(12), rowTop + rowHeight},
                 fontBody_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }

    // 右侧外存块位图
    const int gridLeft = fileListRect_.right + pad;
    const int gridRight = card.right - pad;
    RECT gridTitle{gridLeft, card.top + px(4), gridRight, card.top + px(24)};
    drawText(hdc, L"磁盘块（深绿 = 当前文件）", gridTitle, fontSmall_,
             color::textMuted, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    const int columns = 8;
    const int blockGap = px(5);
    const int blockWidth = (gridRight - gridLeft - blockGap * (columns - 1)) / columns;
    const int gridTop = card.top + px(32);
    const int infoHeight = px(62);
    const int gridBottom = card.bottom - infoHeight - px(10);
    const int rows = (files.blockCount + columns - 1) / columns;
    const int blockHeight = std::max(px(22), (gridBottom - gridTop -
                                              blockGap * (rows - 1)) / std::max(1, rows));

    for (int index = 0; index < files.blockCount; ++index) {
        const int column = index % columns;
        const int row = index / columns;
        RECT box{gridLeft + column * (blockWidth + blockGap),
                 gridTop + row * (blockHeight + blockGap),
                 gridLeft + column * (blockWidth + blockGap) + blockWidth,
                 gridTop + row * (blockHeight + blockGap) + blockHeight};

        const DiskBlockView& block = files.blocks[static_cast<std::size_t>(index)];
        bool belongsToSelected = false;
        int ownerFileIndex = -1;
        if (!selectedFileName_.empty()) {
            for (std::size_t fileIndex = 0; fileIndex < files.files.size(); ++fileIndex) {
                const FileView& file = files.files[fileIndex];
                for (int blockIndex : file.blocks) {
                    if (blockIndex != index) continue;
                    ownerFileIndex = static_cast<int>(fileIndex);
                    if (file.name == selectedFileName_) belongsToSelected = true;
                }
            }
        }

        COLORREF fill = block.used ? color::greenLight : color::background;
        COLORREF border = block.used ? color::green : color::border;
        COLORREF text = block.used ? color::text : color::textMuted;
        if (ownerFileIndex >= 0) {
            const COLORREF ownerColor =
                processPalette[ownerFileIndex % processPaletteSize];
            border = ownerColor;
            text = ownerColor;
        }
        if (belongsToSelected) {
            fill = color::accent;
            border = color::accent;
            text = color::card;
        }

        fillRoundRect(hdc, box, px(4), fill, border);
        drawText(hdc, L"B" + std::to_wstring(index), box, fontSmall_, text,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }

    // 选中文件信息
    RECT info{gridLeft, card.bottom - infoHeight, gridRight, card.bottom - px(8)};
    if (selectedFileName_.empty()) {
        drawText(hdc, L"点击左侧文件名查看块链和内容", info, fontSmall_,
                 color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    } else {
        for (const FileView& file : files.files) {
            if (file.name != selectedFileName_) continue;
            std::wstring blockChain;
            for (std::size_t index = 0; index < file.blocks.size(); ++index) {
                if (index > 0) blockChain += L" -> ";
                blockChain += std::to_wstring(file.blocks[index]);
            }
            std::wstring content = toWide(file.name);
            std::string raw;
            if (kernel_->readFile(file.name, &raw)) content = toWide(raw);
            if (content.size() > 80) content = content.substr(0, 80) + L"...";

            RECT line1{info.left, info.top, info.right, info.top + px(18)};
            drawText(hdc, L"选中：" + toWide(file.name) + L"  " +
                              std::to_wstring(file.sizeBytes) + L"B  块链 " + blockChain,
                     line1, fontSmall_, color::text, DT_LEFT | DT_SINGLELINE | DT_VCENTER |
                                                   DT_END_ELLIPSIS);
            RECT line2{info.left, info.top + px(18), info.right, info.bottom};
            drawText(hdc, content, line2, fontMono_, color::textMuted,
                     DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
            break;
        }
    }
}

// [L8] 线程页签：进程内线程列表 + 线程状态
void GuiApp::drawThreadCard(HDC hdc, const RECT& card) {
    const int pad = px(16);
    const ThreadSnapshot& threads = snapshot_.threads;

    drawText(hdc, L"线程总数 " + std::to_wstring(threads.totalThreads) +
                       L"，当前执行 " + std::to_wstring(threads.runningThreads),
             {card.left + pad, card.top + px(4), card.right - pad, card.top + px(24)},
             fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    fillRoundRect(hdc, threadListRect_, px(6), color::background, color::border);
    RECT listHeader{threadListRect_.left + px(10), threadListRect_.top + px(2),
                    threadListRect_.right - px(10), threadListRect_.top + px(24)};
    drawText(hdc, L"进程 / 线程", listHeader, fontSmall_, color::textMuted,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    drawText(hdc, L"状态 / CPU", {threadListRect_.left + px(180),
                                   threadListRect_.top + px(2),
                                   threadListRect_.right - px(10),
                                   threadListRect_.top + px(24)},
             fontSmall_, color::textMuted, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

    const int rowHeight = px(26);
    int rowTop = threadListRect_.top + rowHeight;
    int flatIndex = 0;
    for (const ProcessThreadView& process : threads.processes) {
        for (const ThreadView& thread : process.threads) {
            if (rowTop + rowHeight > threadListRect_.bottom) break;
            RECT row{threadListRect_.left + px(6), rowTop,
                     threadListRect_.right - px(6), rowTop + rowHeight};
            const bool selected = thread.threadId == selectedThreadId_;
            if (selected) fillRoundRect(hdc, row, px(4), color::selection, color::selection);

            std::wstring label = L"P" + std::to_wstring(thread.processId) +
                                 L" / " + toWide(thread.name);
            RECT nameRect{row.left + px(6), row.top, row.left + px(176), row.bottom};
            drawText(hdc, label, nameRect, fontSmall_,
                     selected ? color::green : color::text,
                     DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

            const wchar_t* stateText = L"就绪";
            COLORREF stateColor = color::teal;
            if (thread.state == ThreadState::Running) {
                stateText = L"执行";
                stateColor = color::green;
            } else if (thread.state == ThreadState::Blocked) {
                stateText = L"阻塞";
                stateColor = color::orange;
            } else if (thread.state == ThreadState::Terminated) {
                stateText = L"终止";
                stateColor = color::textMuted;
            }

            RECT stateRect{row.left + px(180), row.top, row.right - px(4), row.bottom};
            drawText(hdc, std::wstring(stateText) + L"  " +
                              std::to_wstring(thread.cpuTicks) + L" tick",
                     stateRect, fontSmall_, stateColor,
                     DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
            rowTop += rowHeight;
            ++flatIndex;
        }
    }
    if (threads.totalThreads == 0) {
        drawText(hdc, L"还没有线程，选中进程后“线程 → 为选中进程创建线程”",
                 {threadListRect_.left + px(12), rowTop, threadListRect_.right - px(12),
                  rowTop + rowHeight},
                 fontSmall_, color::textMuted, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }

    // 右侧信息
    const int infoLeft = threadListRect_.right + pad;
    RECT infoTitle{infoLeft, card.top + px(38), card.right - pad, card.top + px(60)};
    drawText(hdc, L"线程说明", infoTitle, fontBody_, color::text,
             DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    std::wostringstream info;
    info << L"线程是调度单位，进程是资源单位。\n";
    info << L"同一进程的线程共享：地址空间、打开文件、信号量。\n";
    info << L"每个线程有自己的 TCB：线程 ID、状态、CPU tick。\n\n";
    if (selectedThreadId_ >= 0) {
        bool found = false;
        for (const ProcessThreadView& process : threads.processes) {
            for (const ThreadView& thread : process.threads) {
                if (thread.threadId != selectedThreadId_) continue;
                found = true;
                const wchar_t* stateText = L"就绪";
                if (thread.state == ThreadState::Running) stateText = L"执行";
                else if (thread.state == ThreadState::Blocked) stateText = L"阻塞";
                else if (thread.state == ThreadState::Terminated) stateText = L"终止";
                info << L"选中：P" << thread.processId << L" / "
                     << toWide(thread.name) << L"\n";
                info << L"状态：" << stateText << L"   CPU："
                     << thread.cpuTicks << L" tick\n";
                info << L"该进程线程数：" << process.threads.size() << L"\n";
            }
        }
        if (!found) info << L"选中线程已不存在\n";
    } else {
        info << L"点击左侧线程行查看详情\n";
    }

    RECT infoRect{infoLeft, card.top + px(64), card.right - pad,
                  card.bottom - px(14)};
    drawText(hdc, info.str(), infoRect, fontSmall_, color::textSecondary,
             DT_LEFT | DT_TOP | DT_WORDBREAK);
}

void GuiApp::drawButton(HDC hdc, const UiButton& button) {
    COLORREF fill = color::card;
    COLORREF border = color::border;
    COLORREF text = color::text;

    if (!button.enabled) {
        fill = RGB(242, 246, 238);
        border = RGB(218, 228, 208);
        text = RGB(150, 160, 145);
    } else if (button.primary) {
        fill = button.pressed ? color::accentPressed
                              : (button.hover ? color::accentHover : color::accent);
        border = fill;
        text = color::card;
    } else if (button.danger) {
        fill = button.pressed ? RGB(248, 214, 214)
                              : (button.hover ? RGB(253, 236, 236) : color::redLight);
        border = color::red;
        text = color::red;
    } else {
        fill = button.pressed ? RGB(226, 241, 204)
                              : (button.hover ? RGB(243, 250, 232) : color::card);
        border = color::border;
        text = color::text;
    }

    fillRoundRect(hdc, button.rect, px(6), fill, border);
    drawText(hdc, button.text, button.rect, fontBody_, text,
             DT_CENTER | DT_SINGLELINE | DT_VCENTER);
}

} // namespace osim::gui
