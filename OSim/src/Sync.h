#pragma once

#include "Types.h"

#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace osim {

// ============================================================
// [L4] 第 4 层：信号量 / 等待队列 / 互斥
// ============================================================

struct SemaphoreView {
    std::string name;
    int value = 0;
    int waitingCount = 0;
    std::vector<ProcessId> waitingProcessIds;
};

// 计数信号量：value > 0 表示可用资源数；
// value < 0 时，|value| 等于等待队列长度。
class Semaphore {
public:
    Semaphore(std::string name, int initialValue);

    const std::string& getName() const { return name_; }
    int getValue() const { return value_; }
    std::size_t getWaitingCount() const { return waitQueue_.size(); }
    const std::deque<ProcessId>& getWaitQueue() const { return waitQueue_; }

    // P 操作：value--；如果变成负数，把进程挂到等待队列
    bool wait(ProcessId processId);

    // V 操作：value++；如果原来有等待者，唤醒队首并返回 pid，否则返回 -1
    ProcessId signal();

    // 进程终止时取消等待，避免等待队列里留下已终止的 pid
    bool removeWaiter(ProcessId processId);

private:
    std::string name_;
    int value_ = 0;
    std::deque<ProcessId> waitQueue_;
};

// 管理所有命名信号量
class SyncManager {
public:
    bool createSemaphore(const std::string& name, int initialValue);
    Semaphore* findSemaphore(const std::string& name);
    const Semaphore* findSemaphore(const std::string& name) const;
    bool containsSemaphore(const std::string& name) const;

    std::vector<SemaphoreView> getSemaphoreViews() const;
    std::size_t getSemaphoreCount() const { return semaphores_.size(); }

    bool removeProcess(ProcessId processId);
    void clear() { semaphores_.clear(); }

private:
    std::unordered_map<std::string, std::unique_ptr<Semaphore>> semaphores_;
};

// [L4] 有界缓冲区：生产者放 item，消费者取 item
class BoundedBuffer {
public:
    explicit BoundedBuffer(int capacity = 3);

    void reset(int capacity);
    bool produce(const std::string& item);
    bool consume(std::string& item);

    bool isFull() const { return static_cast<int>(items_.size()) >= capacity_; }
    bool isEmpty() const { return items_.empty(); }
    int getSize() const { return static_cast<int>(items_.size()); }
    int getCapacity() const { return capacity_; }
    const std::deque<std::string>& getItems() const { return items_; }

private:
    int capacity_ = 3;
    std::deque<std::string> items_;
};

} // namespace osim
