#pragma once

#include "Types.h"

#include <string>

namespace osim {

// ============================================================
// [L1] 第 1 层：进程标识、状态、CPU 时间、调度信息
// [L2] 第 2 层：新增 blockReason 字段
// ============================================================

// 进程控制块：第 1 层只填最必要的字段，后续再逐步加
// 内存、资源、线程、等待队列等信息。
struct ProcessControlBlock {
    ProcessId processId = 0;
    std::string processName;
    ProcessState processState = ProcessState::New;

    int priority = 0;
    TickCount arrivalTime = 0;          // 创建时间
    int totalCpuTime = 0;               // 需要 CPU 的总时间
    int remainingCpuTime = 0;           // 剩余时间

    TickCount firstDispatchTime = -1;   // 首次上 CPU 的时间
    TickCount finishTime = -1;          // 完成时间
    TickCount totalWaitTime = 0;        // 累计等待（第 2 层用）
    TickCount cpuTimeUsed = 0;          // 实际获得 CPU 的时间
    int dispatchCount = 0;              // 被调度次数

    int memoryKB = 0;                   // 内存需求，第 1 层只记录，不分配

    // [L2] 阻塞原因；None 表示当前不在阻塞态
    BlockReason blockReason = BlockReason::None;
};

} // namespace osim
