#include "Kernel.h"

#include "Text.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace osim {

// ============================================================
// [L1] 第 1 层：时钟、创建/终止、FCFS、统计
// [L2] 第 2 层：block / wakeup / suspend / activate、7 状态
// [L3] 第 3 层：RR / SJF / 优先级、时间片、算法对比
// [L4] 第 4 层：信号量、P/V、互斥、等待队列
// [L5] 第 5 层：银行家算法、资源分配、安全性/死锁检测
// [L6] 第 6 层：分页、页面置换、交换区、缺页阻塞
// [L7] 第 7 层：单级目录、文件读写、外存块分配
// [L8] 第 8 层：线程 TCB、线程状态、线程调度
// ============================================================

namespace {

std::string formatTwoDecimals(double value) {
    std::ostringstream output;
    output << std::fixed << std::setprecision(2) << value;
    return output.str();
}

} // namespace

Kernel::Kernel(const Config& config) : config_(config), buffer_(config.bufferCapacity) {
    scheduler_ = makeScheduler("fcfs", config_.quantum);
}

ProcessId Kernel::createProcess(const std::string& processName,
                                int totalCpuTime,
                                int priority,
                                int memoryKB) {
    if (processName.empty() || totalCpuTime <= 0) return -1;

    ProcessId processId = processManager_.createProcess(
        processName, totalCpuTime, priority, memoryKB, currentTick_);
    processManager_.moveToReady(processId);
    threadManager_.registerProcess(processId);   // [L8] 默认主线程 T1

    // [L5] 资源管理初始化后，新进程自动登记默认最大需求
    if (resourceManager_.isInitialized()) {
        registerResourceProcess(processId, defaultResourceMaxDemand_);
    }

    // [L6] 内存管理初始化后，按 memoryKB 自动建页表
    if (memoryManager_.isInitialized()) {
        const int pages = memoryKB <= 0
                              ? 1
                              : (memoryKB + memoryManager_.getFrameSizeKb() - 1) /
                                    memoryManager_.getFrameSizeKb();
        registerMemoryProcess(processId, pages);
    }

    traceRecorder_.recordEvent(
        currentTick_,
        processId,
        "create",
        ProcessState::New,
        ProcessState::Ready,
        processName + " totalCpuTime=" + std::to_string(totalCpuTime) +
            " priority=" + std::to_string(priority));

    return processId;
}

bool Kernel::terminateProcess(ProcessId processId) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState == ProcessState::Terminated) return false;
    // [L2] 终止也走状态表，避免从 New 等非法状态终止
    if (!ProcessManager::isLegalTransition(process->processState, ProcessState::Terminated)) {
        return false;
    }

    if (runningProcessId_ == processId) {
        runningProcessId_ = -1;
        currentQuantumUsed_ = 0;   // [L3]
    }

    traceRecorder_.recordEvent(
        currentTick_,
        processId,
        "terminate",
        process->processState,
        ProcessState::Terminated,
        "用户终止");

    const bool terminated = processManager_.markAsTerminated(processId);
    if (terminated) {
        syncManager_.removeProcess(processId);   // [L4] 清掉信号量等待队列
        pendingProduce_.erase(processId);        // [L4]
        pendingConsume_.erase(processId);        // [L4]
        resourceManager_.removeProcess(processId); // [L5] 终止即释放全部资源
        memoryManager_.removeProcess(processId);   // [L6] 释放物理帧和交换页
        pendingPageFaults_.erase(processId);       // [L6]
        threadManager_.removeProcess(processId);   // [L8] 终止所有线程
        messageQueue_.clearProcess(processId);     // [L4] 清空信箱
    }
    return terminated;
}

// ============================================================
// [L2] 进程控制原语
// ============================================================

bool Kernel::blockProcess(ProcessId processId, BlockReason reason, const std::string& note) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process) return false;

    // [L2] 主动阻塞只能由正在 CPU 上运行的进程发起
    if (processId != runningProcessId_ ||
        process->processState != ProcessState::Running) {
        return false;
    }

    const ProcessState previousState = process->processState;
    if (!processManager_.transitionTo(processId, ProcessState::Blocked)) {
        return false;
    }

    process->blockReason = reason;
    runningProcessId_ = -1;
    currentQuantumUsed_ = 0;   // [L3]
    threadManager_.pauseProcess(processId);   // [L8] 进程阻塞，线程让出 CPU

    std::string traceNote = std::string("[L2] 原因=") + getBlockReasonName(reason);
    if (!note.empty()) traceNote += " " + note;
    traceRecorder_.recordEvent(
        currentTick_, processId, "block", previousState, ProcessState::Blocked, traceNote);
    return true;
}

