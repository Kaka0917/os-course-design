#include "Sync.h"

#include <algorithm>
#include <utility>

namespace osim {

Semaphore::Semaphore(std::string name, int initialValue)
    : name_(std::move(name)), value_(std::max(0, initialValue)) {}

bool Semaphore::wait(ProcessId processId) {
    --value_;
    if (value_ < 0) {
        waitQueue_.push_back(processId);
        return true;
    }
    return false;
}

ProcessId Semaphore::signal() {
    ProcessId wokenProcessId = -1;
    if (value_ < 0 && !waitQueue_.empty()) {
        wokenProcessId = waitQueue_.front();
        waitQueue_.pop_front();
    }
    ++value_;
    return wokenProcessId;
}

bool Semaphore::removeWaiter(ProcessId processId) {
    auto position = std::find(waitQueue_.begin(), waitQueue_.end(), processId);
    if (position == waitQueue_.end()) return false;

    waitQueue_.erase(position);
    if (value_ < 0) ++value_;
    return true;
}

bool SyncManager::createSemaphore(const std::string& name, int initialValue) {
    if (name.empty() || initialValue < 0) return false;
    if (semaphores_.find(name) != semaphores_.end()) return false;

    semaphores_[name] = std::make_unique<Semaphore>(name, initialValue);
    return true;
}

Semaphore* SyncManager::findSemaphore(const std::string& name) {
    auto position = semaphores_.find(name);
    return position == semaphores_.end() ? nullptr : position->second.get();
}

const Semaphore* SyncManager::findSemaphore(const std::string& name) const {
    auto position = semaphores_.find(name);
    return position == semaphores_.end() ? nullptr : position->second.get();
}

bool SyncManager::containsSemaphore(const std::string& name) const {
    return semaphores_.find(name) != semaphores_.end();
}

std::vector<SemaphoreView> SyncManager::getSemaphoreViews() const {
    std::vector<SemaphoreView> views;
    views.reserve(semaphores_.size());

    for (const auto& entry : semaphores_) {
        const Semaphore& semaphore = *entry.second;
        SemaphoreView view;
        view.name = semaphore.getName();
        view.value = semaphore.getValue();
        view.waitingCount = static_cast<int>(semaphore.getWaitingCount());
        view.waitingProcessIds.assign(semaphore.getWaitQueue().begin(),
                                      semaphore.getWaitQueue().end());
        views.push_back(std::move(view));
    }

    std::sort(views.begin(), views.end(),
              [](const SemaphoreView& left, const SemaphoreView& right) {
                  return left.name < right.name;
              });
    return views;
}

bool SyncManager::removeProcess(ProcessId processId) {
    bool removed = false;
    for (auto& entry : semaphores_) {
        if (entry.second->removeWaiter(processId)) {
            removed = true;
        }
    }
    return removed;
}

// [L4] 有界缓冲区
BoundedBuffer::BoundedBuffer(int capacity) {
    reset(capacity);
}

void BoundedBuffer::reset(int capacity) {
    capacity_ = std::max(1, capacity);
    items_.clear();
}

bool BoundedBuffer::produce(const std::string& item) {
    if (isFull()) return false;
    items_.push_back(item);
    return true;
}

bool BoundedBuffer::consume(std::string& item) {
    if (isEmpty()) return false;
    item = items_.front();
    items_.pop_front();
    return true;
}

} // namespace osim
