#include "attributes/StateAccessAdapter.h"
#include "common/ValueRead.h"

#include <cmath>
#include <string>
#include <utility>

namespace eve::attributes {
namespace {

eve::Result<eve::MutationReceipt> failure(eve::DiagnosticCode code, std::string message, std::string path = {}) {
    return eve::Result<eve::MutationReceipt>::failure(
        eve::Diagnostic::error(code, std::move(message), std::move(path)));
}

}  // namespace

bool AttributeSetStateAdapter::owns(std::string_view subject) const noexcept {
    return !subject.empty() && !attributes_.get().subject().empty() && attributes_.get().subject() == subject;
}

std::optional<eve::Value> AttributeSetStateAdapter::value(std::string_view subject, std::string_view key) const {
    if (!owns(subject) || key.empty() || !attributes_.get().has(std::string(key))) return std::nullopt;
    return eve::Value(attributes_.get().getFinal(std::string(key)));
}

std::optional<eve::Value> AttributeSetStateAdapter::attribute(std::string_view subject, std::string_view key) const {
    return value(subject, key);
}

std::optional<eve::Value> AttributeSetStateAdapter::state(std::string_view subject, std::string_view key) const {
    return value(subject, key);
}

eve::Result<eve::MutationReceipt> AttributeSetStateAdapter::apply(std::span<const eve::StateMutation> mutations,
                                                                  const eve::MutationContext&         context) {
    AttributeSet candidate(attributes_.get(), AttributeSet::Detached{});
    std::size_t  changed = 0;
    for (std::size_t index = 0; index < mutations.size(); ++index) {
        const auto& mutation = mutations[index];
        const auto  path     = [index] { return "mutations[" + std::to_string(index) + "]"; };
        if (mutation.persistent)
            return failure(eve::DiagnosticCode::Unsupported,
                           "AttributeSet mutations are volatile; use StatePatch for persistence", path());
        if (!owns(mutation.subject) || mutation.key.empty())
            return failure(eve::DiagnosticCode::InvalidArgument,
                           "attribute mutation requires this set's subject and a key", path());
        if (mutation.kind != eve::MutationKind::Set && mutation.kind != eve::MutationKind::AddNumber)
            return failure(eve::DiagnosticCode::Unsupported, "AttributeSet supports Set and AddNumber only", path());
        const auto amount = eve::readNumericDoubleValue(mutation.value);
        if (!amount || !std::isfinite(amount.value()))
            return failure(eve::DiagnosticCode::InvalidArgument, "attribute mutation value must be a finite number",
                           path() + ".value");
        const double base =
            mutation.kind == eve::MutationKind::Set ? amount.value() : candidate.getBase(mutation.key) + amount.value();
        if (!std::isfinite(base))
            return failure(eve::DiagnosticCode::InvalidArgument, "attribute mutation overflows its base",
                           path() + ".value");
        const bool   created = !candidate.has(mutation.key);
        const double before = candidate.getFinal(mutation.key);
        candidate.setBase(mutation.key, base);
        if (created || before != candidate.getFinal(mutation.key)) ++changed;
    }
    eve::MutationReceipt receipt{context.transactionId, changed};
    attributes_.get().adoptValues(std::move(candidate));
    return eve::Result<eve::MutationReceipt>::success(
        std::move(receipt), eve::Status::success(changed == 0 ? eve::StatusCode::NoOp : eve::StatusCode::Applied));
}

}  // namespace eve::attributes
