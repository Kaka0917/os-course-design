#pragma once

#include "Types.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace osim {

// ============================================================
// [L5] 第 5 层：银行家算法 / 资源分配 / 安全性检查
// ============================================================

enum class ResourceRequestResult {
    Invalid,
    Denied,
    Unsafe,
    Granted
};

struct SafetyResult {
    bool safe = false;
    std::vector<ProcessId> safeSequence;
    std::vector<ProcessId> unfinished;
};

struct ProcessResourceView {
    ProcessId processId = 0;
    std::vector<int> allocation;
    std::vector<int> maxDemand;
    std::vector<int> need;
};

struct ResourceSnapshot {
    bool initialized = false;
    std::vector<int> total;
    std::vector<int> available;
    std::vector<ProcessResourceView> processes;
};

class ResourceManager {
public:
    static constexpr int kResourceCount = 3;

    void initialize(const std::vector<int>& total);
    void clear();

    bool isInitialized() const { return initialized_; }
    const std::vector<int>& getTotal() const { return total_; }
    const std::vector<int>& getAvailable() const { return available_; }

    bool registerProcess(ProcessId processId, const std::vector<int>& maxDemand);
    bool removeProcess(ProcessId processId);
    bool containsProcess(ProcessId processId) const;
    bool setMaxDemand(ProcessId processId, const std::vector<int>& maxDemand);

    // 银行家算法：申请成功 / 拒绝（超过 need/available）/ 不安全回滚
    ResourceRequestResult request(ProcessId processId, const std::vector<int>& request);
    // 演示用：跳过安全性检查，强行分配，制造不安全状态
    ResourceRequestResult forceRequest(ProcessId processId, const std::vector<int>& request);
    bool release(ProcessId processId, const std::vector<int>& release);
    bool releaseAll(ProcessId processId);

    SafetyResult checkSafety() const;
    std::vector<ProcessId> detectDeadlockedProcesses() const;

    ResourceSnapshot snapshot() const;

private:
    bool isValidVector(const std::vector<int>& values) const;
    bool isRequestWithin(const std::vector<int>& request,
                         const std::vector<int>& limit) const;
    void applyAllocation(ProcessId processId, const std::vector<int>& request);

    bool initialized_ = false;
    std::vector<int> total_;
    std::vector<int> available_;
    std::unordered_map<ProcessId, std::vector<int>> allocation_;
    std::unordered_map<ProcessId, std::vector<int>> maxDemand_;
    std::unordered_map<ProcessId, std::vector<int>> need_;
};

} // namespace osim
