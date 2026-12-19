#include "Resource.h"

#include <algorithm>
#include <utility>

namespace osim {

void ResourceManager::initialize(const std::vector<int>& total) {
    if (!isValidVector(total)) {
        clear();
        return;
    }

    initialized_ = true;
    total_ = total;
    available_ = total;
    allocation_.clear();
    maxDemand_.clear();
    need_.clear();
}

void ResourceManager::clear() {
    initialized_ = false;
    total_.clear();
    available_.clear();
    allocation_.clear();
    maxDemand_.clear();
    need_.clear();
}

bool ResourceManager::registerProcess(ProcessId processId,
                                      const std::vector<int>& maxDemand) {
    if (!initialized_ || !isValidVector(maxDemand)) return false;
    if (containsProcess(processId)) return false;

    allocation_[processId] = std::vector<int>(kResourceCount, 0);
    maxDemand_[processId] = maxDemand;
    need_[processId] = maxDemand;
    return true;
}

bool ResourceManager::removeProcess(ProcessId processId) {
    return releaseAll(processId);
}

bool ResourceManager::containsProcess(ProcessId processId) const {
    return allocation_.find(processId) != allocation_.end();
}

bool ResourceManager::setMaxDemand(ProcessId processId,
                                   const std::vector<int>& maxDemand) {
    if (!initialized_ || !isValidVector(maxDemand) || !containsProcess(processId)) {
        return false;
    }

    const std::vector<int>& allocation = allocation_[processId];
    for (int index = 0; index < kResourceCount; ++index) {
        if (maxDemand[index] < allocation[index]) return false;
    }

    maxDemand_[processId] = maxDemand;
    for (int index = 0; index < kResourceCount; ++index) {
        need_[processId][index] = maxDemand[index] - allocation[index];
    }
    return true;
}

ResourceRequestResult ResourceManager::request(ProcessId processId,
                                               const std::vector<int>& request) {
    if (!initialized_ || !containsProcess(processId) || !isValidVector(request)) {
        return ResourceRequestResult::Invalid;
    }
    if (!isRequestWithin(request, need_[processId]) ||
        !isRequestWithin(request, available_)) {
        return ResourceRequestResult::Denied;
    }

    applyAllocation(processId, request);
    const SafetyResult safety = checkSafety();
    if (safety.safe) {
        return ResourceRequestResult::Granted;
    }

    // 回滚
    for (int index = 0; index < kResourceCount; ++index) {
        available_[index] += request[index];
        allocation_[processId][index] -= request[index];
        need_[processId][index] += request[index];
    }
    return ResourceRequestResult::Unsafe;
}

ResourceRequestResult ResourceManager::forceRequest(ProcessId processId,
                                                    const std::vector<int>& request) {
    if (!initialized_ || !containsProcess(processId) || !isValidVector(request)) {
        return ResourceRequestResult::Invalid;
    }
    if (!isRequestWithin(request, need_[processId]) ||
        !isRequestWithin(request, available_)) {
        return ResourceRequestResult::Denied;
    }

    applyAllocation(processId, request);
    return ResourceRequestResult::Granted;
}

bool ResourceManager::release(ProcessId processId,
                              const std::vector<int>& release) {
    if (!initialized_ || !containsProcess(processId) || !isValidVector(release)) {
        return false;
    }
    if (!isRequestWithin(release, allocation_[processId])) return false;

    for (int index = 0; index < kResourceCount; ++index) {
        available_[index] += release[index];
        allocation_[processId][index] -= release[index];
        need_[processId][index] += release[index];
    }
    return true;
}

bool ResourceManager::releaseAll(ProcessId processId) {
    auto position = allocation_.find(processId);
    if (position == allocation_.end()) return false;

    const std::vector<int>& allocation = position->second;
    for (int index = 0; index < kResourceCount; ++index) {
        available_[index] += allocation[index];
    }

    allocation_.erase(processId);
    maxDemand_.erase(processId);
    need_.erase(processId);
    return true;
}

SafetyResult ResourceManager::checkSafety() const {
    SafetyResult result;
    if (!initialized_) return result;

    std::vector<ProcessId> processIds;
    processIds.reserve(allocation_.size());
    for (const auto& entry : allocation_) {
        processIds.push_back(entry.first);
    }
    std::sort(processIds.begin(), processIds.end());

    std::vector<int> work = available_;
    std::unordered_map<ProcessId, bool> finished;
    for (ProcessId processId : processIds) {
        finished[processId] = false;
    }

    bool progressed = true;
    while (progressed) {
        progressed = false;

        for (ProcessId processId : processIds) {
            if (finished[processId]) continue;

            const std::vector<int>& need = need_.at(processId);
            bool canFinish = true;
            for (int index = 0; index < kResourceCount; ++index) {
                if (need[index] > work[index]) {
                    canFinish = false;
                    break;
                }
            }
            if (!canFinish) continue;

            const std::vector<int>& allocation = allocation_.at(processId);
            for (int index = 0; index < kResourceCount; ++index) {
                work[index] += allocation[index];
            }
            finished[processId] = true;
            result.safeSequence.push_back(processId);
            progressed = true;
        }
    }

    result.safe = true;
    for (ProcessId processId : processIds) {
        if (!finished[processId]) {
            result.safe = false;
            result.unfinished.push_back(processId);
        }
    }
    return result;
}

std::vector<ProcessId> ResourceManager::detectDeadlockedProcesses() const {
    const SafetyResult safety = checkSafety();
    if (safety.safe) return {};
    return safety.unfinished;
}

ResourceSnapshot ResourceManager::snapshot() const {
    ResourceSnapshot view;
    view.initialized = initialized_;
    view.total = total_;
    view.available = available_;

    std::vector<ProcessId> processIds;
    for (const auto& entry : allocation_) {
        processIds.push_back(entry.first);
    }
    std::sort(processIds.begin(), processIds.end());

    for (ProcessId processId : processIds) {
        ProcessResourceView process;
        process.processId = processId;
        process.allocation = allocation_.at(processId);
        process.maxDemand = maxDemand_.at(processId);
        process.need = need_.at(processId);
        view.processes.push_back(std::move(process));
    }
    return view;
}

bool ResourceManager::isValidVector(const std::vector<int>& values) const {
    if (static_cast<int>(values.size()) != kResourceCount) return false;
    for (int value : values) {
        if (value < 0) return false;
    }
    return true;
}

bool ResourceManager::isRequestWithin(const std::vector<int>& request,
                                      const std::vector<int>& limit) const {
    for (int index = 0; index < kResourceCount; ++index) {
        if (request[index] > limit[index]) return false;
    }
    return true;
}

void ResourceManager::applyAllocation(ProcessId processId,
                                      const std::vector<int>& request) {
    for (int index = 0; index < kResourceCount; ++index) {
        available_[index] -= request[index];
        allocation_[processId][index] += request[index];
        need_[processId][index] -= request[index];
    }
}

} // namespace osim
