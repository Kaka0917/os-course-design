#include "Message.h"

#include <algorithm>

namespace osim {

bool MessageQueue::send(ProcessId from, ProcessId to, const std::string& text) {
    if (from < 0 || to < 0 || text.empty()) return false;

    Message message;
    message.from = from;
    message.to = to;
    message.text = text;
    mailboxes_[to].push_back(std::move(message));
    return true;
}

bool MessageQueue::receive(ProcessId owner, MessageView* outMessage) {
    auto position = mailboxes_.find(owner);
    if (position == mailboxes_.end() || position->second.empty()) return false;

    const Message& message = position->second.front();
    if (outMessage) {
        outMessage->from = message.from;
        outMessage->to = message.to;
        outMessage->text = message.text;
    }
    position->second.pop_front();
    if (position->second.empty()) mailboxes_.erase(position);
    return true;
}

std::size_t MessageQueue::count(ProcessId owner) const {
    auto position = mailboxes_.find(owner);
    return position == mailboxes_.end() ? 0 : position->second.size();
}

void MessageQueue::clearProcess(ProcessId owner) {
    mailboxes_.erase(owner);
}

void MessageQueue::clear() {
    mailboxes_.clear();
}

std::vector<MailboxView> MessageQueue::snapshot() const {
    std::vector<MailboxView> result;
    for (const auto& entry : mailboxes_) {
        MailboxView mailbox;
        mailbox.owner = entry.first;
        for (const Message& message : entry.second) {
            MessageView view;
            view.from = message.from;
            view.to = message.to;
            view.text = message.text;
            mailbox.messages.push_back(std::move(view));
        }
        result.push_back(std::move(mailbox));
    }
    std::sort(result.begin(), result.end(),
              [](const MailboxView& left, const MailboxView& right) {
                  return left.owner < right.owner;
              });
    return result;
}

} // namespace osim