bool Kernel::wakeupProcess(ProcessId processId) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process) return false;

    ProcessState targetState;
    if (process->processState == ProcessState::Blocked) {
        targetState = ProcessState::Ready;
    } else if (process->processState == ProcessState::BlockedSuspend) {
        targetState = ProcessState::ReadySuspend;   // 事件发生时进程处于挂起态
    } else {
        return false;
    }

    const ProcessState previousState = process->processState;
    if (!processManager_.transitionTo(processId, targetState)) {
        return false;
    }

    process->blockReason = BlockReason::None;
    syncManager_.removeProcess(processId);   // [L4] 手动唤醒时取消信号量等待
    pendingProduce_.erase(processId);        // [L4] 手动唤醒时取消未完成的 P/V
    pendingConsume_.erase(processId);        // [L4]
    pendingPageFaults_.erase(processId);     // [L6] 手动唤醒时取消缺页等待
    traceRecorder_.recordEvent(
        currentTick_, processId, "wakeup", previousState, targetState, "[L2] 唤醒");
    return true;
}

bool Kernel::suspendProcess(ProcessId processId) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process) return false;

    ProcessState targetState;
    switch (process->processState) {
    case ProcessState::Running:
    case ProcessState::Ready:
        targetState = ProcessState::ReadySuspend;
        break;
    case ProcessState::Blocked:
        targetState = ProcessState::BlockedSuspend;
        break;
    default:
        return false;
    }

    const ProcessState previousState = process->processState;
    if (!processManager_.transitionTo(processId, targetState)) {
        return false;
    }
    if (previousState == ProcessState::Running) {
        runningProcessId_ = -1;
        currentQuantumUsed_ = 0;   // [L3]
    }
    threadManager_.pauseProcess(processId);   // [L8] 挂起时线程让出 CPU

    traceRecorder_.recordEvent(
        currentTick_, processId, "suspend", previousState, targetState, "[L2] 挂起");

    // [L6] 挂起时把该进程的有效页写到交换区，释放物理帧
    if (memoryManager_.isInitialized() && memoryManager_.containsProcess(processId)) {
        const bool swapped = memoryManager_.swapOutProcess(processId);
        traceRecorder_.recordEvent(
            currentTick_, processId, "swap_out", targetState, targetState,
            swapped ? "[L6] 页已换出" : "[L6] 交换区不足，换出失败");
    }
    return true;
}

bool Kernel::activateProcess(ProcessId processId) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process) return false;

    ProcessState targetState;
    if (process->processState == ProcessState::ReadySuspend) {
        targetState = ProcessState::Ready;
    } else if (process->processState == ProcessState::BlockedSuspend) {
        targetState = ProcessState::Blocked;
    } else {
        return false;
    }

    const ProcessState previousState = process->processState;
    if (!processManager_.transitionTo(processId, targetState)) {
        return false;
    }

    traceRecorder_.recordEvent(
        currentTick_, processId, "activate", previousState, targetState, "[L2] 激活");
    return true;
}

// ============================================================
// [L3] 调度算法切换 / 时间片 / 指标对比
// ============================================================

bool Kernel::setScheduler(const std::string& algorithmName) {
    std::unique_ptr<Scheduler> next = makeScheduler(algorithmName, config_.quantum);
    if (!next) return false;

    scheduler_ = std::move(next);
    currentQuantumUsed_ = 0;
    return true;
}

bool Kernel::setTimeQuantum(int quantum) {
    if (quantum < 1) return false;

    config_.quantum = quantum;
    if (scheduler_ && scheduler_->getKind() == SchedulerKind::RoundRobin) {
        scheduler_ = makeScheduler("rr", config_.quantum);
    }
    currentQuantumUsed_ = 0;
    return true;
}

std::string Kernel::getSchedulerName() const {
    if (!scheduler_) return "?";

    std::string name = scheduler_->getAlgorithmName();
    if (scheduler_->getKind() == SchedulerKind::RoundRobin) {
        name += " (q=" + std::to_string(config_.quantum) + ")";
    }
    return name;
}

int Kernel::getTimeQuantum() const {
    return config_.quantum;
}

int Kernel::getTotalDispatchCount() const {
    int total = 0;
    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);
        total += process->dispatchCount;
    }
    return total;
}

