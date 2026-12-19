#include "Thread.h"

#include <algorithm>
#include <utility>

namespace osim {

void ThreadManager::registerProcess(ProcessId processId) {
    if (getThreadCount(processId) > 0) return;

    ThreadControlBlock thread;
    thread.threadId = nextThreadId_++;
    thread.processId = processId;
    thread.name = "T1";
    thread.state = ThreadState::Ready;
    threads_.push_back(std::move(thread));
}

void ThreadManager::removeProcess(ProcessId processId) {
    currentThread_.erase(processId);
    threads_.erase(
        std::remove_if(threads_.begin(), threads_.end(),
                       [processId](const ThreadControlBlock& thread) {
                           return thread.processId == processId;
                       }),
        threads_.end());
}

bool ThreadManager::createThread(ProcessId processId, const std::string& name) {
    int count = 0;
    for (const ThreadControlBlock& thread : threads_) {
        if (thread.processId == processId) ++count;
    }
    if (count == 0) return false;

    ThreadControlBlock thread;
    thread.threadId = nextThreadId_++;
    thread.processId = processId;
    thread.name = name.empty() ? "T" + std::to_string(count + 1) : name;
    thread.state = ThreadState::Ready;
    threads_.push_back(std::move(thread));
    return true;
}

bool ThreadManager::terminateThread(int threadId) {
    const int index = findThread(threadId);
    if (index < 0) return false;

    const ProcessId processId = threads_[index].processId;
    const bool wasCurrent =
        currentThread_.find(processId) != currentThread_.end() &&
        currentThread_[processId] == threadId;

    threads_.erase(threads_.begin() + index);
    if (wasCurrent) {
        currentThread_.erase(processId);
        scheduleNext(processId);
    }
    return true;
}

bool ThreadManager::blockThread(int threadId) {
    const int index = findThread(threadId);
    if (index < 0) return false;
    // [L8] 严格按“线程自身阻塞”语义：只有正在运行的线程才能进入阻塞态
    if (threads_[index].state != ThreadState::Running) {
        return false;
    }

    const ProcessId processId = threads_[index].processId;
    threads_[index].state = ThreadState::Blocked;
    threads_[index].quantumUsed = 0;

    if (currentThread_.find(processId) != currentThread_.end() &&
        currentThread_[processId] == threadId) {
        currentThread_.erase(processId);
        scheduleNext(processId);
    }
    return true;
}

bool ThreadManager::wakeupThread(int threadId) {
    const int index = findThread(threadId);
    if (index < 0 || threads_[index].state != ThreadState::Blocked) return false;
    threads_[index].state = ThreadState::Ready;
    return true;
}

void ThreadManager::tickProcess(ProcessId processId, int timeQuantum) {
    if (timeQuantum < 1) timeQuantum = 1;

    int currentId = -1;
    auto position = currentThread_.find(processId);
    if (position != currentThread_.end()) currentId = position->second;

    int currentIndex = currentId >= 0 ? findThread(currentId) : -1;
    if (currentIndex < 0 || threads_[currentIndex].state != ThreadState::Running) {
        currentThread_.erase(processId);
        scheduleNext(processId);
        position = currentThread_.find(processId);
        if (position == currentThread_.end()) return;
        currentIndex = findThread(position->second);
        if (currentIndex < 0) return;
    }

    ThreadControlBlock& current = threads_[currentIndex];
    ++current.cpuTicks;
    ++current.quantumUsed;

    if (current.quantumUsed < timeQuantum) return;

    // 时间片用完：当前线程放回 Ready，并移到队尾，下一 tick 轮到下一个线程
    current.state = ThreadState::Ready;
    current.quantumUsed = 0;
    ThreadControlBlock rotated = current;
    threads_.erase(threads_.begin() + currentIndex);
    threads_.push_back(std::move(rotated));
    currentThread_.erase(processId);
    scheduleNext(processId);
}

void ThreadManager::pauseProcess(ProcessId processId) {
    auto position = currentThread_.find(processId);
    if (position == currentThread_.end()) return;

    const int index = findThread(position->second);
    if (index >= 0) {
        threads_[index].state = ThreadState::Ready;
        // 保留 quantumUsed：进程被抢占不等于线程时间片用完，
        // 进程恢复后当前线程继续用完剩下的线程时间片。
    }
    currentThread_.erase(position);
}

bool ThreadManager::containsThread(int threadId) const {
    return findThread(threadId) >= 0;
}

bool ThreadManager::belongsToProcess(int threadId, ProcessId processId) const {
    const int index = findThread(threadId);
    return index >= 0 && threads_[index].processId == processId;
}

ProcessId ThreadManager::getOwningProcess(int threadId) const {
    const int index = findThread(threadId);
    return index < 0 ? -1 : threads_[index].processId;
}

ThreadState ThreadManager::getThreadState(int threadId) const {
    const int index = findThread(threadId);
    if (index < 0) return ThreadState::Terminated;
    return threads_[index].state;
}

int ThreadManager::getThreadCount(ProcessId processId) const {
    int count = 0;
    for (const ThreadControlBlock& thread : threads_) {
        if (thread.processId == processId) ++count;
    }
    return count;
}

ThreadSnapshot ThreadManager::snapshot() const {
    ThreadSnapshot view;

    std::vector<ProcessId> processIds;
    for (const ThreadControlBlock& thread : threads_) {
        if (std::find(processIds.begin(), processIds.end(), thread.processId) ==
            processIds.end()) {
            processIds.push_back(thread.processId);
        }
    }
    std::sort(processIds.begin(), processIds.end());

    for (ProcessId processId : processIds) {
        ProcessThreadView process;
        process.processId = processId;
        for (const ThreadControlBlock& thread : threads_) {
            if (thread.processId != processId) continue;
            ThreadView item;
            item.threadId = thread.threadId;
            item.processId = thread.processId;
            item.name = thread.name;
            item.state = thread.state;
            item.cpuTicks = thread.cpuTicks;
            process.threads.push_back(std::move(item));
            ++view.totalThreads;
            if (thread.state == ThreadState::Running) ++view.runningThreads;
        }
        view.processes.push_back(std::move(process));
    }
    return view;
}

int ThreadManager::findThread(int threadId) const {
    for (int index = 0; index < static_cast<int>(threads_.size()); ++index) {
        if (threads_[index].threadId == threadId) return index;
    }
    return -1;
}

int ThreadManager::nextThreadInProcess(ProcessId processId) const {
    for (const ThreadControlBlock& thread : threads_) {
        if (thread.processId == processId && thread.state == ThreadState::Ready) {
            return thread.threadId;
        }
    }
    return -1;
}

int ThreadManager::currentThread(ProcessId processId) const {
    auto position = currentThread_.find(processId);
    return position == currentThread_.end() ? -1 : position->second;
}

void ThreadManager::scheduleNext(ProcessId processId) {
    const int nextId = nextThreadInProcess(processId);
    if (nextId < 0) {
        currentThread_.erase(processId);
        return;
    }

    const int index = findThread(nextId);
    if (index < 0) return;
    threads_[index].state = ThreadState::Running;
    threads_[index].quantumUsed = 0;
    currentThread_[processId] = nextId;
}

} // namespace osim
