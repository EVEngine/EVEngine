#include "procgen/biome/editing/BiomeTarget.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <utility>
#include "editing/EditingValueRead.h"
namespace eve::biome_editing {
namespace {
constexpr int priorityLimit = 100000;

const EditorValue* field(const EditorValue& v, const char* k) {
    const auto* o = v.getIf<EditorValue::Object>();
    if (!o) return nullptr;
    const auto i = o->find(k);
    return i == o->end() ? nullptr : &i->second;
}
std::optional<float> finiteFloat(const EditorValue* value) {
    if (!value) return {};
    auto number = editing::numericValue(*value);
    if (!number.ok() || !std::isfinite(number.value()) || std::abs(number.value()) > std::numeric_limits<float>::max())
        return {};
    return static_cast<float>(number.value());
}
EditorValue assetValue(const BiomeAssetValue& v) {
    return EditorValue::Object{{"id", v.id.value()},     {"asset", v.asset},       {"weight", v.weight},
                               {"minScale", v.minScale}, {"maxScale", v.maxScale}, {"randomYaw", v.randomYaw}};
}
EditorValue layerValue(const BiomeLayerValue& v) {
    EditorValue::Array a;
    for (const auto& x : v.assets) a.push_back(assetValue(x));
    return EditorValue::Object{{"id", v.id.value()},        {"name", v.name},
                               {"spatial", v.spatialAsset}, {"priority", int64_t{v.priority}},
                               {"density", v.density},      {"assets", std::move(a)}};
}
Result<BiomeAssetValue> parseAsset(const EditorValue& v) {
    BiomeAssetValue o;
    const auto *    id = field(v, "id"), *asset = field(v, "asset"), *yaw = field(v, "randomYaw");
    const auto*     ids    = id ? id->getIf<std::string>() : nullptr;
    const auto*     assets = asset ? asset->getIf<std::string>() : nullptr;
    const auto*     yaws   = yaw ? yaw->getIf<bool>() : nullptr;
    if (!ids || ids->empty() || !assets || !yaws)
        return eve::editing::failed<BiomeAssetValue>(EditorStatus::Rejected, RuleId("editor.biome.asset"),
                                                     "Biome asset identity is invalid");
    o.id                 = ObjectId(*ids);
    o.asset              = *assets;
    o.randomYaw          = *yaws;
    float*      values[] = {&o.weight, &o.minScale, &o.maxScale};
    const char* fields[] = {"weight", "minScale", "maxScale"};
    for (int i = 0; i < 3; ++i) {
        const auto n = finiteFloat(field(v, fields[i]));
        if (!n)
            return eve::editing::failed<BiomeAssetValue>(EditorStatus::Rejected, RuleId("editor.biome.asset-number"),
                                                         "Biome asset number is invalid");
        *values[i] = *n;
    }
    return eve::editing::applied<BiomeAssetValue>(std::move(o));
}
Result<BiomeLayerValue> parseLayer(const EditorValue& v) {
    BiomeLayerValue o;
    const auto *    id = field(v, "id"), *name = field(v, "name"), *spatial = field(v, "spatial"),
               *priority = field(v, "priority"), *density = field(v, "density"), *assets = field(v, "assets");
    const auto* ids        = id ? id->getIf<std::string>() : nullptr;
    const auto* names      = name ? name->getIf<std::string>() : nullptr;
    const auto* spatials   = spatial ? spatial->getIf<std::string>() : nullptr;
    const auto* priorities = priority ? priority->getIf<int64_t>() : nullptr;
    const auto  densities  = finiteFloat(density);
    const auto* a          = assets ? assets->getIf<EditorValue::Array>() : nullptr;
    if (!ids || ids->empty() || !names || !spatials || !priorities || *priorities < -priorityLimit ||
        *priorities > priorityLimit || !densities || !a || a->size() > 4096)
        return eve::editing::failed<BiomeLayerValue>(EditorStatus::Rejected, RuleId("editor.biome.layer"),
                                                     "Biome layer is invalid");
    o.id           = ObjectId(*ids);
    o.name         = *names;
    o.spatialAsset = *spatials;
    o.priority     = static_cast<int>(*priorities);
    o.density      = *densities;
    o.assets.reserve(a->size());
    for (const auto& x : *a) {
        auto parsed = parseAsset(x);
        if (!parsed.ok())
            return eve::editing::failed<BiomeLayerValue>(EditorStatus::Rejected, RuleId("editor.biome.asset"),
                                                         "Biome layer contains invalid asset");
        o.assets.push_back(std::move(parsed.value()));
    }
    return eve::editing::applied<BiomeLayerValue>(std::move(o));
}
PropertyDescriptor prop(std::string p, PropertyType t, EditorValue v, const char* c, double min = -1e9,
                        double max = 1e9) {
    PropertyDescriptor d;
    d.path            = PropertyPath(p);
    d.displayNameKey  = "editor.biome." + p;
    d.category        = c;
    d.type            = t;
    d.defaultValue    = std::move(v);
    d.flags           = PropertyFlag::Runtime;
    d.numeric.minimum = min;
    d.numeric.maximum = max;
    return d;
}
bool errors(const std::vector<EditorDiagnostic>& d) {
    return std::any_of(d.begin(), d.end(), [](const auto& v) { return v.severity() == DiagnosticSeverity::Error; });
}
EditorDiagnostic diagnostic(const char* rule, DiagnosticSeverity severity, std::string message) {
    return eve::editing::ruleDiagnostic(eve::DiagnosticCode::InvalidArgument, RuleId(rule), severity,
                                        std::move(message));
}
}  // namespace
BiomeDocumentTarget::BiomeDocumentTarget(std::string id) : id_(std::move(id)) {}
TargetDescriptor BiomeDocumentTarget::describe() const {
    return {TargetId(id_),
            "biome-rules",
            revisionValue(),
            false,
            {propertyCapabilityId(), IEditingSnapshotProvider::editingCapabilityId()}};
}
void* BiomeDocumentTarget::queryCapability(const CapabilityId& c) {
    if (c == propertyCapabilityId()) return static_cast<IPropertyProvider*>(this);
    if (c == IEditingSnapshotProvider::editingCapabilityId())
        return static_cast<IEditingSnapshotProvider*>(this);
    return nullptr;
}
bool BiomeDocumentTarget::matches(const SelectionSnapshot& s) const {
    if (s.items.empty()) return false;
    const auto type = s.items.front().type;
    for (const auto& i : s.items) {
        if (i.target != TargetId(id_) || i.type != type) return false;
        bool found = false;
        if (type == "biome.document")
            found = i.item.value() == id_;
        else if (type == "biome.layer")
            found = std::any_of(layers_.begin(), layers_.end(),
                                [&](const auto& v) { return v.id.value() == i.item.value(); });
        else if (type == "biome.asset")
            for (const auto& l : layers_)
                found |= std::any_of(l.assets.begin(), l.assets.end(),
                                     [&](const auto& v) { return v.id.value() == i.item.value(); });
        else
            return false;
        if (!found) return false;
    }
    return true;
}
eve::Result<eve::Revision> BiomeDocumentTarget::currentRevision(const SelectionSnapshot& s) const {
    if (!matches(s))
        return eve::Result<eve::Revision>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "Biome selection mismatch", "editor.biome.selection"));
    return eve::Result<eve::Revision>::success(eve::Revision(revisionValue()));
}
PropertySchema BiomeDocumentTarget::schema(const SelectionSnapshot& s) const {
    PropertySchema schema;
    if (!s.items.empty() && s.items.front().type == "biome.document") {
        schema.typeId = "biome.document";
        for (const auto name : biomeSchemeNames) {
            auto descriptor = prop("schemes." + std::string(name), PropertyType::AssetRef, "", "schemes");
            schema.properties.push_back(std::move(descriptor));
        }
    } else if (!s.items.empty() && s.items.front().type == "biome.asset") {
        schema.typeId     = "biome.asset";
        schema.properties = {prop("asset.ref", PropertyType::AssetRef, "", "asset"),
                             prop("asset.weight", PropertyType::Float, 1.0, "asset", .0001, 1e9),
                             prop("asset.scale", PropertyType::Vec2, EditorValue::Array{1.0, 1.0}, "asset", .0001, 1e9),
                             prop("asset.randomYaw", PropertyType::Bool, true, "asset")};
        schema.properties[0].assetTypeFilters = {"model3d", "prefab"};
    } else {
        schema.typeId     = "biome.layer";
        schema.properties = {
            prop("layer.spatial", PropertyType::AssetRef, "", "layer"),
            prop("layer.priority", PropertyType::Int, int64_t{0}, "layer", -priorityLimit, priorityLimit),
            prop("layer.density", PropertyType::Float, 1.0, "layer", 0, 1)};
        schema.properties[0].assetTypeFilters = {"spatial", "volume", "spline", "heightfield"};
    }
    return schema;
}
PropertyReadResult BiomeDocumentTarget::read(const SelectionSnapshot& s, const PropertyPath& p) const {
    if (!matches(s) || !schema(s).find(p)) return {};
    std::optional<EditorValue> common;
    for (const auto& i : s.items) {
        EditorValue value;
        if (i.type == "biome.document") {
            for (std::size_t slot = 0; slot < biomeSchemeNames.size(); ++slot)
                if (p.value() == "schemes." + std::string(biomeSchemeNames[slot]))
                    value = schemes_[slot] ? schemes_[slot]->format() : std::string{};
        } else if (i.type == "biome.layer") {
            const auto& v = *std::find_if(layers_.begin(), layers_.end(),
                                          [&](const auto& x) { return x.id.value() == i.item.value(); });
            if (p == PropertyPath("layer.spatial"))
                value = v.spatialAsset;
            else if (p == PropertyPath("layer.priority"))
                value = int64_t{v.priority};
            else
                value = v.density;
        } else {
            const BiomeAssetValue* v = nullptr;
            for (const auto& l : layers_) {
                auto f = std::find_if(l.assets.begin(), l.assets.end(),
                                      [&](const auto& x) { return x.id.value() == i.item.value(); });
                if (f != l.assets.end()) v = &*f;
            }
            if (p == PropertyPath("asset.ref"))
                value = v->asset;
            else if (p == PropertyPath("asset.weight"))
                value = v->weight;
            else if (p == PropertyPath("asset.scale"))
                value = EditorValue::Array{v->minScale, v->maxScale};
            else
                value = v->randomYaw;
        }
        if (!common)
            common = value;
        else if (*common != value)
            return {PropertyReadState::Mixed, {}, {}};
    }
    return {PropertyReadState::Value, *common, {}};
}
EditorValue BiomeDocumentTarget::contentValue() const {
    EditorValue::Array layers, exclusions;
    for (const auto& v : layers_) layers.push_back(layerValue(v));
    for (const auto& v : exclusions_) exclusions.push_back(v);
    EditorValue::Object schemes;
    for (std::size_t slot = 0; slot < biomeSchemeNames.size(); ++slot)
        schemes[std::string(biomeSchemeNames[slot])] = schemes_[slot] ? schemes_[slot]->format() : std::string{};
    return EditorValue::Object{
        {"layers", std::move(layers)}, {"exclusions", std::move(exclusions)}, {"schemes", std::move(schemes)}};
}
Result<DomainOperation> BiomeDocumentTarget::replacement(EditorValue c, std::string p) const {
    DomainOperation op;
    op.type        = "biome.document.replace.v1";
    op.inverseType = op.type;
    op.target      = TargetId(id_);
    op.payload     = std::move(c);
    op.inverse     = contentValue();
    op.hasInverse  = true;
    if (!p.empty()) op.affectedProperties.push_back(p);
    op.mergeKey = "biome:" + id_ + ":" + (p.empty() ? "structure" : p);
    return eve::editing::applied<DomainOperation>(std::move(op));
}
Result<DomainOperation> BiomeDocumentTarget::makeSet(const SelectionSnapshot& s, const PropertyPath& p,
                                                           const EditorValue& value, PropertySetMode mode) const {
    if (mode == PropertySetMode::Reset) return makeReset(s, p);
    auto d = schema(s).find(p);
    if (!matches(s) || !d || mode != PropertySetMode::Absolute || !validatePropertyValue(*d, value).ok())
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.set"),
                                                     "Biome property edit is invalid");
    if (s.items.front().type == "biome.document") {
        for (std::size_t slot = 0; slot < biomeSchemeNames.size(); ++slot)
            if (p.value() == "schemes." + std::string(biomeSchemeNames[slot]))
                return makeSetScheme(static_cast<BiomeSchemeKind>(slot), *value.getIf<std::string>());
    }
    auto c = *this;
    for (const auto& i : s.items)
        if (i.type == "biome.layer") {
            auto& v = *std::find_if(c.layers_.begin(), c.layers_.end(),
                                    [&](const auto& x) { return x.id.value() == i.item.value(); });
            if (p == PropertyPath("layer.spatial"))
                v.spatialAsset = *value.getIf<std::string>();
            else if (p == PropertyPath("layer.priority"))
                v.priority = static_cast<int>(*value.getIf<int64_t>());
            else
                v.density = static_cast<float>(editing::numericValue(value).expect("validated biome density"));
        } else
            for (auto& l : c.layers_) {
                auto f = std::find_if(l.assets.begin(), l.assets.end(),
                                      [&](const auto& x) { return x.id.value() == i.item.value(); });
                if (f == l.assets.end()) continue;
                if (p == PropertyPath("asset.ref"))
                    f->asset = *value.getIf<std::string>();
                else if (p == PropertyPath("asset.weight"))
                    f->weight = static_cast<float>(editing::numericValue(value).expect("validated biome weight"));
                else if (p == PropertyPath("asset.scale")) {
                    const auto& a = *value.getIf<EditorValue::Array>();
                    f->minScale   = static_cast<float>(editing::numericValue(a[0]).expect("validated biome scale"));
                    f->maxScale   = static_cast<float>(editing::numericValue(a[1]).expect("validated biome scale"));
                } else
                    f->randomYaw = *value.getIf<bool>();
            }
    if (errors(c.validate()))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.invalid"),
                                                     "Biome edit produces invalid rules");
    return replacement(c.contentValue(), p.value());
}
Result<DomainOperation> BiomeDocumentTarget::makeReset(const SelectionSnapshot& s, const PropertyPath& p) const {
    auto d = schema(s).find(p);
    if (!d)
        return eve::editing::failed<DomainOperation>(EditorStatus::Unsupported, RuleId("editor.biome.property"),
                                                     "Unknown Biome property");
    return makeSet(s, p, d->defaultValue, PropertySetMode::Absolute);
}
Result<DomainOperation> BiomeDocumentTarget::makeCreateLayer(const BiomeLayerValue& v) const {
    if (v.id.empty() ||
        std::any_of(layers_.begin(), layers_.end(), [&](const auto& x) { return x.id == v.id || x.name == v.name; }))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.layer-id"),
                                                     "Biome layer ID and name must be unique");
    auto c = *this;
    c.layers_.push_back(v);
    if (errors(c.validate()))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.layer"),
                                                     "Biome layer is invalid");
    return replacement(c.contentValue());
}
Result<DomainOperation> BiomeDocumentTarget::makeDeleteLayer(const ObjectId& id) const {
    if (std::none_of(layers_.begin(), layers_.end(), [&](const auto& v) { return v.id == id; }))
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.biome.layer"),
                                                     "Biome layer does not exist");
    auto c = *this;
    std::erase_if(c.layers_, [&](const auto& v) { return v.id == id; });
    return replacement(c.contentValue());
}
Result<DomainOperation> BiomeDocumentTarget::makeCreateAsset(const ObjectId&        layer,
                                                                   const BiomeAssetValue& v) const {
    auto c = *this;
    auto l = std::find_if(c.layers_.begin(), c.layers_.end(), [&](const auto& x) { return x.id == layer; });
    if (l == c.layers_.end() || v.id.empty())
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.biome.layer"),
                                                     "Biome target layer is missing");
    for (const auto& x : c.layers_)
        for (const auto& a : x.assets)
            if (a.id == v.id)
                return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.asset-id"),
                                                             "Biome asset ID must be globally unique");
    l->assets.push_back(v);
    if (errors(c.validate()))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.asset"),
                                                     "Biome asset is invalid");
    return replacement(c.contentValue());
}
Result<DomainOperation> BiomeDocumentTarget::makeDeleteAsset(const ObjectId& id) const {
    auto c       = *this;
    bool removed = false;
    for (auto& l : c.layers_) {
        const auto before = l.assets.size();
        std::erase_if(l.assets, [&](const auto& v) { return v.id == id; });
        removed |= l.assets.size() != before;
    }
    if (!removed)
        return eve::editing::failed<DomainOperation>(EditorStatus::NotFound, RuleId("editor.biome.asset"),
                                                     "Biome asset does not exist");
    return replacement(c.contentValue());
}
Result<DomainOperation> BiomeDocumentTarget::makeSetExclusions(std::vector<std::string> v) const {
    auto c        = *this;
    c.exclusions_ = std::move(v);
    if (errors(c.validate()))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.exclusions"),
                                                     "Biome exclusions are invalid");
    return replacement(c.contentValue(), "exclusions");
}
Result<DomainOperation> BiomeDocumentTarget::makeSetScheme(BiomeSchemeKind kind, std::string_view uri) const {
    const auto slot = static_cast<std::size_t>(kind);
    if (slot >= schemes_.size() || uri.size() > 4096)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.biome.scheme"),
                                                     "Invalid biome scheme kind or URI length");
    auto candidate = *this;
    if (uri.empty()) {
        candidate.schemes_[slot].reset();
    } else {
        auto parsed = eve::ResourceUri::parse(uri);
        if (!parsed.ok()) return Result<DomainOperation>::failure(parsed.status());
        candidate.schemes_[slot] = std::move(parsed).takeValue();
    }
    return replacement(candidate.contentValue(), "schemes." + std::string(biomeSchemeNames[slot]));
}
std::vector<EditorDiagnostic> BiomeDocumentTarget::validate() const {
    std::vector<EditorDiagnostic> d;
    if (layers_.size() > 256 || exclusions_.size() > 256)
        d.push_back(
            diagnostic("editor.biome.budget", DiagnosticSeverity::Error, "Biome exceeds 256 layers or exclusions"));
    std::set<std::string> ids, names, exclusions;
    for (const auto& e : exclusions_)
        if (e.empty() || !exclusions.insert(e).second)
            d.push_back(diagnostic("editor.biome.exclusion", DiagnosticSeverity::Error,
                                   "Biome exclusions must be non-empty and unique"));
    for (const auto& l : layers_) {
        if (l.id.empty() || l.name.empty() || !ids.insert(l.id.value()).second || !names.insert(l.name).second)
            d.push_back(diagnostic("editor.biome.layer-identity", DiagnosticSeverity::Error,
                                   "Biome layer IDs and names must be unique"));
        if (l.spatialAsset.empty())
            d.push_back(
                diagnostic("editor.biome.spatial", DiagnosticSeverity::Error, "Biome layer requires a spatial asset"));
        if (l.priority < -priorityLimit || l.priority > priorityLimit || !std::isfinite(l.density) || l.density < 0 ||
            l.density > 1)
            d.push_back(diagnostic("editor.biome.layer-range", DiagnosticSeverity::Error,
                                   "Biome layer priority or density is invalid"));
        if (l.assets.empty())
            d.push_back(diagnostic("editor.biome.empty-layer", DiagnosticSeverity::Warning,
                                   "Biome layer has no assets: " + l.name));
        if (l.assets.size() > 4096)
            d.push_back(
                diagnostic("editor.biome.asset-budget", DiagnosticSeverity::Error, "Biome layer exceeds 4096 assets"));
        for (const auto& a : l.assets) {
            if (a.id.empty() || a.asset.empty() || !ids.insert(a.id.value()).second || !std::isfinite(a.weight) ||
                a.weight <= 0 || !std::isfinite(a.minScale) || !std::isfinite(a.maxScale) || a.minScale <= 0 ||
                a.maxScale < a.minScale)
                d.push_back(diagnostic("editor.biome.asset", DiagnosticSeverity::Error,
                                       "Biome asset identity, weight or scale is invalid"));
        }
    }
    if (layers_.empty())
        d.push_back(diagnostic("editor.biome.empty", DiagnosticSeverity::Warning, "Biome has no layers"));
    return d;
}
Result<void> BiomeDocumentTarget::applyDomainOperation(const DomainOperation& op) {
    if (op.target != TargetId(id_) || op.type != "biome.document.replace.v1" ||
        !op.payload.isWithinLimits(8, 200000, 8 * 1024 * 1024))
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.operation"),
                                          "Biome operation is invalid");
    const auto *layers = field(op.payload, "layers"), *exclusions = field(op.payload, "exclusions");
    const auto* la = layers ? layers->getIf<EditorValue::Array>() : nullptr;
    const auto* ea = exclusions ? exclusions->getIf<EditorValue::Array>() : nullptr;
    if (!la || !ea || la->size() > 256 || ea->size() > 256)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.payload"),
                                          "Biome payload exceeds limits");
    BiomeDocumentTarget c(id_);
    if (const auto* schemes = field(op.payload, "schemes")) {
        const auto* entries = schemes->getIf<EditorValue::Object>();
        if (!entries || entries->size() != biomeSchemeNames.size())
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.schemes"),
                                              "Biome schemes require exactly the six known domain slots");
        for (std::size_t slot = 0; slot < biomeSchemeNames.size(); ++slot) {
            const auto  it  = entries->find(std::string(biomeSchemeNames[slot]));
            const auto* uri = it == entries->end() ? nullptr : it->second.getIf<std::string>();
            if (!uri || uri->size() > 4096)
                return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.scheme"),
                                                  "Biome scheme must be a bounded URI string");
            if (!uri->empty()) {
                auto parsed = eve::ResourceUri::parse(*uri);
                if (!parsed.ok()) return Result<void>::failure(parsed.status());
                c.schemes_[slot] = std::move(parsed).takeValue();
            }
        }
    }
    for (const auto& v : *la) {
        auto parsed = parseLayer(v);
        if (!parsed.ok())
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.layer"),
                                              "Biome layer cannot be parsed");
        c.layers_.push_back(std::move(parsed.value()));
    }
    for (const auto& v : *ea) {
        const auto* s = v.getIf<std::string>();
        if (!s)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.exclusion"),
                                              "Biome exclusion is invalid");
        c.exclusions_.push_back(*s);
    }
    if (errors(c.validate()))
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.invalid"),
                                          "Biome document validation failed");
    layers_     = std::move(c.layers_);
    exclusions_ = std::move(c.exclusions_);
    schemes_    = std::move(c.schemes_);
    bumpRevision();
    widenDirty(0, 0);
    return eve::editing::applied<void>();
}
std::unique_ptr<IDomainOperationTarget> BiomeDocumentTarget::cloneDomainState() const {
    return std::make_unique<BiomeDocumentTarget>(*this);
}
Result<void> BiomeDocumentTarget::commitDomainState(std::unique_ptr<IDomainOperationTarget> c) {
    auto* t = dynamic_cast<BiomeDocumentTarget*>(c.get());
    if (!t || t->id_ != id_)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.biome.candidate"),
                                          "Biome candidate mismatch");
    *this = std::move(*t);
    return eve::editing::applied<void>();
}
EditorValue BiomeDocumentTarget::snapshotValue() const {
    return EditorValue::Object{
        {"schema", "eve.biome.rules"}, {"schemaVersion", int64_t{2}}, {"content", contentValue()}};
}
Result<void> BiomeDocumentTarget::loadSnapshot(const EditorValue& s) {
    const auto *v = field(s, "schemaVersion"), *content = field(s, "content");
    const auto* version = v ? v->getIf<int64_t>() : nullptr;
    if (!version || (*version != 1 && *version != 2) || !content)
        return eve::editing::failed<void>(EditorStatus::Unsupported, RuleId("editor.biome.snapshot"),
                                          "Unsupported Biome snapshot");
    const auto* root = s.getIf<EditorValue::Object>();
    const auto* body = content->getIf<EditorValue::Object>();
    if (*version == 2) {
        const auto* schema = field(s, "schema");
        const auto* name   = schema ? schema->getIf<std::string>() : nullptr;
        if (!name || *name != "eve.biome.rules" || root->size() != 3 || !body || body->size() != 3 ||
            !field(*content, "schemes"))
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.snapshot-fields"),
                                              "Biome v2 requires schema, layers, exclusions and schemes only");
    } else if (!body || body->size() != 2 || field(*content, "schemes")) {
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.biome.migration"),
                                          "Biome v1 migration accepts only layers and exclusions");
    }
    DomainOperation op;
    op.target   = TargetId(id_);
    op.type     = "biome.document.replace.v1";
    op.payload  = *content;
    auto result = applyDomainOperation(op);
    if (result.ok()) clearDirtyRegion();
    return result;
}
}  // namespace eve::biome_editing
