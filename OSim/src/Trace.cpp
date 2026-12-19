#include "Trace.h"
#include "Text.h"

#include <iostream>

namespace osim {

void Trace::recordEvent(TickCount time,
                        ProcessId processId,
                        const std::string& eventName,
                        ProcessState fromState,
                        ProcessState toState,
                        const std::string& note) {
    records_.push_back(TraceRecord{time, processId, eventName, fromState, toState, note});
}

void Trace::printAllRecords() const {
    if (records_.empty()) {
        std::cout << "（暂无 trace 记录）\n";
        return;
    }

    std::cout << padToDisplayWidth("时间", 8)
              << padToDisplayWidth("PID", 6)
              << padToDisplayWidth("事件", 12)
              << padToDisplayWidth("状态迁移", 28)
              << "说明\n";
    std::cout << std::string(88, '-') << "\n";

    for (const TraceRecord& record : records_) {
        std::string transition =
            std::string(getStateName(record.fromState)) + " -> " + getStateName(record.toState);

        std::cout << padToDisplayWidth(std::to_string(record.time), 8)
                  << padToDisplayWidth(std::to_string(record.processId), 6)
                  << padToDisplayWidth(record.eventName, 12)
                  << padToDisplayWidth(transition, 28)
                  << record.note << "\n";
    }
}

} // namespace osim
