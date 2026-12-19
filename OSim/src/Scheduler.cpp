#include "Scheduler.h"
#include "ProcessManager.h"

#include <algorithm>
#include <cctype>

namespace osim {

// ============================================================
// [L1] FCFS
// [L3] RR / SJF / 优先级
// ============================================================

ProcessId FcfsScheduler::selectNextProcess(std::deque<ProcessId>& readyQueue,
                                           ProcessManager& processManager) {
    (void)processManager;
    return readyQueue.empty() ? -1 : readyQueue.front();
}

RrScheduler::RrScheduler(int quantum) : quantum_(std::max(1, quantum)) {}

ProcessId RrScheduler::selectNextProcess(std::deque<ProcessId>& readyQueue,
                                         ProcessManager& processManager) {
    (void)processManager;
    return readyQueue.empty() ? -1 : readyQueue.front();
}

ProcessId SjfScheduler::selectNextProcess(std::deque<ProcessId>& readyQueue,
                                          ProcessManager& processManager) {
    if (readyQueue.empty()) return -1;

    ProcessId bestId = readyQueue.front();
    const ProcessControlBlock* best = processManager.findProcess(bestId);
    if (!best) return -1;

    for (ProcessId processId : readyQueue) {
        const ProcessControlBlock* process = processManager.findProcess(processId);
        if (!process) continue;

        if (process->remainingCpuTime < best->remainingCpuTime ||
            (process->remainingCpuTime == best->remainingCpuTime &&
             process->arrivalTime < best->arrivalTime) ||
            (process->remainingCpuTime == best->remainingCpuTime &&
             process->arrivalTime == best->arrivalTime && processId < bestId)) {
            bestId = processId;
            best = process;
        }
    }
    return bestId;
}

ProcessId PriorityScheduler::selectNextProcess(std::deque<ProcessId>& readyQueue,
                                               ProcessManager& processManager) {
    if (readyQueue.empty()) return -1;

    ProcessId bestId = readyQueue.front();
    const ProcessControlBlock* best = processManager.findProcess(bestId);
    if (!best) return -1;

    for (ProcessId processId : readyQueue) {
        const ProcessControlBlock* process = processManager.findProcess(processId);
        if (!process) continue;

        if (process->priority < best->priority ||
            (process->priority == best->priority &&
             process->arrivalTime < best->arrivalTime) ||
            (process->priority == best->priority &&
             process->arrivalTime == best->arrivalTime && processId < bestId)) {
            bestId = processId;
            best = process;
        }
    }
    return bestId;
}

std::unique_ptr<Scheduler> makeScheduler(const std::string& algorithmName,
                                         int quantum) {
    std::string name = algorithmName;
    //它先复制一份 name，因为参数是 const std::string&，不能直接改调用者的字符串。
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });

    if (name == "fcfs") {
        return std::make_unique<FcfsScheduler>();
    }
    if (name == "rr") {
        return std::make_unique<RrScheduler>(quantum);
    }
    if (name == "sjf") {
        return std::make_unique<SjfScheduler>();
    }
    if (name == "priority" || name == "prio") {
        return std::make_unique<PriorityScheduler>();
    }
    return nullptr;
}

} // namespace osim
