#include "Memory.h"

#include <algorithm>
#include <utility>

namespace osim {

bool MemoryManager::initialize(int totalFrames, int frameSizeKb,
                               PageReplacementPolicy policy) {
    if (totalFrames <= 0 || frameSizeKb <= 0) return false;

    initialized_ = true;
    totalFrames_ = totalFrames;
    frameSizeKb_ = frameSizeKb;
    policy_ = policy;

    frames_.assign(static_cast<std::size_t>(totalFrames), Frame{});
    freeFrames_.clear();
    for (int frame = 0; frame < totalFrames; ++frame) {
        freeFrames_.push_back(frame);
    }
    fifoOrder_.clear();
    clockHand_ = 0;
    processes_.clear();
    swapSlots_.assign(static_cast<std::size_t>(kSwapCapacity), SwapSlot{});
    lastEvent_ = MemoryAccessEvent{};
    pageFaults_ = 0;
    hits_ = 0;
    replacements_ = 0;
    swapOuts_ = 0;
    return true;
}

void MemoryManager::clear() {
    initialized_ = false;
    totalFrames_ = 0;
    frameSizeKb_ = 0;
    frames_.clear();
    freeFrames_.clear();
    fifoOrder_.clear();
    clockHand_ = 0;
    processes_.clear();
    swapSlots_.clear();
    lastEvent_ = MemoryAccessEvent{};
    pageFaults_ = 0;
    hits_ = 0;
    replacements_ = 0;
    swapOuts_ = 0;
}

bool MemoryManager::setPolicy(PageReplacementPolicy policy) {
    if (!initialized_) return false;
    policy_ = policy;
    clockHand_ = 0;
    return true;
}

AddressTranslationResult MemoryManager::translate(ProcessId processId,
                                                  int logicalAddress) const {
    AddressTranslationResult result;
    if (!initialized_ || !containsProcess(processId) || logicalAddress < 0) {
        return result;
    }

    const ProcessMemory& memory = processes_.at(processId);
    const int pageSize = frameSizeKb_ * 1024;
    if (pageSize <= 0) return result;

    result.pageNumber = logicalAddress / pageSize;
    result.offset = logicalAddress % pageSize;
    if (result.pageNumber < 0 ||
        result.pageNumber >= static_cast<int>(memory.pages.size())) {
        return result;
    }

    const PageTableEntry& page = memory.pages[result.pageNumber];
    result.swapped = !page.valid && page.swapSlot >= 0;
    if (page.valid && page.frame >= 0) {
        result.valid = true;
        result.frame = page.frame;
        result.physicalAddress = page.frame * pageSize + result.offset;
    }
    return result;
}

bool MemoryManager::registerProcess(ProcessId processId, int pageCount) {
    if (!initialized_ || pageCount <= 0 || containsProcess(processId)) return false;

    ProcessMemory memory;
    memory.pages.assign(static_cast<std::size_t>(pageCount), PageTableEntry{});
    processes_[processId] = std::move(memory);
    return true;
}

bool MemoryManager::removeProcess(ProcessId processId) {
    auto position = processes_.find(processId);
    if (position == processes_.end()) return false;

    for (PageTableEntry& page : position->second.pages) {
        if (page.valid && page.frame >= 0) {
            releaseFrame(page.frame);
            page.valid = false;
            page.frame = -1;
        }
    }

    for (SwapSlot& slot : swapSlots_) {
        if (slot.used && slot.processId == processId) {
            slot = SwapSlot{};
        }
    }

    processes_.erase(position);
    return true;
}

bool MemoryManager::containsProcess(ProcessId processId) const {
    return processes_.find(processId) != processes_.end();
}

int MemoryManager::getPageCount(ProcessId processId) const {
    auto position = processes_.find(processId);
    if (position == processes_.end()) return 0;
    return static_cast<int>(position->second.pages.size());
}

MemoryAccessResult MemoryManager::accessPage(ProcessId processId, int pageNumber,
                                             bool write, TickCount tick) {
    lastEvent_ = MemoryAccessEvent{};
    lastEvent_.processId = processId;
    lastEvent_.pageNumber = pageNumber;
    lastEvent_.write = write;

    if (!initialized_ || !containsProcess(processId)) {
        lastEvent_.result = MemoryAccessResult::Invalid;
        return MemoryAccessResult::Invalid;
    }

    ProcessMemory& memory = processes_[processId];
    if (pageNumber < 0 || pageNumber >= static_cast<int>(memory.pages.size())) {
        lastEvent_.result = MemoryAccessResult::Invalid;
        return MemoryAccessResult::Invalid;
    }

    PageTableEntry& page = memory.pages[pageNumber];
    if (page.valid && page.frame >= 0) {
        ++hits_;
        Frame& frame = frames_[page.frame];
        frame.lastUsed = tick;
        frame.referenced = true;
        frame.dirty = frame.dirty || write;
        page.dirty = page.dirty || write;

        lastEvent_.result = MemoryAccessResult::Hit;
        lastEvent_.targetFrame = page.frame;
        return MemoryAccessResult::Hit;
    }

    ++pageFaults_;
    lastEvent_.result = MemoryAccessResult::Fault;
    if (loadPage(processId, pageNumber, write, tick)) {
        return MemoryAccessResult::Fault;
    }

    lastEvent_.result = MemoryAccessResult::SwapFull;
    return MemoryAccessResult::SwapFull;
}

bool MemoryManager::swapInPage(ProcessId processId, int pageNumber, TickCount tick) {
    if (!initialized_ || !containsProcess(processId)) return false;

    ProcessMemory& memory = processes_[processId];
    if (pageNumber < 0 || pageNumber >= static_cast<int>(memory.pages.size())) {
        return false;
    }
    if (memory.pages[pageNumber].valid) return true;

    return loadPage(processId, pageNumber, false, tick);
}

bool MemoryManager::swapOutProcess(ProcessId processId) {
    auto position = processes_.find(processId);
    if (position == processes_.end()) return false;

    ProcessMemory& memory = position->second;
    int validPages = 0;
    for (const PageTableEntry& page : memory.pages) {
        if (page.valid) ++validPages;
    }

    int freeSlots = 0;
    for (const SwapSlot& slot : swapSlots_) {
        if (!slot.used) ++freeSlots;
    }
    if (freeSlots < validPages) return false;

    for (PageTableEntry& page : memory.pages) {
        if (!page.valid || page.frame < 0) continue;

        const int slot = allocateSwapSlot(processId,
                                          static_cast<int>(&page - memory.pages.data()));
        if (slot < 0) return false;

        page.swapSlot = slot;
        page.valid = false;
        page.dirty = false;
        releaseFrame(page.frame);
        page.frame = -1;
        ++swapOuts_;
    }
    return true;
}

bool MemoryManager::loadPage(ProcessId processId, int pageNumber, bool write,
                             TickCount tick) {
    ProcessMemory& memory = processes_[processId];
    PageTableEntry& page = memory.pages[pageNumber];

    int frame = acquireFrame();
    if (frame < 0) {
        frame = findVictimFrame();
        if (frame < 0) return false;

        const Frame& victim = frames_[frame];
        lastEvent_.victimFrame = frame;
        lastEvent_.victimProcessId = victim.processId;
        lastEvent_.victimPage = victim.page;

        if (!evictPageFromFrame(frame)) return false;
        ++replacements_;
    }

    // 从交换区换入：清掉旧 swap slot
    if (page.swapSlot >= 0 && page.swapSlot < static_cast<int>(swapSlots_.size())) {
        swapSlots_[page.swapSlot] = SwapSlot{};
    }

    Frame& target = frames_[frame];
    target.processId = processId;
    target.page = pageNumber;
    target.dirty = write;
    target.referenced = true;
    target.lastUsed = tick;
    target.loadedAt = tick;
    target.used = true;
    fifoOrder_.push_back(frame);

    page.frame = frame;
    page.valid = true;
    page.dirty = write;
    page.swapSlot = -1;
    lastEvent_.targetFrame = frame;
    return true;
}

int MemoryManager::acquireFrame() {
    while (!freeFrames_.empty()) {
        const int frame = freeFrames_.front();
        freeFrames_.pop_front();
        if (!frames_[frame].used) return frame;
    }
    return -1;
}

int MemoryManager::findVictimFrame() {
    if (policy_ == PageReplacementPolicy::Fifo) {
        while (!fifoOrder_.empty()) {
            const int frame = fifoOrder_.front();
            fifoOrder_.pop_front();
            if (frames_[frame].used) return frame;
        }
        return -1;
    }

    if (policy_ == PageReplacementPolicy::Clock) {
        for (int scanned = 0; scanned < totalFrames_ * 2; ++scanned) {
            const int frame = clockHand_;
            clockHand_ = (clockHand_ + 1) % totalFrames_;
            if (!frames_[frame].used) continue;
            if (frames_[frame].referenced) {
                frames_[frame].referenced = false;   // 给第二次机会
                continue;
            }
            return frame;
        }
        return -1;
    }

    int victim = -1;
    TickCount oldest = 0;
    for (int frame = 0; frame < totalFrames_; ++frame) {
        if (!frames_[frame].used) continue;
        if (victim < 0 || frames_[frame].lastUsed < oldest) {
            victim = frame;
            oldest = frames_[frame].lastUsed;
        }
    }
    return victim;
}

bool MemoryManager::evictPageFromFrame(int frame) {
    Frame& victim = frames_[frame];
    if (!victim.used || victim.processId < 0) return true;

    auto position = processes_.find(victim.processId);
    if (position != processes_.end()) {
        ProcessMemory& memory = position->second;
        if (victim.page >= 0 && victim.page < static_cast<int>(memory.pages.size())) {
            PageTableEntry& page = memory.pages[victim.page];
            if (victim.dirty) {
                const int slot = allocateSwapSlot(victim.processId, victim.page);
                if (slot < 0) return false;
                page.swapSlot = slot;
                lastEvent_.swapSlot = slot;
                lastEvent_.wroteBack = true;
                ++swapOuts_;
            }
            page.valid = false;
            page.frame = -1;
        }
    }

    victim.used = false;
    return true;
}

int MemoryManager::allocateSwapSlot(ProcessId processId, int pageNumber) {
    for (int slot = 0; slot < static_cast<int>(swapSlots_.size()); ++slot) {
        if (!swapSlots_[slot].used) {
            swapSlots_[slot].used = true;
            swapSlots_[slot].processId = processId;
            swapSlots_[slot].page = pageNumber;
            return slot;
        }
    }
    return -1;
}

void MemoryManager::releaseFrame(int frame) {
    if (frame < 0 || frame >= totalFrames_) return;
    Frame& target = frames_[frame];
    if (!target.used) return;

    target = Frame{};
    freeFrames_.push_back(frame);
}

MemorySnapshot MemoryManager::snapshot() const {
    MemorySnapshot view;
    view.initialized = initialized_;
    view.totalFrames = totalFrames_;
    view.frameSizeKb = frameSizeKb_;
    view.freeFrames = getFreeFrameCount();
    view.swapCapacity = kSwapCapacity;
    view.policy = policy_;
    view.clockHand = clockHand_;
    view.lastAccess = lastEvent_;
    view.pageFaults = pageFaults_;
    view.hits = hits_;
    view.replacements = replacements_;
    view.swapOuts = swapOuts_;

    for (int frame = 0; frame < totalFrames_; ++frame) {
        const Frame& current = frames_[frame];
        if (!current.used) continue;
        FrameView item;
        item.frame = frame;
        item.processId = current.processId;
        item.page = current.page;
        item.dirty = current.dirty;
        item.referenced = current.referenced;
        item.loadedAt = current.loadedAt;
        item.lastUsed = current.lastUsed;
        view.frames.push_back(item);
    }

    std::vector<ProcessId> processIds;
    processIds.reserve(processes_.size());
    for (const auto& entry : processes_) {
        processIds.push_back(entry.first);
    }
    std::sort(processIds.begin(), processIds.end());

    for (ProcessId processId : processIds) {
        ProcessMemoryView process;
        process.processId = processId;
        for (const PageTableEntry& page : processes_.at(processId).pages) {
            PageTableEntryView item;
            item.frame = page.frame;
            item.valid = page.valid;
            item.dirty = page.dirty;
            item.swapSlot = page.swapSlot;
            process.pages.push_back(item);
        }
        view.processes.push_back(std::move(process));
    }

    for (int slot = 0; slot < static_cast<int>(swapSlots_.size()); ++slot) {
        if (!swapSlots_[slot].used) continue;
        SwapSlotView item;
        item.slot = slot;
        item.processId = swapSlots_[slot].processId;
        item.page = swapSlots_[slot].page;
        view.swapSlots.push_back(item);
    }
    return view;
}

} // namespace osim