std::vector<SchedulingComparison> Kernel::compareSchedulers() const {
    struct ProcessSpec {
        std::string name;
        int totalCpuTime = 0;
        int priority = 0;
        int memoryKB = 0;
    };

    std::vector<ProcessSpec> specs;
    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);
        if (process->totalCpuTime <= 0) continue;
        specs.push_back({process->processName, process->totalCpuTime,
                         process->priority, process->memoryKB});
    }
    if (specs.empty()) return {};

    const char* algorithms[] = {"fcfs", "rr", "sjf", "priority"};
    std::vector<SchedulingComparison> results;

    for (const char* algorithm : algorithms) {
        Config simulationConfig = config_;
        Kernel simulation(simulationConfig);//每一种算法建一个独立的内核
        if (!simulation.setScheduler(algorithm)) continue;

        for (const ProcessSpec& spec : specs) {
            simulation.createProcess(spec.name, spec.totalCpuTime, spec.priority,
                                     spec.memoryKB);
        }

        // 防御性上限：正常情况会在所有进程终止时提前停止
        simulation.advanceTicks(100000);

        const std::vector<ProcessStatistics>& statistics = simulation.getStatistics();
        if (statistics.empty()) continue;

        SchedulingComparison row;
        row.algorithm = simulation.getSchedulerName();
        row.completedCount = static_cast<int>(statistics.size());
        row.cpuUtilization = simulation.getCpuUtilization();
        row.dispatchCount = simulation.getTotalDispatchCount();

        for (const ProcessStatistics& item : statistics) {
            row.averageTurnaround += item.turnaroundTime;
            row.averageWeightedTurnaround += item.weightedTurnaroundTime;
            row.averageWait += item.waitTime;
        }

        const double count = static_cast<double>(statistics.size());
        row.averageTurnaround /= count;
        row.averageWeightedTurnaround /= count;
        row.averageWait /= count;
        results.push_back(row);//同一组进程在某一种算法下的统计结果压入总统计结果当中.
    }

    return results;
}

void Kernel::printSchedulingComparison() const {
    const std::vector<SchedulingComparison> rows = compareSchedulers();
    if (rows.empty()) {
        std::cout << "还没有进程，先 create 几个再 compare。\n";
        return;
    }

    std::cout << padToDisplayWidth("算法", 18)
              << padToDisplayWidth("平均周转", 10)
              << padToDisplayWidth("平均带权", 10)
              << padToDisplayWidth("平均等待", 10)
              << padToDisplayWidth("CPU利用率", 12)
              << "调度次数\n";
    std::cout << std::string(72, '-') << "\n";

    for (const SchedulingComparison& row : rows) {
        std::cout << padToDisplayWidth(row.algorithm, 18)
                  << padToDisplayWidth(formatTwoDecimals(row.averageTurnaround), 10)
                  << padToDisplayWidth(formatTwoDecimals(row.averageWeightedTurnaround), 10)
                  << padToDisplayWidth(formatTwoDecimals(row.averageWait), 10)
                  << padToDisplayWidth(formatTwoDecimals(row.cpuUtilization) + "%", 12)
                  << row.dispatchCount << "\n";
    }
}


// ============================================================
// [L4] 信号量 / 互斥
// ============================================================

bool Kernel::createSemaphore(const std::string& name, int initialValue) {
    return syncManager_.createSemaphore(name, initialValue);
}

bool Kernel::semaphoreWait(ProcessId processId, const std::string& name) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState != ProcessState::Running) return false;
    if (processId != runningProcessId_) return false;

    Semaphore* semaphore = syncManager_.findSemaphore(name);
    if (!semaphore) return false;

    const bool willBlock = semaphore->wait(processId);
    if (willBlock) {
        // 复用第 2 层的 block：执行 -> 活动阻塞，并记录 BlockReason::Semaphore
        if (!blockProcess(processId, BlockReason::Semaphore, "sem=" + name)) {
            semaphore->removeWaiter(processId);
            return false;
        }
    } else {
        traceRecorder_.recordEvent(
            currentTick_, processId, "sem_wait", ProcessState::Running,
            ProcessState::Running,
            "sem=" + name + " value=" + std::to_string(semaphore->getValue()));
    }
    return true;
}

bool Kernel::semaphoreSignal(const std::string& name) {
    Semaphore* semaphore = syncManager_.findSemaphore(name);
    if (!semaphore) return false;

    ProcessId wokenProcessId = semaphore->signal();
    while (wokenProcessId >= 0) {
        ProcessControlBlock* process = processManager_.findProcess(wokenProcessId);
        if (process && process->processState == ProcessState::Blocked) {
            // 唤醒前先把被阻塞的 produce/consume 续做掉
            if (name == "empty") {
                completePendingProduce(wokenProcessId);
            } else if (name == "full") {
                completePendingConsume(wokenProcessId);
            }
        }

        if (wakeupProcess(wokenProcessId)) break;
        wokenProcessId = semaphore->signal();
    }
    return true;
}

std::vector<SemaphoreView> Kernel::getSemaphoreViews() const {
    return syncManager_.getSemaphoreViews();
}

void Kernel::printSemaphores() const {
    const std::vector<SemaphoreView> views = syncManager_.getSemaphoreViews();
    if (views.empty()) {
        std::cout << "还没有信号量，先 sem create <name> <value>。\n";
        return;
    }

    std::cout << padToDisplayWidth("名称", 16)
              << padToDisplayWidth("值", 8)
              << "等待队列\n";
    std::cout << std::string(48, '-') << "\n";
    for (const SemaphoreView& view : views) {
        std::string waiters;
        for (ProcessId processId : view.waitingProcessIds) {
            if (!waiters.empty()) waiters += " ";
            waiters += "P" + std::to_string(processId);
        }
        if (waiters.empty()) waiters = "（空）";

        std::cout << padToDisplayWidth(view.name, 16)
                  << padToDisplayWidth(std::to_string(view.value), 8)
                  << waiters << "\n";
    }
}

