#pragma once

#include "Types.h"
#include "ProcessControlBlock.h"

#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace osim {

// ============================================================
// [L1] 第 1 层：进程表、就绪队列、New/Ready/Running/Terminated
// [L2] 第 2 层：7 状态迁移、阻塞队列、挂起状态查询
// ============================================================

// 进程表 + 就绪/阻塞队列 + 状态迁移。
class ProcessManager {
public:
    ProcessId createProcess(const std::string& processName,
                            int totalCpuTime,
                            int priority,
                            int memoryKB,
                            TickCount currentTick);

    ProcessControlBlock* findProcess(ProcessId processId);
    const ProcessControlBlock* findProcess(ProcessId processId) const;
    bool containsProcess(ProcessId processId) const;

    // [L2] 通用状态迁移：检查合法表、维护队列、改状态
    bool transitionTo(ProcessId processId, ProcessState newState);
    static bool isLegalTransition(ProcessState from, ProcessState to);

    // [L1] 原有迁移入口，内部改为调用 transitionTo
    bool moveToReady(ProcessId processId);
    bool moveToRunning(ProcessId processId);
    bool markAsTerminated(ProcessId processId);

    std::deque<ProcessId>& readyQueue() { return readyQueue_; }
    const std::deque<ProcessId>& readyQueue() const { return readyQueue_; }
    bool isReadyQueueEmpty() const { return readyQueue_.empty(); }

    // [L2] 阻塞/挂起队列查询
    std::vector<ProcessId> getBlockedProcessIds() const;
    std::vector<ProcessId> getSuspendedProcessIds() const;
    std::size_t getBlockedCount() const { return blockedQueue_.size(); }
    std::size_t getSuspendedCount() const;

    std::vector<ProcessId> getAllProcessIds() const;
    std::size_t getProcessCount() const { return processTable_.size(); }

private:
    void removeFromQueue(ProcessId processId, ProcessState state);
    void addToQueue(ProcessId processId, ProcessState state);

    std::unordered_map<ProcessId, std::unique_ptr<ProcessControlBlock>> processTable_;
    std::deque<ProcessId> readyQueue_;
    std::deque<ProcessId> blockedQueue_;   // [L2] 活动阻塞队列
    ProcessId nextProcessId_ = 1;
};

} // namespace osim
