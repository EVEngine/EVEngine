#include "social/editing/SocialDocument.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>

namespace eve::social_editing {
namespace {
const EditorValue* field(const EditorValue& value, const char* key) {
    const auto* o = value.getIf<EditorValue::Object>();
    if (!o) return nullptr;
    const auto f = o->find(key);
    return f == o->end() ? nullptr : &f->second;
}
EditorValue entityValue(const SocialEntityRecord& e) {
    return EditorValue::Object{{"id", e.id.value()}, {"label", e.label}, {"category", e.category}};
}
bool validEntity(std::string_view id, std::string_view label) { return !id.empty() && !label.empty(); }
Result<SocialEntityRecord> parseEntity(const EditorValue& value) {
    const auto* i        = field(value, "id");
    const auto* l        = field(value, "label");
    const auto* c        = field(value, "category");
    const auto* id       = i ? i->getIf<std::string>() : nullptr;
    const auto* label    = l ? l->getIf<std::string>() : nullptr;
    const auto* category = c ? c->getIf<std::string>() : nullptr;
    if (!id || !label || !category || !validEntity(*id, *label))
        return eve::editing::failed<SocialEntityRecord>(EditorStatus::Rejected, RuleId("editor.social.invalid-entity"),
                                                        "Social entity requires identity, label and category");
    return eve::editing::applied<SocialEntityRecord>({StableId(*id), *label, *category});
}
EditorValue edgeValue(const SocialEdgeRecord& e) {
    return EditorValue::Object{
        {"id", e.id.value()}, {"source", e.source.value()}, {"target", e.target.value()}, {"kind", e.kind},
        {"type", e.type},     {"weight", e.weight}};
}
bool validEdge(const SocialEdgeRecord& edge) {
    if (edge.id.value().empty() || edge.source.value().empty() || edge.target.value().empty() ||
        !std::isfinite(edge.weight))
        return false;
    if (edge.kind == "owner" || edge.kind == "controller") return true;
    return (edge.kind == "assignment" || edge.kind == "relation") && !edge.type.empty();
}
using EdgeIdentity = std::tuple<StableId::Uuid, std::string_view, StableId::Uuid, std::string_view>;
EdgeIdentity edgeIdentity(const SocialEdgeRecord& edge) {
    // Owner/control records occupy one runtime slot per source. Assignment
    // and relation records use the full directed, typed edge.
    const bool exclusive = edge.kind == "owner" || edge.kind == "controller";
    return {edge.source.uuid(), edge.kind, exclusive ? StableId::Uuid{} : edge.target.uuid(),
            exclusive ? std::string_view{} : std::string_view(edge.type)};
}
EditorDiagnostic edgeConflict(const SocialEdgeRecord& edge) {
    if (edge.kind == "owner")
        return eve::editing::ruleDiagnostic(eve::DiagnosticCode::Conflict, RuleId("editor.social.multiple-owners"),
                                            DiagnosticSeverity::Error, "Entity has multiple owners");
    if (edge.kind == "controller")
        return eve::editing::ruleDiagnostic(eve::DiagnosticCode::Conflict, RuleId("editor.social.multiple-controllers"),
                                            DiagnosticSeverity::Error, "Entity has multiple controllers");
    return eve::editing::ruleDiagnostic(eve::DiagnosticCode::Conflict, RuleId("editor.social.duplicate-edge"),
                                        DiagnosticSeverity::Error, "Duplicate social edge semantics");
}
Result<SocialEdgeRecord> parseEdge(const EditorValue& value) {
    auto str = [&](const char* k) -> const std::string* {
        const auto* v = field(value, k);
        return v ? v->getIf<std::string>() : nullptr;
    };
    const auto* w      = field(value, "weight");
    const auto* weight = w ? w->getIf<double>() : nullptr;
    const auto* whole  = w ? w->getIf<std::int64_t>() : nullptr;
    const auto *id = str("id"), *source = str("source"), *target = str("target"), *kind = str("kind"),
               *type = str("type");
    if (!id || !source || !target || !kind || !type || (!weight && !whole))
        return eve::editing::failed<SocialEdgeRecord>(
            EditorStatus::Rejected, RuleId("editor.social.invalid-edge"),
            "Social edge requires ids, supported kind/type and finite weight");
    SocialEdgeRecord edge{StableId(*id),
                          StableId(*source),
                          StableId(*target),
                          *kind,
                          *type,
                          weight ? *weight : static_cast<double>(*whole)};
    if (!validEdge(edge))
        return eve::editing::failed<SocialEdgeRecord>(
            EditorStatus::Rejected, RuleId("editor.social.invalid-edge"),
            "Social edge requires ids, supported kind/type and finite weight");
    return eve::editing::applied<SocialEdgeRecord>(std::move(edge));
}
DomainOperation op(const char* t, const char* inverse, const std::string& target, EditorValue payload, EditorValue undo,
                   const StableId& id) {
    DomainOperation r;
    r.type        = t;
    r.inverseType = inverse;
    r.target      = TargetId(target);
    r.payload     = std::move(payload);
    r.inverse     = std::move(undo);
    r.hasInverse  = true;
    r.affectedObjects.push_back({TargetId(target), id.value(), 0});
    return r;
}
template <class T>
std::vector<T> values(const std::map<StableId, T>& m) {
    std::vector<T> r;
    r.reserve(m.size());
    for (const auto& [id, v] : m) {
        (void)id;
        r.push_back(v);
    }
    return r;
}
}  // namespace

SocialDocumentTarget::SocialDocumentTarget(std::string id) : id_(std::move(id)) {}
TargetDescriptor SocialDocumentTarget::describe() const {
    return {TargetId(id_), "social-document", revisionValue(), false, {editorCapabilityId()}};
}
void* SocialDocumentTarget::queryCapability(const CapabilityId& capability) {
    return capability == editorCapabilityId() ? static_cast<SocialDocumentTarget*>(this) : nullptr;
}
Result<void> SocialDocumentTarget::applyDomainOperation(const DomainOperation& o) {
    if (o.target != TargetId(id_))
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.target"),
                                          "Operation targets another social document");
    if (o.type == "social.entity.set.v1") {
        auto v = parseEntity(o.payload);
        if (!v.ok())
            return eve::editing::failed<void>(v.code(), RuleId("editor.social.entity-payload"),
                                              "Invalid entity payload");
        entities_.insert_or_assign(v.value().id, v.value());
    } else if (o.type == "social.edge.set.v1") {
        auto v = parseEdge(o.payload);
        if (!v.ok())
            return eve::editing::failed<void>(v.code(), RuleId("editor.social.edge-payload"), "Invalid edge payload");
        auto checked = checkEdgePublication(v.value());
        if (!checked.ok()) return checked;
        edges_.insert_or_assign(v.value().id, v.value());
    } else if (o.type == "social.entity.delete.v1" || o.type == "social.edge.delete.v1") {
        const auto* id = o.payload.getIf<std::string>();
        if (!id)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.delete-payload"),
                                              "Delete requires a stable id");
        const StableId stable(*id);
        if (o.type == "social.entity.delete.v1") {
            if (entityInUse(stable))
                return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.social.entity-in-use"),
                                                  "Entity is referenced by an edge");
            if (!entities_.erase(stable))
                return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.social.entity-not-found"),
                                                  "Entity was not found");
        } else if (!edges_.erase(stable))
            return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.social.edge-not-found"),
                                              "Edge was not found");
    } else
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.operation"),
                                          "Unsupported social operation");
    bumpRevision();
    widenDirty(0, 0);
    return eve::editing::applied<void>();
}
std::unique_ptr<IDomainOperationTarget> SocialDocumentTarget::cloneDomainState() const {
    return std::make_unique<SocialDocumentTarget>(*this);
}
Result<void> SocialDocumentTarget::commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) {
    auto* t = dynamic_cast<SocialDocumentTarget*>(candidate.get());
    if (!t || t->id_ != id_)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.staging"),
                                          "Invalid staged social state");
    entities_.swap(t->entities_);
    edges_.swap(t->edges_);
    setRevision(t->revisionValue());
    setDirtyRegion(t->dirtyRegion());
    return eve::editing::applied<void>();
}
std::vector<SocialEntityRecord>        SocialDocumentTarget::entities() const { return values(entities_); }
std::vector<SocialEdgeRecord>          SocialDocumentTarget::edges() const { return values(edges_); }
Result<DomainOperation> SocialDocumentTarget::makeSetEntity(const SocialEntityRecord& e) const {
    if (!validEntity(e.id.value(), e.label))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.social.invalid-entity"),
                                                              "Cannot plan invalid entity");
    const auto f = entities_.find(e.id);
    return eve::editing::applied<DomainOperation>(
        op("social.entity.set.v1", f == entities_.end() ? "social.entity.delete.v1" : "social.entity.set.v1", id_,
           entityValue(e), f == entities_.end() ? EditorValue(e.id.value()) : entityValue(f->second), e.id));
}
Result<DomainOperation> SocialDocumentTarget::makeDeleteEntity(const StableId& id) const {
    const auto f = entities_.find(id);
    if (f == entities_.end())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.social.entity-not-found"),
                                                     "Entity was not found");
    if (entityInUse(id))
        return eve::editing::failed<DomainOperation>(EditorStatus::Conflict, RuleId("editor.social.entity-in-use"),
                                                     "Entity is referenced by an edge");
    return eve::editing::applied<DomainOperation>(
        op("social.entity.delete.v1", "social.entity.set.v1", id_, id.value(), entityValue(f->second), id));
}
bool SocialDocumentTarget::entityInUse(const StableId& id) const {
    return std::any_of(edges_.begin(), edges_.end(),
                       [&](const auto& entry) { return entry.second.source == id || entry.second.target == id; });
}
Result<void> SocialDocumentTarget::checkEdgePublication(const SocialEdgeRecord& edge) const {
    if (!entities_.contains(edge.source) || !entities_.contains(edge.target))
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.social.missing-endpoint"),
                                          "Social edge endpoints must exist");
    const auto identity = edgeIdentity(edge);
    for (const auto& [id, current] : edges_)
        if (id != edge.id && edgeIdentity(current) == identity) return Result<void>::failure(edgeConflict(edge));
    return eve::editing::applied<void>();
}
Result<DomainOperation> SocialDocumentTarget::makeSetEdge(const SocialEdgeRecord& e) const {
    if (!validEdge(e))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.social.invalid-edge"),
                                                     "Cannot plan invalid edge");
    auto checked = checkEdgePublication(e);
    if (!checked.ok()) return Result<DomainOperation>::failure(checked.status());
    const auto f = edges_.find(e.id);
    return eve::editing::applied<DomainOperation>(
        op("social.edge.set.v1", f == edges_.end() ? "social.edge.delete.v1" : "social.edge.set.v1", id_, edgeValue(e),
           f == edges_.end() ? EditorValue(e.id.value()) : edgeValue(f->second), e.id));
}
Result<DomainOperation> SocialDocumentTarget::makeDeleteEdge(const StableId& id) const {
    const auto f = edges_.find(id);
    if (f == edges_.end())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.social.edge-not-found"),
                                                     "Edge was not found");
    return eve::editing::applied<DomainOperation>(
        op("social.edge.delete.v1", "social.edge.set.v1", id_, id.value(), edgeValue(f->second), id));
}
std::vector<EditorDiagnostic> SocialDocumentTarget::validate() const {
    std::vector<EditorDiagnostic>                                      r;
    std::set<EdgeIdentity>                                             unique;
    for (const auto& [id, e] : edges_) {
        if (!entities_.contains(e.source) || !entities_.contains(e.target))
            r.push_back(eve::editing::ruleDiagnostic(
                eve::DiagnosticCode::NotFound, RuleId("editor.social.missing-endpoint"),
                DiagnosticSeverity::Error, "Edge " + id.value() + " has a missing endpoint"));
        if (!unique.emplace(edgeIdentity(e)).second) r.push_back(edgeConflict(e));
    }
    return r;
}
EditorValue SocialDocumentTarget::snapshotValue() const {
    EditorValue::Array entities, edges;
    for (const auto& [id, v] : entities_) {
        (void)id;
        entities.push_back(entityValue(v));
    }
    for (const auto& [id, v] : edges_) {
        (void)id;
        edges.push_back(edgeValue(v));
    }
    return EditorValue::Object{
        {"schemaVersion", int64_t{1}}, {"entities", std::move(entities)}, {"edges", std::move(edges)}};
}
Result<void> SocialDocumentTarget::loadSnapshot(const EditorValue& s) {
    const auto *v = field(s, "schemaVersion"), *ns = field(s, "entities"), *es = field(s, "edges");
    const auto* version = v ? v->getIf<int64_t>() : nullptr;
    const auto* nodes   = ns ? ns->getIf<EditorValue::Array>() : nullptr;
    const auto* edges   = es ? es->getIf<EditorValue::Array>() : nullptr;
    if (!version || *version != 1 || !nodes || !edges)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.snapshot"),
                                          "Invalid social snapshot envelope");
    SocialDocumentTarget c(id_);
    for (const auto& e : *nodes) {
        auto p = parseEntity(e);
        if (!p.ok() || !c.entities_.emplace(p.value().id, p.value()).second)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.snapshot-entity"),
                                              "Invalid or duplicate snapshot entity");
    }
    for (const auto& e : *edges) {
        auto p = parseEdge(e);
        if (!p.ok() || !c.edges_.emplace(p.value().id, p.value()).second)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.snapshot-edge"),
                                              "Invalid or duplicate snapshot edge");
    }
    for (const auto& d : c.validate())
        if (d.severity() == DiagnosticSeverity::Error)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.social.snapshot-invariant"),
                                              "Social snapshot violates graph invariants");
    entities_ = std::move(c.entities_);
    edges_    = std::move(c.edges_);
    bumpRevision();
    widenDirty(0, 0);
    return eve::editing::applied<void>();
}

}  // namespace eve::social_editing