// [L4] 生产者-消费者：empty / full / mutex
bool Kernel::initializeBoundedBuffer(int capacity) {
    if (capacity < 1) return false;

    config_.bufferCapacity = capacity;
    buffer_.reset(capacity);
    syncManager_.clear();

    return syncManager_.createSemaphore("empty", capacity) &&
           syncManager_.createSemaphore("full", 0) &&
           syncManager_.createSemaphore("mutex", 1);
}

bool Kernel::produce(ProcessId processId, const std::string& item) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState != ProcessState::Running) return false;

    if (!semaphoreWait(processId, "empty")) return false;
    if (process->processState != ProcessState::Running) {
        // 缓冲区满，记住 item；V(empty) 唤醒时由 completePendingProduce 续做
        if (buffer_.isFull()) pendingProduce_[processId] = item;
        return true;
    }

    if (!semaphoreWait(processId, "mutex")) return false;
    if (process->processState != ProcessState::Running) return true;  // 等锁，已阻塞

    const bool produced = buffer_.produce(item);
    semaphoreSignal("mutex");
    semaphoreSignal("full");
    return produced;
}

bool Kernel::consume(ProcessId processId, std::string* outItem) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState != ProcessState::Running) return false;

    if (!semaphoreWait(processId, "full")) return false;
    if (process->processState != ProcessState::Running) {
        // 缓冲区空，记住“唤醒后要消费”；V(full) 唤醒时续做
        if (buffer_.isEmpty()) pendingConsume_.insert(processId);
        return true;
    }

    if (!semaphoreWait(processId, "mutex")) return false;
    if (process->processState != ProcessState::Running) return true;  // 等锁，已阻塞

    std::string item;
    const bool consumed = buffer_.consume(item);
    if (consumed && outItem) *outItem = item;

    semaphoreSignal("mutex");
    semaphoreSignal("empty");
    return consumed;
}

std::vector<std::string> Kernel::getBufferItems() const {
    return std::vector<std::string>(buffer_.getItems().begin(), buffer_.getItems().end());
}

void Kernel::completePendingProduce(ProcessId processId) {
    auto position = pendingProduce_.find(processId);
    if (position == pendingProduce_.end()) return;

    const std::string item = position->second;
    pendingProduce_.erase(position);

    if (buffer_.produce(item)) {
        semaphoreSignal("full");
    }
}

void Kernel::completePendingConsume(ProcessId processId) {
    if (pendingConsume_.erase(processId) == 0) return;

    std::string item;
    if (buffer_.consume(item)) {
        semaphoreSignal("empty");
    }
}

// [L6] 缺页 I/O 完成：页已经在 fault 时换入，这里等 tick 到点后唤醒
void Kernel::completePendingPageFaults() {
    std::vector<ProcessId> ready;
    for (auto& entry : pendingPageFaults_) {
        if (--entry.second.ticksLeft <= 0) {
            ready.push_back(entry.first);
        }
    }

    for (ProcessId processId : ready) {
        pendingPageFaults_.erase(processId);
        wakeupProcess(processId);
    }
}

// ============================================================
// [L5] 银行家算法 / 资源分配
// ============================================================

bool Kernel::initializeResources(const std::vector<int>& total,
                                 const std::vector<int>& defaultMaxDemand) {
    if (static_cast<int>(total.size()) != ResourceManager::kResourceCount) return false;
    for (int value : total) {
        if (value < 0) return false;
    }

    defaultResourceMaxDemand_ =
        (static_cast<int>(defaultMaxDemand.size()) == ResourceManager::kResourceCount)
            ? defaultMaxDemand
            : std::vector<int>{3, 2, 2};

    resourceManager_.initialize(total);
    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);
        if (process->processState != ProcessState::Terminated) {
            resourceManager_.registerProcess(processId, defaultResourceMaxDemand_);
        }
    }
    return true;
}

bool Kernel::registerResourceProcess(ProcessId processId,
                                     const std::vector<int>& maxDemand) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState == ProcessState::Terminated) return false;
    return resourceManager_.registerProcess(processId, maxDemand);
}

ResourceRequestResult Kernel::requestResources(ProcessId processId,
                                               const std::vector<int>& request,
                                               bool ignoreSafety) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState != ProcessState::Running) {
        return ResourceRequestResult::Invalid;
    }

    return ignoreSafety ? resourceManager_.forceRequest(processId, request)
                        : resourceManager_.request(processId, request);
}

