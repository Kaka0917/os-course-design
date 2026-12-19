#pragma once

namespace osim {

struct Config {
    int quantum = 2;                // [L3] RR 时间片
    int bufferCapacity = 3;         // [L4] 生产者-消费者缓冲区容量
    unsigned seed = 20261106u;      // 场景随机种子，后续层用
    bool traceEnabled = true;       // 是否记录 trace
};

} // namespace osim
