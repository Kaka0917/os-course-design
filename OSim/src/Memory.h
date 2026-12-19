#pragma once

#include "Types.h"

#include <deque>
#include <unordered_map>
#include <vector>

namespace osim {

// ============================================================
// [L6] 第 6 层：分页内存管理 / 页面置换 / 交换区
// ============================================================

enum class PageReplacementPolicy {
    Fifo,
    Lru,
    Clock
};

enum class MemoryAccessResult {
    Hit,
    Fault,
    Invalid,
    SwapFull
};

struct AddressTranslationResult {
    bool valid = false;
    bool swapped = false;
    int pageNumber = -1;
    int offset = -1;
    int frame = -1;
    int physicalAddress = -1;
};

struct PageTableEntryView {
    int frame = -1;
    bool valid = false;
    bool dirty = false;
    int swapSlot = -1;
};

struct ProcessMemoryView {
    ProcessId processId = 0;
    std::vector<PageTableEntryView> pages;
};

struct FrameView {
    int frame = -1;
    ProcessId processId = -1;
    int page = -1;
    bool dirty = false;
    bool referenced = false;   // Clock 访问位
    TickCount loadedAt = 0;    // FIFO 装入时刻
    TickCount lastUsed = 0;    // LRU 最近访问时刻
};

struct SwapSlotView {
    int slot = -1;
    ProcessId processId = -1;
    int page = -1;
};

// [L6] 一次页面访问的详细过程，供 GUI 高亮/日志使用
struct MemoryAccessEvent {
    ProcessId processId = -1;
    int pageNumber = -1;
    bool write = false;
    MemoryAccessResult result = MemoryAccessResult::Invalid;
    int targetFrame = -1;
    int victimFrame = -1;
    ProcessId victimProcessId = -1;
    int victimPage = -1;
    int swapSlot = -1;
    bool wroteBack = false;
};

struct MemorySnapshot {
    bool initialized = false;
    int totalFrames = 0;
    int frameSizeKb = 0;
    int freeFrames = 0;
    int swapCapacity = 0;
    PageReplacementPolicy policy = PageReplacementPolicy::Lru;
    int clockHand = 0;                  // Clock 指针
    std::vector<FrameView> frames;
    std::vector<ProcessMemoryView> processes;
    std::vector<SwapSlotView> swapSlots;
    MemoryAccessEvent lastAccess;
    int pageFaults = 0;
    int hits = 0;
    int replacements = 0;
    int swapOuts = 0;
};

class MemoryManager {
public:
    static constexpr int kSwapCapacity = 32;

    bool initialize(int totalFrames, int frameSizeKb, PageReplacementPolicy policy);
    void clear();

    bool isInitialized() const { return initialized_; }
    int getTotalFrames() const { return totalFrames_; }
    int getFrameSizeKb() const { return frameSizeKb_; }
    int getFreeFrameCount() const {
        int freeCount = 0;
        for (const Frame& frame : frames_) {
            if (!frame.used) ++freeCount;
        }
        return freeCount;
    }
    PageReplacementPolicy getPolicy() const { return policy_; }
    bool setPolicy(PageReplacementPolicy policy);

    bool registerProcess(ProcessId processId, int pageCount);
    bool removeProcess(ProcessId processId);
    bool containsProcess(ProcessId processId) const;
    int getPageCount(ProcessId processId) const;

    // 逻辑地址 -> 页号/偏移/帧号/物理地址
    AddressTranslationResult translate(ProcessId processId, int logicalAddress) const;

    // 访问一页：命中 / 缺页换入 / 非法 / 交换区满
    MemoryAccessResult accessPage(ProcessId processId, int pageNumber,
                                  bool write, TickCount tick);
    // 挂起/换出：把所有有效页写到交换区，释放物理帧
    bool swapOutProcess(ProcessId processId);
    // 换入指定页（缺页时内部也会调用）
    bool swapInPage(ProcessId processId, int pageNumber, TickCount tick);

    MemorySnapshot snapshot() const;

private:
    struct PageTableEntry {
        int frame = -1;
        bool valid = false;
        bool dirty = false;
        int swapSlot = -1;
    };

    struct ProcessMemory {
        std::vector<PageTableEntry> pages;
    };

    struct Frame {
        ProcessId processId = -1;
        int page = -1;
        bool dirty = false;
        bool referenced = false;   // Clock 算法的访问位
        TickCount lastUsed = 0;
        TickCount loadedAt = 0;    // FIFO 装入时刻
        bool used = false;
    };

    struct SwapSlot {
        ProcessId processId = -1;
        int page = -1;
        bool used = false;
    };

    int acquireFrame();
    int findVictimFrame();
    int allocateSwapSlot(ProcessId processId, int pageNumber);
    void releaseFrame(int frame);
    bool evictPageFromFrame(int frame);
    bool loadPage(ProcessId processId, int pageNumber, bool write, TickCount tick);

    bool initialized_ = false;
    int totalFrames_ = 0;
    int frameSizeKb_ = 0;
    PageReplacementPolicy policy_ = PageReplacementPolicy::Lru;

    std::vector<Frame> frames_;
    std::deque<int> freeFrames_;
    std::deque<int> fifoOrder_;
    int clockHand_ = 0;   // Clock 扫描指针
    std::unordered_map<ProcessId, ProcessMemory> processes_;
    std::vector<SwapSlot> swapSlots_;
    MemoryAccessEvent lastEvent_;

    int pageFaults_ = 0;
    int hits_ = 0;
    int replacements_ = 0;
    int swapOuts_ = 0;
};

} // namespace osim