bool Kernel::releaseResources(ProcessId processId,
                              const std::vector<int>& release) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState != ProcessState::Running) return false;
    return resourceManager_.release(processId, release);
}

bool Kernel::releaseAllResources(ProcessId processId) {
    return resourceManager_.releaseAll(processId);
}

SafetyResult Kernel::checkResourceSafety() const {
    return resourceManager_.checkSafety();
}

std::vector<ProcessId> Kernel::detectDeadlockedProcesses() const {
    return resourceManager_.detectDeadlockedProcesses();
}

ResourceSnapshot Kernel::getResourceSnapshot() const {
    return resourceManager_.snapshot();
}

// ============================================================
// [L6] 内存管理 / 分页 / 页面置换 / 交换
// ============================================================

bool Kernel::initializeMemory(int totalFrames, int frameSizeKb,
                              const std::string& policy) {
    if (totalFrames <= 0 || frameSizeKb <= 0) return false;

    std::string upper = policy;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    const PageReplacementPolicy replacement =
        upper == "FIFO" ? PageReplacementPolicy::Fifo
                        : (upper == "CLOCK" ? PageReplacementPolicy::Clock
                                            : PageReplacementPolicy::Lru);

    memoryManager_.initialize(totalFrames, frameSizeKb, replacement);
    pendingPageFaults_.clear();

    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);
        if (!process || process->processState == ProcessState::Terminated) continue;

        const int pages = process->memoryKB <= 0
                              ? 1
                              : (process->memoryKB + frameSizeKb - 1) / frameSizeKb;
        memoryManager_.registerProcess(processId, pages);
    }
    return true;
}

bool Kernel::registerMemoryProcess(ProcessId processId, int pageCount) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState == ProcessState::Terminated) return false;
    return memoryManager_.registerProcess(processId, pageCount);
}

MemoryAccessResult Kernel::accessMemoryPage(ProcessId processId, int pageNumber,
                                            bool write) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState != ProcessState::Running) {
        return MemoryAccessResult::Invalid;
    }

    const MemoryAccessResult result =
        memoryManager_.accessPage(processId, pageNumber, write, currentTick_);
    if (result == MemoryAccessResult::Fault) {
        blockProcess(processId, BlockReason::PageFault,
                     "page=" + std::to_string(pageNumber));
        pendingPageFaults_[processId] = {pageNumber, write, 2};
    }
    return result;
}

bool Kernel::swapOutProcess(ProcessId processId) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState == ProcessState::Terminated) return false;
    return memoryManager_.swapOutProcess(processId);
}

bool Kernel::setPageReplacementPolicy(const std::string& policy) {
    std::string upper = policy;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });

    if (upper == "FIFO") return memoryManager_.setPolicy(PageReplacementPolicy::Fifo);
    if (upper == "LRU") return memoryManager_.setPolicy(PageReplacementPolicy::Lru);
    if (upper == "CLOCK") return memoryManager_.setPolicy(PageReplacementPolicy::Clock);
    return false;
}

AddressTranslationResult Kernel::translateAddress(ProcessId processId,
                                                  int logicalAddress) const {
    return memoryManager_.translate(processId, logicalAddress);
}

MemorySnapshot Kernel::getMemorySnapshot() const {
    return memoryManager_.snapshot();
}

// ============================================================
// [L7] 文件系统 / 外存
// ============================================================

bool Kernel::initializeFileSystem(int blockCount, int blockSize) {
    return fileManager_.initialize(blockCount, blockSize);
}

bool Kernel::createFile(const std::string& name, int sizeBytes) {
    return fileManager_.createFile(name, sizeBytes);
}

bool Kernel::appendFile(const std::string& name, int bytes) {
    return fileManager_.appendFile(name, bytes);
}

bool Kernel::deleteFile(const std::string& name) {
    return fileManager_.deleteFile(name);
}

bool Kernel::readFile(const std::string& name, std::string* outContent) const {
    return fileManager_.readFile(name, outContent);
}

FileSystemSnapshot Kernel::getFileSnapshot() const {
    return fileManager_.snapshot();
}

// ============================================================
// [L8] 线程
// ============================================================

bool Kernel::createThread(ProcessId processId, const std::string& name) {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process || process->processState == ProcessState::Terminated) return false;
    return threadManager_.createThread(processId, name);
}

bool Kernel::terminateThread(int threadId) {
    const ProcessId processId = threadManager_.getOwningProcess(threadId);
    if (!threadManager_.terminateThread(threadId)) return false;

    // [L8] 最后一个线程退出时，进程没有可调度实体，按进程语义一起终止
    if (processId >= 0 && threadManager_.getThreadCount(processId) == 0) {
        terminateProcess(processId);
    }
    return true;
}

bool Kernel::blockThread(int threadId) {
    return threadManager_.blockThread(threadId);
}

