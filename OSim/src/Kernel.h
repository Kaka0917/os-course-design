#pragma once

#include "Config.h"
#include "Trace.h"
#include "FileSystem.h"
#include "Message.h"
#include "Thread.h"
#include "ProcessManager.h"
#include "Memory.h"
#include "Resource.h"
#include "Scheduler.h"
#include "Sync.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace osim {

// ============================================================
// [L1] 第 1 层：时钟、创建/终止、FCFS、统计、快照
// [L2] 第 2 层：block / wakeup / suspend / activate、7 状态
// [L3] 第 3 层：RR / SJF / 优先级、时间片、算法对比
// [L4] 第 4 层：信号量、P/V、互斥、等待队列
// [L5] 第 5 层：银行家算法、资源分配、安全性/死锁检测
// [L6] 第 6 层：分页、页面置换、交换区、缺页阻塞
// [L7] 第 7 层：单级目录、文件读写、外存块分配
// [L8] 第 8 层：线程 TCB、线程状态、线程调度
// ============================================================

struct ProcessStatistics {
    ProcessId processId = 0;
    std::string processName;
    TickCount arrivalTime = 0;
    TickCount finishTime = 0;
    int totalCpuTime = 0;
    double turnaroundTime = 0;
    double weightedTurnaroundTime = 0;
    double waitTime = 0;
};

// [L3] 同一组进程在不同算法下的对比结果
struct SchedulingComparison {
    std::string algorithm;
    double averageTurnaround = 0;
    double averageWeightedTurnaround = 0;
    double averageWait = 0;
    double cpuUtilization = 0;
    int dispatchCount = 0;
    int completedCount = 0;
};

// GUI 用的进程快照：只读，不暴露 ProcessManager 内部结构。
struct ProcessView {
    ProcessId processId = 0;
    std::string processName;
    ProcessState processState = ProcessState::New;
    int priority = 0;
    int totalCpuTime = 0;
    int remainingCpuTime = 0;
    TickCount arrivalTime = 0;
    TickCount finishTime = -1;
    bool isRunning = false;
    BlockReason blockReason = BlockReason::None;   // [L2]
};

// 内核门面：第 1 层只负责“时钟推进 + 调度 + 记账”。
class Kernel {
public:
    explicit Kernel(const Config& config);

    void advanceTick();                  // 推进 1 个 tick
    void advanceTicks(int tickCount);    // 连续推进 tickCount 个 tick

    ProcessId createProcess(const std::string& processName,
                            int totalCpuTime,
                            int priority,
                            int memoryKB);

    bool terminateProcess(ProcessId processId);

    // [L2] 进程控制原语
    bool blockProcess(ProcessId processId,
                      BlockReason reason = BlockReason::Manual,
                      const std::string& note = "");
    bool wakeupProcess(ProcessId processId);
    bool suspendProcess(ProcessId processId);
    bool activateProcess(ProcessId processId);

    // [L3] 调度算法切换与时间片
    bool setScheduler(const std::string& algorithmName);
    bool setTimeQuantum(int quantum);
    std::string getSchedulerName() const;
    int getTimeQuantum() const;
    int getTotalDispatchCount() const;
    std::vector<SchedulingComparison> compareSchedulers() const;
    void printSchedulingComparison() const;

    // [L4] 信号量 / 互斥
    bool createSemaphore(const std::string& name, int initialValue);
    bool semaphoreWait(ProcessId processId, const std::string& name);
    bool semaphoreSignal(const std::string& name);
    std::vector<SemaphoreView> getSemaphoreViews() const;
    std::size_t getSemaphoreCount() const { return syncManager_.getSemaphoreCount(); }
    void printSemaphores() const;

    // [L4] 生产者-消费者：empty/full/mutex + 有界缓冲区
    bool initializeBoundedBuffer(int capacity);
    bool produce(ProcessId processId, const std::string& item);
    bool consume(ProcessId processId, std::string* outItem = nullptr);
    std::vector<std::string> getBufferItems() const;
    int getBufferSize() const { return buffer_.getSize(); }
    int getBufferCapacity() const { return buffer_.getCapacity(); }

    // [L5] 银行家算法 / 资源分配 / 死锁检测
    bool initializeResources(const std::vector<int>& total,
                             const std::vector<int>& defaultMaxDemand);
    bool registerResourceProcess(ProcessId processId,
                                 const std::vector<int>& maxDemand);
    ResourceRequestResult requestResources(ProcessId processId,
                                            const std::vector<int>& request,
                                            bool ignoreSafety = false);
    bool releaseResources(ProcessId processId, const std::vector<int>& release);
    bool releaseAllResources(ProcessId processId);
    SafetyResult checkResourceSafety() const;
    std::vector<ProcessId> detectDeadlockedProcesses() const;
    ResourceSnapshot getResourceSnapshot() const;

