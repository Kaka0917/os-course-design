#pragma once

#include "Types.h"

#include <string>
#include <vector>

namespace osim {

struct TraceRecord {
    TickCount time = 0;
    ProcessId processId = -1;
    std::string eventName;
    ProcessState fromState = ProcessState::New;
    ProcessState toState = ProcessState::New;
    std::string note;
};

// 黑匣子：只记录，不改变系统行为。
class Trace {
public:
    void recordEvent(TickCount time,
                     ProcessId processId,
                     const std::string& eventName,
                     ProcessState fromState,
                     ProcessState toState,
                     const std::string& note = "");

    void printAllRecords() const;

    const std::vector<TraceRecord>& getAllRecords() const { return records_; }

private:
    std::vector<TraceRecord> records_;
};

} // namespace osim
