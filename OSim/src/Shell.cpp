#include "Shell.h"

#include <iostream>
#include <sstream>

namespace osim {

// ============================================================
// [L1] 第 1 层：create / ps / run / step / trace / gantt / stat / kill
// [L2] 第 2 层：block / wakeup / suspend / activate / queues
// [L3] 第 3 层：sched / quantum / compare
// [L4] 第 4 层：sem create / sem list / sem wait / sem signal
// ============================================================

namespace {

bool parseInteger(const std::string& text, int& value) {
    try {
        std::size_t position = 0;
        int parsedValue = std::stoi(text, &position);
        if (position != text.size()) return false;
        value = parsedValue;
        return true;
    } catch (...) {
        return false;
    }
}

// [L2] block 命令的可选原因参数
BlockReason parseBlockReason(const std::string& text) {
    if (text == "event") return BlockReason::Event;
    if (text == "io") return BlockReason::Io;
    if (text == "sem" || text == "semaphore") return BlockReason::Semaphore;
    return BlockReason::Manual;
}

} // namespace

void Shell::printHelp() const {
    std::cout <<
        "命令：\n"
        "  create <名字> <burst> <优先级> [内存KB]   创建进程\n"
        "  ps                                       查看进程表\n"
        "  run <n>                                  推进 n 个 tick（默认 1）\n"
        "  step                                     推进 1 个 tick 并显示进程表\n"
        "  trace                                    查看状态迁移记录\n"
        "  gantt                                    查看文本甘特图\n"
        "  stat                                     查看周转时间统计\n"
        "  kill <pid>                               终止进程\n"
        "  block <pid> [原因]                       主动阻塞（仅运行中进程）\n"
        "  wakeup <pid>                             唤醒阻塞进程\n"
        "  suspend <pid>                            挂起进程\n"
        "  activate <pid>                           激活挂起进程\n"
        "  queues                                   查看就绪/阻塞/挂起队列\n"
        "  sched [fcfs|rr|sjf|priority]             查看/切换调度算法\n"
        "  quantum [n]                              查看/设置 RR 时间片\n"
        "  compare                                  同一组进程跑四种算法并对比\n"
        "  sem create <name> <value>                创建/初始化信号量\n"
        "  sem list                                 查看信号量\n"
        "  sem wait <name>                          当前运行进程执行 P\n"
        "  sem signal <name>                        执行 V\n"
        "  now                                      查看当前虚拟时间\n"
        "  help                                     帮助\n"
        "  exit                                     退出\n";
}

std::vector<std::string> Shell::splitCommandLine(const std::string& commandLine) {
    std::istringstream input(commandLine);
    std::vector<std::string> arguments;
    std::string token;

    while (input >> token) {
        arguments.push_back(token);
    }
    return arguments;
}

bool Shell::executeCommand(const std::string& commandLine) {
    std::vector<std::string> arguments = splitCommandLine(commandLine);
    if (arguments.empty()) return true;

    const std::string& command = arguments[0];

    if (command == "help") {
        printHelp();
        return true;
    }

    if (command == "exit" || command == "quit") {
        return false;
    }

    if (command == "create") {
        if (arguments.size() < 4) {
            std::cout << "用法：create <名字> <burst> <优先级> [内存KB]\n";
            return true;
        }

        int totalCpuTime = 0;
        int priority = 0;
        int memoryKB = 0;

        if (!parseInteger(arguments[2], totalCpuTime) ||
            !parseInteger(arguments[3], priority) ||
            (arguments.size() >= 5 && !parseInteger(arguments[4], memoryKB))) {
            std::cout << "[ERR] burst/优先级/内存必须是整数\n";
            return true;
        }

        ProcessId processId =
            kernel_.createProcess(arguments[1], totalCpuTime, priority, memoryKB);

        if (processId < 0) {
            std::cout << "[ERR] 创建失败：名字不能为空，burst 必须 > 0\n";
        } else {
            std::cout << "[ok] pid=" << processId << "  " << arguments[1]
                      << " 已创建，状态=活动就绪\n";
        }
        return true;
    }

    if (command == "ps") {
        kernel_.printProcessTable();
        return true;
    }

    // [L3] 调度算法切换
    if (command == "sched" || command == "algo" || command == "algorithm") {
        if (arguments.size() < 2) {
            std::cout << "[sched] 当前算法=" << kernel_.getSchedulerName()
                      << "  时间片=" << kernel_.getTimeQuantum() << "\n"
                      << "        可选：fcfs / rr / sjf / priority\n";
            return true;
        }

        if (kernel_.setScheduler(arguments[1])) {
            std::cout << "[ok] 调度算法已切换为 " << kernel_.getSchedulerName() << "\n";
        } else {
            std::cout << "[ERR] 未知算法；可选 fcfs / rr / sjf / priority\n";
        }
        return true;
    }

    // [L3] RR 时间片
    if (command == "quantum" || command == "q") {
        if (arguments.size() < 2) {
            std::cout << "[quantum] 当前时间片=" << kernel_.getTimeQuantum() << "\n";
            return true;
        }

        int quantum = 0;
        if (!parseInteger(arguments[1], quantum) || quantum < 1) {
            std::cout << "[ERR] 时间片必须是 >=1 的整数\n";
            return true;
        }

        kernel_.setTimeQuantum(quantum);
        std::cout << "[ok] 时间片已设置为 " << kernel_.getTimeQuantum() << "\n";
        return true;
    }

    // [L3] 同一组进程在四种算法下的指标对比
    if (command == "compare") {
        kernel_.printSchedulingComparison();
        return true;
    }

    // [L2] 队列查看
    if (command == "queues") {
        kernel_.printQueues();
        return true;
    }

    // [L4] 信号量
    if (command == "sem") {
        if (arguments.size() < 2) {
            std::cout << "用法：sem create <name> <value> | sem list | "
                         "sem wait <name> | sem signal <name>\n";
            return true;
        }

        const std::string& action = arguments[1];

        if (action == "create") {
            if (arguments.size() < 4) {
                std::cout << "用法：sem create <name> <value>\n";
                return true;
            }

            int initialValue = 0;
            if (!parseInteger(arguments[3], initialValue) || initialValue < 0) {
                std::cout << "[ERR] 信号量初值必须是 >=0 的整数\n";
                return true;
            }

            if (kernel_.createSemaphore(arguments[2], initialValue)) {
                std::cout << "[ok] 信号量 " << arguments[2] << " = "
                          << initialValue << "\n";
            } else {
                std::cout << "[ERR] 创建失败：名字为空或信号量已存在\n";
            }
            return true;
        }

        if (action == "list") {
            kernel_.printSemaphores();
            return true;
        }

        if (action == "wait") {
            if (arguments.size() < 3) {
                std::cout << "用法：sem wait <name>\n";
                return true;
            }

            const ProcessId runningProcessId = kernel_.getRunningProcessId();
            if (runningProcessId < 0) {
                std::cout << "[ERR] CPU 空闲；先 step/run 让一个进程上 CPU\n";
                return true;
            }

            if (kernel_.semaphoreWait(runningProcessId, arguments[2])) {
                std::cout << "[ok] P" << runningProcessId << " P("
                          << arguments[2] << ")\n";
            } else {
                std::cout << "[ERR] 信号量不存在，或当前进程不在执行态\n";
            }
            return true;
        }

        if (action == "signal") {
            if (arguments.size() < 3) {
                std::cout << "用法：sem signal <name>\n";
                return true;
            }

            if (kernel_.semaphoreSignal(arguments[2])) {
                std::cout << "[ok] V(" << arguments[2] << ")\n";
            } else {
                std::cout << "[ERR] 信号量不存在\n";
            }
            return true;
        }

        std::cout << "未知的 sem 子命令\n";
        return true;
    }

    // [L2] 主动阻塞：只有当前正在运行的进程可以调用
    if (command == "block") {
        if (arguments.size() < 2) {
            std::cout << "用法：block <pid> [manual|event|io|sem]\n";
            return true;
        }

        ProcessId processId = 0;
        if (!parseInteger(arguments[1], processId)) {
            std::cout << "[ERR] pid 必须是整数\n";
            return true;
        }

        const BlockReason reason =
            arguments.size() >= 3 ? parseBlockReason(arguments[2]) : BlockReason::Manual;

        if (kernel_.blockProcess(processId, reason, "shell")) {
            std::cout << "[ok] P" << processId << " 已阻塞（原因="
                      << getBlockReasonName(reason) << "）\n";
        } else {
            std::cout << "[ERR] 只有正在运行的进程才能主动阻塞；先 run 到它上 CPU\n";
        }
        return true;
    }

    // [L2] 唤醒：活动阻塞 -> 活动就绪；静止阻塞 -> 静止就绪
    if (command == "wakeup") {
        if (arguments.size() < 2) {
            std::cout << "用法：wakeup <pid>\n";
            return true;
        }

        ProcessId processId = 0;
        if (!parseInteger(arguments[1], processId)) {
            std::cout << "[ERR] pid 必须是整数\n";
            return true;
        }

        if (kernel_.wakeupProcess(processId)) {
            std::cout << "[ok] P" << processId << " 已唤醒\n";
        } else {
            std::cout << "[ERR] 进程不在阻塞态\n";
        }
        return true;
    }

    // [L2] 挂起：就绪/执行/阻塞 -> 对应的静止状态
    if (command == "suspend") {
        if (arguments.size() < 2) {
            std::cout << "用法：suspend <pid>\n";
            return true;
        }

        ProcessId processId = 0;
        if (!parseInteger(arguments[1], processId)) {
            std::cout << "[ERR] pid 必须是整数\n";
            return true;
        }

        if (kernel_.suspendProcess(processId)) {
            std::cout << "[ok] P" << processId << " 已挂起\n";
        } else {
            std::cout << "[ERR] 当前状态不能挂起（只允许就绪/执行/阻塞）\n";
        }
        return true;
    }

    // [L2] 激活：静止就绪 -> 活动就绪；静止阻塞 -> 活动阻塞
    if (command == "activate") {
        if (arguments.size() < 2) {
            std::cout << "用法：activate <pid>\n";
            return true;
        }

        ProcessId processId = 0;
        if (!parseInteger(arguments[1], processId)) {
            std::cout << "[ERR] pid 必须是整数\n";
            return true;
        }

        if (kernel_.activateProcess(processId)) {
            std::cout << "[ok] P" << processId << " 已激活\n";
        } else {
            std::cout << "[ERR] 进程不在挂起态\n";
        }
        return true;
    }

    if (command == "run") {
        int tickCount = 1;
        if (arguments.size() >= 2 && !parseInteger(arguments[1], tickCount)) {
            std::cout << "[ERR] run 的参数必须是整数\n";
            return true;
        }
        if (tickCount < 1) tickCount = 1;

        kernel_.advanceTicks(tickCount);
        std::cout << "[run] 当前 t=" << kernel_.getCurrentTick() << "  CPU=";

        ProcessId runningProcessId = kernel_.getRunningProcessId();
        if (runningProcessId < 0) {
            std::cout << "空闲\n";
        } else {
            std::cout << "P" << runningProcessId
                      << "(" << kernel_.getProcessName(runningProcessId) << ")\n";
        }
        return true;
    }

    if (command == "step") {
        kernel_.advanceTicks(1);
        std::cout << "[step] t=" << kernel_.getCurrentTick() << "\n";
        kernel_.printProcessTable();
        return true;
    }

    if (command == "trace") {
        kernel_.printTraceRecords();
        return true;
    }

    if (command == "gantt") {
        kernel_.printGanttChart();
        return true;
    }

    if (command == "stat") {
        kernel_.printStatistics();
        return true;
    }

    if (command == "kill") {
        if (arguments.size() < 2) {
            std::cout << "用法：kill <pid>\n";
            return true;
        }

        ProcessId processId = 0;
        if (!parseInteger(arguments[1], processId)) {
            std::cout << "[ERR] pid 必须是整数\n";
            return true;
        }

        if (kernel_.terminateProcess(processId)) {
            std::cout << "[ok] pid=" << processId << " 已终止\n";
        } else {
            std::cout << "[ERR] 进程不存在或已经终止\n";
        }
        return true;
    }

    if (command == "now") {
        std::cout << "t=" << kernel_.getCurrentTick() << "\n";
        return true;
    }

    std::cout << "[ERR] 未知命令：" << command << "（输入 help 查看命令）\n";
    return true;
}

void Shell::runShell() {
    std::cout << "OSim 0.4 - 第 4 层：进程同步\n";
    std::cout << "输入 help 查看命令；sem 创建/查看信号量，sem wait/signal 做 P/V。\n\n";

    std::string line;
    while (true) {
        std::cout << "osim> ";
        if (!std::getline(std::cin, line)) break;

        // 脚本文件/管道可能带 UTF-8 BOM，去掉它，避免第一条命令变成 "\xEF\xBB\xBFcreate"
        if (line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }

        if (line.empty()) continue;
        if (!executeCommand(line)) break;
    }

    std::cout << "bye\n";
}

} // namespace osim