bool Kernel::wakeupThread(int threadId) {
    return threadManager_.wakeupThread(threadId);
}

ThreadSnapshot Kernel::getThreadSnapshot() const {
    return threadManager_.snapshot();
}

int Kernel::getThreadCount(ProcessId processId) const {
    return threadManager_.getThreadCount(processId);
}

// [L4] 进程通信：信箱
bool Kernel::sendMessage(ProcessId from, ProcessId to, const std::string& text) {
    const ProcessControlBlock* sender = processManager_.findProcess(from);
    const ProcessControlBlock* receiver = processManager_.findProcess(to);
    if (!sender || !receiver) return false;
    if (sender->processState == ProcessState::Terminated ||
        receiver->processState == ProcessState::Terminated) {
        return false;
    }
    return messageQueue_.send(from, to, text);
}

bool Kernel::receiveMessage(ProcessId owner, MessageView* outMessage) {
    const ProcessControlBlock* process = processManager_.findProcess(owner);
    if (!process || process->processState == ProcessState::Terminated) return false;
    return messageQueue_.receive(owner, outMessage);
}

std::vector<MailboxView> Kernel::getMailboxSnapshot() const {
    return messageQueue_.snapshot();
}

void Kernel::advanceTick() {
    ++currentTick_;
    completePendingPageFaults();   // [L6] 缺页 I/O 到点后先唤醒

    // ① 本 tick 开始先确定 CPU 上是谁
    if (runningProcessId_ == -1) {
        dispatchNextProcess();
    }
    ProcessId executedProcessId = runningProcessId_;

    // ② 推进当前进程 1 个 tick
    if (executedProcessId != -1) {
        ProcessControlBlock* process = processManager_.findProcess(executedProcessId);
        ++process->cpuTimeUsed;
        ++currentQuantumUsed_;   // [L3]

        // [L8] 只要进程执行了 1 tick，线程就消耗 1 tick；
        // 必须在进程被抢占之前调用，否则进程 RR 的抢占 tick 会漏算线程时间片
        threadManager_.tickProcess(executedProcessId, 2);

        if (--process->remainingCpuTime <= 0) {
            finishProcess(executedProcessId);
        } else if (scheduler_->getKind() == SchedulerKind::RoundRobin &&
                   currentQuantumUsed_ >= scheduler_->getTimeQuantum() &&
                   !processManager_.isReadyQueueEmpty()) {
            // [L3] 时间片用完：Running -> Ready，放回队尾，下一 tick 重新调度
            const ProcessState previousState = ProcessState::Running;
            if (processManager_.moveToReady(executedProcessId)) {
                runningProcessId_ = -1;
                currentQuantumUsed_ = 0;
                threadManager_.pauseProcess(executedProcessId);   // [L8]
                traceRecorder_.recordEvent(
                    currentTick_, executedProcessId, "preempt", previousState,
                    ProcessState::Ready,
                    "[L3] 时间片用完 q=" +
                        std::to_string(scheduler_->getTimeQuantum()));
            }
        }
    }

    // ③ 记录本 tick 的实际运行者
    runningTimeline_.push_back({currentTick_, executedProcessId});
}

void Kernel::advanceTicks(int tickCount) {
    for (int index = 0; index < tickCount; ++index) {
        if (!hasActiveProcess()) break;
        advanceTick();
    }
}

void Kernel::dispatchNextProcess() {
    if (processManager_.isReadyQueueEmpty()) {
        runningProcessId_ = -1;
        currentQuantumUsed_ = 0;   // [L3]
        return;
    }

    ProcessId nextProcessId =
        scheduler_->selectNextProcess(processManager_.readyQueue(), processManager_);
    if (nextProcessId < 0) {
        runningProcessId_ = -1;
        currentQuantumUsed_ = 0;   // [L3]
        return;
    }

    ProcessControlBlock* process = processManager_.findProcess(nextProcessId);
    ProcessState previousState = process->processState;

    if (!processManager_.moveToRunning(nextProcessId)) {
        runningProcessId_ = -1;
        currentQuantumUsed_ = 0;   // [L3]
        return;
    }

    ++process->dispatchCount;
    if (process->firstDispatchTime < 0) {
        process->firstDispatchTime = currentTick_;
    }
    runningProcessId_ = nextProcessId;
    currentQuantumUsed_ = 0;   // [L3]

    traceRecorder_.recordEvent(
        currentTick_,
        nextProcessId,
        "dispatch",
        previousState,
        ProcessState::Running,
        getSchedulerName());
}

