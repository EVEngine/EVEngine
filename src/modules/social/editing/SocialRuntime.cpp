#include "social/SocialGraph.h"
#include "social/editing/SocialDocument.h"

#include <type_traits>
#include <utility>

namespace eve::social_editing {
Result<void> SocialRuntimeApplier::apply(const SocialDocumentTarget& document,
                                               social::SocialGraph* runtime) const {
    if (!runtime)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.runtime"),
                                          "Live SocialGraph is required");
    const auto diagnostics = document.validate();
    for (const auto& d : diagnostics)
        if (d.severity() == DiagnosticSeverity::Error)
            return Result<void>::failure(eve::Status(EditorStatus::Rejected, diagnostics));
    social::SocialGraph candidate;
    for (const auto& e : document.edges()) {
        bool accepted = false;
        if (e.kind == "owner")
            accepted = candidate.setOwner(e.source.value(), e.target.value());
        else if (e.kind == "controller")
            accepted = candidate.setController(e.source.value(), e.target.value());
        else if (e.kind == "assignment")
            accepted = candidate.assign(e.source.value(), e.type, e.target.value());
        else
            accepted = candidate.setRelation(e.source.value(), e.target.value(), e.type, e.weight);
        if (!accepted)
            return eve::editing::failed<void>(EditorStatus::Failed,
                                              RuleId("editor.social.runtime-edge"),
                                              "Social runtime rejected an authored edge");
    }
    static_assert(std::is_nothrow_move_assignable_v<social::SocialGraph>);
    *runtime = std::move(candidate);
    return eve::editing::applied<void>();
}
}  // namespace eve::social_editing
