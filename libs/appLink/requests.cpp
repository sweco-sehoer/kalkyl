#include "appLink/requests.h"

#include <algorithm>
#include <utility>

#include "appLink/errors.h"

namespace kalkyl::applink {

// Klockan går att byta i tester; utan klocka gäller steady_clock.
RequestTable::RequestTable(std::function<TimePoint()> now) : now_(std::move(now)) {
    if (!now_) now_ = Clock::now;
}

void RequestTable::setMaxMessageBytes(std::size_t bytes) {
    maxMessageBytes_ = bytes;
}

// Delar ut nästa lediga id (1 till 2^53 - 1) som inte redan är obesvarat.
std::int64_t RequestTable::allocateId() {
    std::int64_t id = 0;
    do {
        id = nextId_;
        nextId_ = nextId_ >= kMaxRequestId ? 1 : nextId_ + 1;
    } while (inFlight_.count(id) != 0);
    return id;
}

// Skickar köade frågor så länge det finns plats. En fråga som är för stor avslutas med too_large.
void RequestTable::fill(Step& step) {
    while (inFlight_.size() < kMaxInFlight && !queue_.empty()) {
        Entry entry = std::move(queue_.front());
        queue_.pop_front();
        if (!entry.firstSent) entry.firstSent = now_();
        const std::int64_t id = allocateId();
        std::string text = requestText(id, entry.op, entry.body);
        if (text.size() > maxMessageBytes_) {
            step.finished.push_back({std::move(entry.done),
                                     localError(id, "too_large", "Frågan är större än PoleMate tar emot.")});
            continue;
        }
        step.send.push_back(std::move(text));
        inFlight_.emplace(id, std::move(entry));
    }
}

// En fråga som varit upptagen för länge avslutas med det lokala felet gave_up.
void RequestTable::giveUp(Entry&& entry, Step& step) {
    step.finished.push_back({std::move(entry.done),
                             localError(0, "gave_up", "PoleMate var upptaget för länge.")});
}

RequestTable::Step RequestTable::add(std::string op, Json body, Done done) {
    Step step;
    Entry entry;
    entry.op = std::move(op);
    entry.body = std::move(body);
    entry.done = std::move(done);
    queue_.push_back(std::move(entry));
    fill(step);
    return step;
}

RequestTable::Step RequestTable::onResponse(const Response& response) {
    Step step;
    auto it = inFlight_.find(response.id);
    if (it == inFlight_.end()) return step;
    Entry entry = std::move(it->second);
    inFlight_.erase(it);

    if (!response.ok && classify(response.error.code) == ErrorClass::Retry) {
        const TimePoint now = now_();
        const TimePoint deadline = *entry.firstSent + kGiveUp;
        if (now >= deadline) {
            giveUp(std::move(entry), step);
        } else {
            auto delay = std::chrono::milliseconds(response.error.retryAfterMs.value_or(kBusyDefault.count()));
            delay = std::max(delay, kBusyFloor);
            entry.retryAt = std::min(now + delay, deadline);
            waiting_.push_back(std::move(entry));
        }
    } else {
        step.finished.push_back({std::move(entry.done), response});
    }
    fill(step);
    return step;
}

RequestTable::Step RequestTable::takeDue(TimePoint now) {
    Step step;
    std::vector<Entry> due;
    std::vector<Entry> keep;
    for (Entry& entry : waiting_) {
        if (entry.retryAt <= now) due.push_back(std::move(entry));
        else keep.push_back(std::move(entry));
    }
    waiting_ = std::move(keep);
    // De som är aktuella går före de köade, i sin ordning.
    for (auto it = due.rbegin(); it != due.rend(); ++it) {
        if (now >= *it->firstSent + kGiveUp) giveUp(std::move(*it), step);
        else queue_.push_front(std::move(*it));
    }
    fill(step);
    return step;
}

RequestTable::Step RequestTable::wakeAll() {
    const TimePoint now = now_();
    for (Entry& entry : waiting_) entry.retryAt = now;
    return takeDue(now);
}

RequestTable::Step RequestTable::failAll(const std::string& code, const std::string& message) {
    Step step;
    for (auto& [id, entry] : inFlight_) {
        step.finished.push_back({std::move(entry.done), localError(id, code, message)});
    }
    for (Entry& entry : waiting_) {
        step.finished.push_back({std::move(entry.done), localError(0, code, message)});
    }
    for (Entry& entry : queue_) {
        step.finished.push_back({std::move(entry.done), localError(0, code, message)});
    }
    inFlight_.clear();
    waiting_.clear();
    queue_.clear();
    return step;
}

std::optional<RequestTable::TimePoint> RequestTable::nextDue() const {
    std::optional<TimePoint> next;
    for (const Entry& entry : waiting_) {
        if (!next || entry.retryAt < *next) next = entry.retryAt;
    }
    return next;
}

} // namespace kalkyl::applink