void Kernel::finishProcess(ProcessId processId) {
    ProcessControlBlock* process = processManager_.findProcess(processId);
    if (!process) return;

    process->finishTime = currentTick_;

    ProcessStatistics statistic;
    statistic.processId = process->processId;
    statistic.processName = process->processName;
    statistic.arrivalTime = process->arrivalTime;
    statistic.finishTime = process->finishTime;
    statistic.totalCpuTime = process->totalCpuTime;
    statistic.turnaroundTime =
        static_cast<double>(statistic.finishTime - statistic.arrivalTime);
    statistic.weightedTurnaroundTime =
        statistic.turnaroundTime / static_cast<double>(statistic.totalCpuTime);
    statistic.waitTime =
        statistic.turnaroundTime - static_cast<double>(statistic.totalCpuTime);

    completedStatistics_.push_back(statistic);

    traceRecorder_.recordEvent(
        currentTick_,
        processId,
        "finish",
        ProcessState::Running,
        ProcessState::Terminated,
        "正常结束");

    processManager_.markAsTerminated(processId);
    resourceManager_.removeProcess(processId);   // [L5] 正常结束释放资源
    memoryManager_.removeProcess(processId);     // [L6] 正常结束释放物理帧
    pendingPageFaults_.erase(processId);         // [L6]
    threadManager_.removeProcess(processId);     // [L8] 正常结束终止线程
    messageQueue_.clearProcess(processId);       // [L4] 清空信箱
    runningProcessId_ = -1;
    currentQuantumUsed_ = 0;   // [L3]
}

bool Kernel::hasActiveProcess() const {
    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);
        if (process->processState != ProcessState::Terminated) return true;
    }
    return false;
}

std::string Kernel::getProcessName(ProcessId processId) const {
    const ProcessControlBlock* process = processManager_.findProcess(processId);
    return process ? process->processName : "?";
}

std::vector<ProcessView> Kernel::getProcessView() const {
    std::vector<ProcessView> view;
    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);

        ProcessView item;
        item.processId = process->processId;
        item.processName = process->processName;
        item.processState = process->processState;
        item.priority = process->priority;
        item.totalCpuTime = process->totalCpuTime;
        item.remainingCpuTime = process->remainingCpuTime;
        item.arrivalTime = process->arrivalTime;
        item.finishTime = process->finishTime;
        item.isRunning = (processId == runningProcessId_);
        item.blockReason = process->blockReason;   // [L2]
        view.push_back(item);
    }
    return view;
}

double Kernel::getCpuUtilization() const {
    if (runningTimeline_.empty()) return 0.0;

    std::size_t busyTicks = 0;
    for (const auto& entry : runningTimeline_) {
        if (entry.second != -1) ++busyTicks;
    }
    return 100.0 * static_cast<double>(busyTicks) /
           static_cast<double>(runningTimeline_.size());
}

// [L2] 队列查询
std::vector<ProcessId> Kernel::getReadyProcessIds() const {
    const auto& queue = processManager_.readyQueue();
    return std::vector<ProcessId>(queue.begin(), queue.end());
}

std::vector<ProcessId> Kernel::getBlockedProcessIds() const {
    return processManager_.getBlockedProcessIds();
}

std::vector<ProcessId> Kernel::getSuspendedProcessIds() const {
    return processManager_.getSuspendedProcessIds();
}

void Kernel::printProcessTable() const {
    if (processManager_.getProcessCount() == 0) {
        std::cout << "（进程表为空，先 create 一个进程）\n";
        return;
    }

    std::cout << padToDisplayWidth("PID", 6)
              << padToDisplayWidth("名称", 12)
              << padToDisplayWidth("状态", 12)
              << padToDisplayWidth("优先级", 8)
              << padToDisplayWidth("总需", 6)
              << padToDisplayWidth("剩余", 6)
              << padToDisplayWidth("到达", 6)
              << padToDisplayWidth("完成", 6)//该部分保留,为后续算法统计使用
              << "备注\n";
    std::cout << std::string(80, '-') << "\n";

    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);

        std::string note;
        if (runningProcessId_ == processId) {
            note = "<- CPU";
        } else if (process->processState == ProcessState::Blocked) {
            note = std::string("阻塞:") + getBlockReasonName(process->blockReason);
        } else if (process->processState == ProcessState::BlockedSuspend) {
            note = "阻塞(挂起)";
        } else if (process->processState == ProcessState::ReadySuspend) {
            note = "已挂起";
        } else if (process->processState == ProcessState::Terminated) {
            note = "已结束";
        }

        std::cout << padToDisplayWidth(std::to_string(process->processId), 6)
                  << padToDisplayWidth(process->processName, 12)
                  << padToDisplayWidth(getStateName(process->processState), 12)
                  << padToDisplayWidth(std::to_string(process->priority), 8)
                  << padToDisplayWidth(std::to_string(process->totalCpuTime), 6)
                  << padToDisplayWidth(std::to_string(process->remainingCpuTime), 6)
                  << padToDisplayWidth(std::to_string(process->arrivalTime), 6)
                  << padToDisplayWidth(
                         process->finishTime < 0 ? "-" : std::to_string(process->finishTime), 6)
                  << note << "\n";
    }
}

