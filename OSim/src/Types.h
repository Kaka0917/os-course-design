#pragma once

#include <string>

namespace osim {

// ============================================================
// [L1] 第 1 层：ProcessId / TickCount / ProcessState
// [L2] 第 2 层：新增 BlockReason 与阻塞原因名称
// ============================================================

using ProcessId = int;
using TickCount = long long;

// 进程状态。第 1 层只使用 New / Ready / Running / Terminated；
// 第 2 层启用全部 7 个状态（增加阻塞、静止就绪、静止阻塞）。
enum class ProcessState {
    New,             // 创建
    Ready,           // 活动就绪
    ReadySuspend,    // 静止就绪
    Running,         // 执行
    Blocked,         // 活动阻塞
    BlockedSuspend,  // 静止阻塞
    Terminated       // 终止
};

// [L2] 阻塞原因。第 2 层只用到 Manual / Event，
// 其余枚举值是给后续同步、I/O、缺页、资源等待预留的。
enum class BlockReason {
    None,
    Manual,
    Event,
    Semaphore,
    Io,
    PageFault,
    Resource,
    Message,
    Thread
};

inline const char* getBlockReasonName(BlockReason reason) {
    switch (reason) {
    case BlockReason::None:      return "无";
    case BlockReason::Manual:    return "手动";
    case BlockReason::Event:     return "事件";
    case BlockReason::Semaphore: return "信号量";
    case BlockReason::Io:        return "I/O";
    case BlockReason::PageFault: return "缺页";
    case BlockReason::Resource:  return "资源";
    case BlockReason::Message:   return "消息";
    case BlockReason::Thread:    return "线程";
    }
    return "未知";
}

inline const char* getStateName(ProcessState state) {
    switch (state) {
    case ProcessState::New:            return "创建";
    case ProcessState::Ready:          return "活动就绪";
    case ProcessState::ReadySuspend:   return "静止就绪";
    case ProcessState::Running:        return "执行";
    case ProcessState::Blocked:        return "活动阻塞";
    case ProcessState::BlockedSuspend: return "静止阻塞";
    case ProcessState::Terminated:     return "终止";
    }
    return "未知";
}

} // namespace osim
