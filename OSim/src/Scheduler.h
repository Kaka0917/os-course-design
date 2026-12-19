#pragma once

#include "Types.h"

#include <deque>
#include <memory>
#include <string>

namespace osim {

// ============================================================
// [L1] 第 1 层：Scheduler 接口 + FCFS
// [L3] 第 3 层：RR / SJF / 优先级 + 算法类型 + 时间片
// ============================================================

enum class SchedulerKind {
    Fcfs,
    RoundRobin,
    Sjf,
    Priority
};

class ProcessManager;

// 调度策略接口：只负责“从就绪队列挑一个”，不改状态、不摘队列。
class Scheduler {
public:
    virtual ~Scheduler() = default;
    virtual ProcessId selectNextProcess(std::deque<ProcessId>& readyQueue,
                                        ProcessManager& processManager) = 0;
    virtual const char* getAlgorithmName() const = 0;
    virtual SchedulerKind getKind() const = 0;
    virtual int getTimeQuantum() const { return 0; }
};

// [L1] 先来先服务：取队首
class FcfsScheduler : public Scheduler {
public:
    ProcessId selectNextProcess(std::deque<ProcessId>& readyQueue,
                                ProcessManager& processManager) override;
    const char* getAlgorithmName() const override { return "FCFS"; }
    SchedulerKind getKind() const override { return SchedulerKind::Fcfs; }
};

// [L3] 时间片轮转：仍然取队首，由 Kernel 在时间片用完时把进程放回队尾
class RrScheduler : public Scheduler {
public:
    explicit RrScheduler(int quantum);
    ProcessId selectNextProcess(std::deque<ProcessId>& readyQueue,
                                ProcessManager& processManager) override;
    const char* getAlgorithmName() const override { return "RR"; }
    SchedulerKind getKind() const override { return SchedulerKind::RoundRobin; }
    int getTimeQuantum() const override { return quantum_; }

private:
    int quantum_ = 2;//可否由用户直接设定时间片??
};

// [L3] 短作业优先：选剩余 CPU 时间最短的，非抢占
class SjfScheduler : public Scheduler {
public:
    ProcessId selectNextProcess(std::deque<ProcessId>& readyQueue,
                                ProcessManager& processManager) override;
    const char* getAlgorithmName() const override { return "SJF"; }
    SchedulerKind getKind() const override { return SchedulerKind::Sjf; }
};

// [L3] 优先级：数字越小优先级越高，非抢占
class PriorityScheduler : public Scheduler {
public:
    ProcessId selectNextProcess(std::deque<ProcessId>& readyQueue,
                                ProcessManager& processManager) override;
    const char* getAlgorithmName() const override { return "PRIO"; }
    SchedulerKind getKind() const override { return SchedulerKind::Priority; }
};

std::unique_ptr<Scheduler> makeScheduler(const std::string& algorithmName,
                                         int quantum = 2);

} // namespace osim
