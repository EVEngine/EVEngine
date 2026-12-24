#include "action/input/ActionInputBuffer.h"

#include <algorithm>
#include <utility>

namespace eve::action::input {
namespace {

bool matchesAllow(const std::string& input, const std::vector<std::string>& allows) {
    return std::find(allows.begin(), allows.end(), input) != allows.end();
}

}  // namespace

ActionInputBuffer::ActionInputBuffer(std::uint32_t capacity, std::uint32_t lifetimeTicks)
    : capacity_(capacity), lifetimeTicks_(lifetimeTicks) {}

Result<void> ActionInputBuffer::push(BufferedInput input) {
    if (!input.subject.isValid()) return Result<void>::failure(
        Diagnostic::error(DiagnosticCode::InvalidArgument, "buffered subject is nil", "subject"));
    if (input.input.empty()) return Result<void>::failure(
        Diagnostic::error(DiagnosticCode::InvalidArgument, "buffered input is empty", "input"));
    if (capacity_ == 0 || lifetimeTicks_ == 0) return Result<void>::failure(
        Diagnostic::error(DiagnosticCode::InvalidArgument, "input buffer capacity/lifetime invalid", "capacity"));
    if (entries_.size() >= capacity_)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Failed, "action input buffer is full", "buffer"));
    entries_.push_back(std::move(input));
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> ActionInputBuffer::expire(SimulationTick now) {
    std::erase_if(entries_, [&](const BufferedInput& entry) {
        return now > entry.tick && now.value() - entry.tick.value() > lifetimeTicks_;
    });
    return Result<void>::success(Status::success(StatusCode::Applied));
}

auto ActionInputBuffer::bestMatch(SubjectRef subject, const std::vector<std::string>& allows) const
    -> std::deque<BufferedInput>::const_iterator {
    auto best = entries_.end();
    for (auto entry = entries_.begin(); entry != entries_.end(); ++entry) {
        if (entry->subject != subject || !matchesAllow(entry->input, allows)) continue;
        if (best == entries_.end() || entry->priority > best->priority ||
            (entry->priority == best->priority && entry->tick < best->tick))
            best = entry;
    }
    return best;
}

Result<BufferedInput> ActionInputBuffer::peek(SubjectRef subject, const std::vector<std::string>& allows) const {
    const auto best = bestMatch(subject, allows);
    if (best == entries_.end())
        return Result<BufferedInput>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "no buffered input matched", "input"));
    return Result<BufferedInput>::success(*best);
}

Result<BufferedInput> ActionInputBuffer::consume(SubjectRef subject, const std::vector<std::string>& allows) {
    const auto best = bestMatch(subject, allows);
    if (best == entries_.end())
        return Result<BufferedInput>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "no buffered input matched", "input"));
    auto          selected = entries_.begin() + (best - entries_.cbegin());
    BufferedInput value    = std::move(*selected);
    entries_.erase(selected);
    return Result<BufferedInput>::success(std::move(value), Status::success(StatusCode::Applied));
}

void ActionInputBuffer::clear(SubjectRef subject) {
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [&](const BufferedInput& entry) { return entry.subject == subject; }),
                   entries_.end());
}

}  // namespace eve::action::input