    // [L6] 内存管理 / 分页 / 页面置换 / 交换
    bool initializeMemory(int totalFrames, int frameSizeKb,
                          const std::string& policy = "LRU");
    bool registerMemoryProcess(ProcessId processId, int pageCount);
    MemoryAccessResult accessMemoryPage(ProcessId processId, int pageNumber,
                                        bool write);
    bool swapOutProcess(ProcessId processId);
    bool setPageReplacementPolicy(const std::string& policy);
    AddressTranslationResult translateAddress(ProcessId processId,
                                              int logicalAddress) const;
    MemorySnapshot getMemorySnapshot() const;

    // [L7] 文件系统 / 外存
    bool initializeFileSystem(int blockCount = 32, int blockSize = 1024);
    bool createFile(const std::string& name, int sizeBytes);
    bool appendFile(const std::string& name, int bytes);
    bool deleteFile(const std::string& name);
    bool readFile(const std::string& name, std::string* outContent) const;
    FileSystemSnapshot getFileSnapshot() const;

    // [L8] 线程
    bool createThread(ProcessId processId, const std::string& name = "");
    bool terminateThread(int threadId);
    bool blockThread(int threadId);
    bool wakeupThread(int threadId);
    ThreadSnapshot getThreadSnapshot() const;
    int getThreadCount(ProcessId processId) const;

    // [L4] 进程通信：信箱
    bool sendMessage(ProcessId from, ProcessId to, const std::string& text);
    bool receiveMessage(ProcessId owner, MessageView* outMessage);
    std::vector<MailboxView> getMailboxSnapshot() const;

    void printProcessTable() const;
    void printTraceRecords() const;
    void printGanttChart() const;
    void printStatistics() const;
    void printQueues() const;             // [L2]

    TickCount getCurrentTick() const { return currentTick_; }
    ProcessId getRunningProcessId() const { return runningProcessId_; }
    std::string getProcessName(ProcessId processId) const;
    const Config& getConfig() const { return config_; }

    // GUI 只读快照
    std::vector<ProcessView> getProcessView() const;
    const std::vector<std::pair<TickCount, ProcessId>>& getTimeline() const { return runningTimeline_; }
    const std::vector<ProcessStatistics>& getStatistics() const { return completedStatistics_; }
    const std::vector<TraceRecord>& getTraceRecords() const { return traceRecorder_.getAllRecords(); }
    std::size_t getReadyCount() const { return processManager_.readyQueue().size(); }
    bool hasActiveProcesses() const { return hasActiveProcess(); }
    double getCpuUtilization() const;

    // [L2] 队列查询
    std::vector<ProcessId> getReadyProcessIds() const;
    std::vector<ProcessId> getBlockedProcessIds() const;
    std::vector<ProcessId> getSuspendedProcessIds() const;
    std::size_t getBlockedCount() const { return processManager_.getBlockedCount(); }
    std::size_t getSuspendedCount() const { return processManager_.getSuspendedCount(); }

private:
    void dispatchNextProcess();
    void finishProcess(ProcessId processId);
    bool hasActiveProcess() const;

    // [L4] 被 P(empty/full) 阻塞时，记住“唤醒后要继续做的那一步”
    void completePendingProduce(ProcessId processId);
    void completePendingConsume(ProcessId processId);
    std::unordered_map<ProcessId, std::string> pendingProduce_;
    std::unordered_set<ProcessId> pendingConsume_;

    // [L6] 缺页阻塞：页已换入，等 I/O tick 后唤醒
    struct PendingPageFault {
        int pageNumber = 0;
        bool write = false;
        int ticksLeft = 0;
    };
    void completePendingPageFaults();
    std::unordered_map<ProcessId, PendingPageFault> pendingPageFaults_;

    Config config_;
    TickCount currentTick_ = 0;
    ProcessId runningProcessId_ = -1;

    ProcessManager processManager_;
    std::unique_ptr<Scheduler> scheduler_;
    int currentQuantumUsed_ = 0;   // [L3] 当前进程已用掉的时间片
    SyncManager syncManager_;      // [L4] 命名信号量
    BoundedBuffer buffer_;         // [L4] 生产者-消费者缓冲区
    ResourceManager resourceManager_;              // [L5]
    std::vector<int> defaultResourceMaxDemand_;    // [L5]
    MemoryManager memoryManager_;                  // [L6]
    FileManager fileManager_;                      // [L7]
    ThreadManager threadManager_;                  // [L8]
    MessageQueue messageQueue_;                    // [L4] 通信
    Trace traceRecorder_;
    std::vector<std::pair<TickCount, ProcessId>> runningTimeline_;  // (tick, 本 tick 运行者)
    std::vector<ProcessStatistics> completedStatistics_;
};

} // namespace osim
