#pragma once

#include "Types.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace osim {

// ============================================================
// [L8] 第 8 层：线程机制（模拟线程）
// ============================================================

enum class ThreadState {
    Ready,
    Running,
    Blocked,
    Terminated
};

struct ThreadView {
    int threadId = -1;
    ProcessId processId = -1;
    std::string name;
    ThreadState state = ThreadState::Ready;
    int cpuTicks = 0;
};

struct ProcessThreadView {
    ProcessId processId = -1;
    std::vector<ThreadView> threads;
};

struct ThreadSnapshot {
    std::vector<ProcessThreadView> processes;
    int totalThreads = 0;
    int runningThreads = 0;
};

class ThreadManager {
public:
    void registerProcess(ProcessId processId);
    void removeProcess(ProcessId processId);

    bool createThread(ProcessId processId, const std::string& name = "");
    bool terminateThread(int threadId);
    bool blockThread(int threadId);
    bool wakeupThread(int threadId);

    // 进程每执行 1 tick 调用：在当前进程的线程间按时间片轮转
    void tickProcess(ProcessId processId, int timeQuantum);
    // 进程被阻塞/挂起/抢占/结束时，清掉“正在运行”的线程
    void pauseProcess(ProcessId processId);

    bool containsThread(int threadId) const;
    bool belongsToProcess(int threadId, ProcessId processId) const;
    ProcessId getOwningProcess(int threadId) const;
    ThreadState getThreadState(int threadId) const;
    int getThreadCount(ProcessId processId) const;

    ThreadSnapshot snapshot() const;

private:
    struct ThreadControlBlock {
        int threadId = -1;
        ProcessId processId = -1;
        std::string name;
        ThreadState state = ThreadState::Ready;
        int cpuTicks = 0;
        int quantumUsed = 0;
    };

    int findThread(int threadId) const;
    int nextThreadInProcess(ProcessId processId) const;
    int currentThread(ProcessId processId) const;
    void scheduleNext(ProcessId processId);

    std::vector<ThreadControlBlock> threads_;
    std::unordered_map<ProcessId, int> currentThread_;
    int nextThreadId_ = 1;
};

} // namespace osim