// [L2] 打印就绪 / 阻塞 / 挂起三个队列
void Kernel::printQueues() const {
    std::cout << "[就绪] ";
    const std::vector<ProcessId> ready = getReadyProcessIds();
    if (ready.empty()) {
        std::cout << "（空）";
    } else {
        for (ProcessId processId : ready) {
            std::cout << "P" << processId << " ";
        }
    }

    std::cout << "\n[阻塞] ";
    const std::vector<ProcessId> blocked = getBlockedProcessIds();
    if (blocked.empty()) {
        std::cout << "（空）";
    } else {
        for (ProcessId processId : blocked) {
            const ProcessControlBlock* process = processManager_.findProcess(processId);
            std::cout << "P" << processId << "("
                      << getBlockReasonName(process->blockReason) << ") ";
        }
    }

    std::cout << "\n[挂起] ";
    const std::vector<ProcessId> suspended = getSuspendedProcessIds();
    if (suspended.empty()) {
        std::cout << "（空）";
    } else {
        for (ProcessId processId : suspended) {
            const ProcessControlBlock* process = processManager_.findProcess(processId);
            std::cout << "P" << processId << "("
                      << getStateName(process->processState) << ") ";
        }
    }
    std::cout << "\n";
}

void Kernel::printTraceRecords() const {
    traceRecorder_.printAllRecords();
}

void Kernel::printGanttChart() const {
    if (currentTick_ <= 0) {
        std::cout << "还没有推进时间，先 run 几个 tick。\n";
        return;
    }

    int ticksPerColumn = 1;
    if (currentTick_ > 100) {
        ticksPerColumn = static_cast<int>((currentTick_ + 99) / 100);
    }
    int columnCount =
        static_cast<int>((currentTick_ + ticksPerColumn - 1) / ticksPerColumn);

    std::cout << "甘特图（# = 运行，每格 " << ticksPerColumn
              << " tick，共 " << currentTick_ << " tick）\n";

    for (ProcessId processId : processManager_.getAllProcessIds()) {
        const ProcessControlBlock* process = processManager_.findProcess(processId);
        std::cout << padToDisplayWidth(process->processName, 10) << "|";

        for (int column = 0; column < columnCount; ++column) {
            int bucketStartTick = column * ticksPerColumn + 1;
            int bucketEndTick = std::min<int>(
                static_cast<int>(currentTick_), bucketStartTick + ticksPerColumn - 1);

            bool processRanInBucket = false;
            for (int tick = bucketStartTick; tick <= bucketEndTick; ++tick) {
                if (runningTimeline_[static_cast<std::size_t>(tick - 1)].second == processId) {
                    processRanInBucket = true;
                    break;
                }
            }
            std::cout << (processRanInBucket ? '#' : ' ');
        }

        std::cout << "|\n";
    }

    std::cout << padToDisplayWidth("", 10) << "+"
              << std::string(static_cast<std::size_t>(columnCount), '-') << "+\n";
    std::cout << "t = 1 .. " << currentTick_ << "\n";
}

void Kernel::printStatistics() const {
    if (completedStatistics_.empty()) {
        std::cout << "（还没有进程完成，先 run 到它结束）\n";
        return;
    }

    std::cout << padToDisplayWidth("名称", 12)
              << padToDisplayWidth("到达", 6)
              << padToDisplayWidth("服务", 6)
              << padToDisplayWidth("完成", 6)
              << padToDisplayWidth("周转", 8)
              << padToDisplayWidth("带权", 8)
              << "等待\n";
    std::cout << std::string(60, '-') << "\n";

    double sumTurnaround = 0.0;
    double sumWeighted = 0.0;

    std::cout << std::fixed << std::setprecision(2);
    for (const ProcessStatistics& statistic : completedStatistics_) {
        std::cout << padToDisplayWidth(statistic.processName, 12)
                  << padToDisplayWidth(std::to_string(statistic.arrivalTime), 6)
                  << padToDisplayWidth(std::to_string(statistic.totalCpuTime), 6)
                  << padToDisplayWidth(std::to_string(statistic.finishTime), 6)
                  << padToDisplayWidth(
                         std::to_string(static_cast<int>(statistic.turnaroundTime)), 8)
                  << padToDisplayWidth(formatTwoDecimals(statistic.weightedTurnaroundTime), 8)
                  << std::to_string(static_cast<int>(statistic.waitTime)) << "\n";

        sumTurnaround += statistic.turnaroundTime;
        sumWeighted += statistic.weightedTurnaroundTime;
    }

    double processCount = static_cast<double>(completedStatistics_.size());
    std::cout << "平均周转=" << (sumTurnaround / processCount) << "  "
              << "平均带权=" << (sumWeighted / processCount) << "\n";
    std::cout << std::defaultfloat;
}

} // namespace osim
