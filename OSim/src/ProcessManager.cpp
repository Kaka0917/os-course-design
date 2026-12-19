#include "ProcessManager.h"

#include <algorithm>

namespace osim {

// ============================================================
// [L1] 第 1 层：创建进程、进程表、就绪队列
// [L2] 第 2 层：7 状态迁移表、阻塞队列、挂起状态查询
// ============================================================

ProcessId ProcessManager::createProcess(const std::string& processName,
                                        int totalCpuTime,
                                        int priority,
                                        int memoryKB,
                                        TickCount currentTick) {
    ProcessId processId = nextProcessId_++;

    auto process = std::make_unique<ProcessControlBlock>();
    process->processId = processId;
    process->processName = processName;
    process->processState = ProcessState::New;
    process->priority = priority;
    process->arrivalTime = currentTick;
    process->totalCpuTime = totalCpuTime;
    process->remainingCpuTime = totalCpuTime;
    process->memoryKB = memoryKB;
    process->blockReason = BlockReason::None;   // [L2]

    processTable_[processId] = std::move(process);
    return processId;
}

ProcessControlBlock* ProcessManager::findProcess(ProcessId processId) {
    auto position = processTable_.find(processId);
    return position == processTable_.end() ? nullptr : position->second.get();
}

const ProcessControlBlock* ProcessManager::findProcess(ProcessId processId) const {
    auto position = processTable_.find(processId);
    return position == processTable_.end() ? nullptr : position->second.get();
}

bool ProcessManager::containsProcess(ProcessId processId) const {
    return processTable_.find(processId) != processTable_.end();
}

// [L2] 7 状态迁移表：行是当前状态，列是目标状态。
// 1 表示合法，0 表示非法。所有活动状态都可以被外部终止。
bool ProcessManager::isLegalTransition(ProcessState from, ProcessState to) {
    static const bool table[7][7] = {
        /* New           */ {0, 1, 1, 0, 0, 0, 0},
        /* Ready         */ {0, 0, 1, 1, 0, 0, 1},
        /* ReadySuspend  */ {0, 1, 0, 0, 0, 0, 1},
        /* Running       */ {0, 1, 1, 0, 1, 0, 1},
        /* Blocked       */ {0, 1, 0, 0, 0, 1, 1},
        /* BlockedSuspend*/ {0, 0, 1, 0, 1, 0, 1},
        /* Terminated    */ {0, 0, 0, 0, 0, 0, 0},
    };

    const int fromIndex = static_cast<int>(from);
    const int toIndex = static_cast<int>(to);
    if (fromIndex < 0 || fromIndex >= 7 || toIndex < 0 || toIndex >= 7) {
        return false;
    }
    return table[fromIndex][toIndex] != 0;
}

// [L2] 统一迁移入口：先查表，再从旧队列摘除、改状态、加入新队列。
bool ProcessManager::transitionTo(ProcessId processId, ProcessState newState) {
    ProcessControlBlock* process = findProcess(processId);
    if (!process) return false;
    if (!isLegalTransition(process->processState, newState)) return false;

    removeFromQueue(processId, process->processState);
    process->processState = newState;
    addToQueue(processId, newState);
    return true;
}

// [L1] 第 1 层的三个入口保留，内部改走 transitionTo。
bool ProcessManager::moveToReady(ProcessId processId) {
    return transitionTo(processId, ProcessState::Ready);
}

bool ProcessManager::moveToRunning(ProcessId processId) {
    return transitionTo(processId, ProcessState::Running);
}

bool ProcessManager::markAsTerminated(ProcessId processId) {
    return transitionTo(processId, ProcessState::Terminated);
}

void ProcessManager::removeFromQueue(ProcessId processId, ProcessState state) {
    auto eraseFrom = [&](std::deque<ProcessId>& queue) {
        auto position = std::find(queue.begin(), queue.end(), processId);
        if (position != queue.end()) queue.erase(position);
    };

    if (state == ProcessState::Ready) {
        eraseFrom(readyQueue_);
    } else if (state == ProcessState::Blocked) {
        eraseFrom(blockedQueue_);
    }
}

void ProcessManager::addToQueue(ProcessId processId, ProcessState state) {
    auto pushUnique = [&](std::deque<ProcessId>& queue) {
        if (std::find(queue.begin(), queue.end(), processId) == queue.end()) {
            queue.push_back(processId);
        }
    };

    if (state == ProcessState::Ready) {
        pushUnique(readyQueue_);
    } else if (state == ProcessState::Blocked) {
        pushUnique(blockedQueue_);
    }
}

// [L2] 阻塞队列按阻塞先后排序
std::vector<ProcessId> ProcessManager::getBlockedProcessIds() const {
    return std::vector<ProcessId>(blockedQueue_.begin(), blockedQueue_.end());
}

// [L2] 挂起状态不单独维护队列，直接扫描进程表
std::vector<ProcessId> ProcessManager::getSuspendedProcessIds() const {
    std::vector<ProcessId> suspended;
    for (ProcessId processId : getAllProcessIds()) {
        const ProcessControlBlock* process = findProcess(processId);
        if (process->processState == ProcessState::ReadySuspend ||
            process->processState == ProcessState::BlockedSuspend) {
            suspended.push_back(processId);
        }
    }
    return suspended;
}

std::size_t ProcessManager::getSuspendedCount() const {
    return getSuspendedProcessIds().size();
}

std::vector<ProcessId> ProcessManager::getAllProcessIds() const {
    std::vector<ProcessId> processIds;
    processIds.reserve(processTable_.size());

    for (const auto& entry : processTable_) {
        processIds.push_back(entry.first);
    }

    std::sort(processIds.begin(), processIds.end());
    return processIds;
}

} // namespace osim
