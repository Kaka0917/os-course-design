#pragma once

#include "Types.h"

#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace osim {

// ============================================================
// [L4] 进程通信补充：按进程划分的信箱 / 消息队列
// ============================================================

struct MessageView {
    ProcessId from = -1;
    ProcessId to = -1;
    std::string text;
};

struct MailboxView {
    ProcessId owner = -1;
    std::vector<MessageView> messages;
};

class MessageQueue {
public:
    bool send(ProcessId from, ProcessId to, const std::string& text);
    bool receive(ProcessId owner, MessageView* outMessage);
    std::size_t count(ProcessId owner) const;
    void clearProcess(ProcessId owner);
    void clear();

    std::vector<MailboxView> snapshot() const;

private:
    struct Message {
        ProcessId from = -1;
        ProcessId to = -1;
        std::string text;
    };

    std::unordered_map<ProcessId, std::deque<Message>> mailboxes_;
};

} // namespace osim
