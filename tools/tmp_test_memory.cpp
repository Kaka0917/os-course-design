#include "Memory.h"

#include <iostream>

using namespace osim;

int main() {
    MemoryManager memory;
    memory.initialize(2, 4, PageReplacementPolicy::Lru);
    memory.registerProcess(1, 2);
    memory.registerProcess(2, 2);

    auto access = [&](int pid, int page, bool write) {
        const MemoryAccessResult result = memory.accessPage(pid, page, write, 1);
        std::cout << "access P" << pid << " page" << page << " = "
                  << static_cast<int>(result) << "\n";
    };

    access(1, 0, true);
    access(1, 1, false);
    access(2, 0, true);
    access(2, 1, false);

    const MemorySnapshot loaded = memory.snapshot();
    std::cout << "faults=" << loaded.pageFaults << " replacements="
              << loaded.replacements << " free=" << loaded.freeFrames
              << " swap=" << loaded.swapSlots.size() << "\n";

    const bool swapped = memory.swapOutProcess(1);
    const MemorySnapshot afterSwap = memory.snapshot();
    std::cout << "swapOut=" << swapped << " frames=" << afterSwap.frames.size()
              << " swapSlots=" << afterSwap.swapSlots.size() << "\n";

    access(1, 0, false);
    const MemorySnapshot afterIn = memory.snapshot();
    std::cout << "frames=" << afterIn.frames.size() << " swapSlots="
              << afterIn.swapSlots.size() << "\n";
    return 0;
}
