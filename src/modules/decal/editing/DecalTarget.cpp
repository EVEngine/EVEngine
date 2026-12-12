#include "decal/editing/DecalTarget.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace eve::decal_editing {
namespace {
constexpr double kRuntimeFloatMax = std::numeric_limits<float>::max();
PropertyDescriptor prop(const char*path,PropertyType type,EditorValue value,const char*category,double min=0,double max=0,bool ranged=false,std::vector<std::string> enumItems={}){PropertyDescriptor d;d.path=PropertyPath(path);d.displayNameKey=std::string("editor.decal.")+path;d.category=category;d.type=type;d.flags=PropertyFlag::Runtime;d.defaultValue=std::move(value);if(type==PropertyType::Enum)d.enumItems=enumItems.empty()?std::vector<std::string>{"over","add"}:std::move(enumItems);if(ranged){d.numeric.minimum=min;d.numeric.maximum=max;}return d;}
const EditorValue* field(const EditorValue&v,const std::string&k){const auto*o=v.getIf<EditorValue::Object>();if(!o)return nullptr;auto i=o->find(k);return i==o->end()?nullptr:&i->second;}
bool hasError(const std::vector<EditorDiagnostic>&d){return std::any_of(d.begin(),d.end(),[](const auto&v){return v.severity()==DiagnosticSeverity::Error;});}
EditorDiagnostic diagnostic(const char* rule, DiagnosticSeverity severity, std::string message) {
    return eve::editing::ruleDiagnostic(eve::DiagnosticCode::PreconditionViolation, RuleId(rule), severity,
                                        std::move(message));
}

EditorValue normalizeNumericProperty(PropertyType type, EditorValue value) {
    const auto normalize = [](EditorValue& component) {
        if (const auto* integer = component.getIf<std::int64_t>())
            component = EditorValue(static_cast<double>(*integer));
    };
    if (type == PropertyType::Float) {
        normalize(value);
    } else if (type == PropertyType::Vec3 || type == PropertyType::Vec4) {
        for (auto& component : *value.getIf<EditorValue::Array>()) normalize(component);
    }
    return value;
}
}

PropertySchema DecalDocumentTarget::decalSchema() {
    PropertySchema s;
    s.typeId     = "decal.instance";
    s.properties = {
        prop("transform.position", PropertyType::Vec3, EditorValue::Array{0.0, 0.0, 0.0}, "transform",
             -kRuntimeFloatMax, kRuntimeFloatMax, true),
        prop("transform.normal", PropertyType::Vec3, EditorValue::Array{0.0, 1.0, 0.0}, "transform", -kRuntimeFloatMax,
             kRuntimeFloatMax, true),
        prop("transform.yaw", PropertyType::Float, 0.0, "transform", -kRuntimeFloatMax, kRuntimeFloatMax, true),
        prop("projection.size", PropertyType::Float, 0.5, "projection", 0.0001, 100000, true),
        prop("projection.depth", PropertyType::Float, 0.15, "projection", 0.0001, 100000, true),
        prop("projection.mode", PropertyType::Enum, "planar", "projection", 0, 0, false,
             {"planar", "triplanar", "spherical", "world"}),
        prop("projection.blendSharpness", PropertyType::Float, 4.0, "projection", 0.1, 64, true),
        prop("projection.parallaxScale", PropertyType::Float, 0.0, "projection", 0, 1, true),
        prop("projection.parallaxMinLayers", PropertyType::Float, 8.0, "projection", 1, 64, true),
        prop("projection.parallaxMaxLayers", PropertyType::Float, 24.0, "projection", 1, 64, true),
        prop("projection.edgeFadeWidth", PropertyType::Float, 0.06, "projection", 0, 0.49, true),
        prop("decal.kind", PropertyType::String, "default", "decal"),
 prop("receiver.mask", PropertyType::Int, int64_t{255}, "projection", 0, 255, true),
 prop("decal.sortOrder", PropertyType::Int, int64_t{0}, "decal", std::numeric_limits<int>::min(),
      std::numeric_limits<int>::max(), true),
        prop("texture.albedo", PropertyType::AssetRef, "", "textures"),
        prop("texture.normal", PropertyType::AssetRef, "", "textures"),
        prop("texture.params", PropertyType::AssetRef, "", "textures"),
        prop("texture.uvRect", PropertyType::Vec4, EditorValue::Array{0.0, 0.0, 1.0, 1.0}, "textures"),
        prop("channel.normal", PropertyType::Float, 0.0, "channels", 0, 1, true),
        prop("channel.roughness", PropertyType::Float, 0.0, "channels", -1, 1, true),
        prop("channel.metal", PropertyType::Float, 0.0, "channels", -1, 1, true),
        prop("channel.emissive", PropertyType::Float, 0.0, "channels", 0, 1000, true),
        prop("blend.mode", PropertyType::Enum, "over", "channels", 0, 0, false, {"over", "add"}),
        prop("lifetime.seconds", PropertyType::Float, 0.0, "lifetime", 0, 1000000, true),
        prop("lifetime.fadeIn", PropertyType::Float, 0.0, "lifetime", 0, 1000000, true),
        prop("lifetime.fadeOut", PropertyType::Float, 0.0, "lifetime", 0, 1000000, true)};
    s.properties.push_back(prop("mesh.target", PropertyType::ObjectRef, "", "mesh"));
    for (const char* path : kMeshLodProperties) {
        auto patch = prop(path, PropertyType::AssetRef, "", "mesh");
        patch.assetTypeFilters = {"mesh", "model3d"};
        s.properties.push_back(std::move(patch));
    }
    return s;
}
std::map<std::string,EditorValue> DecalDocumentTarget::defaults(){std::map<std::string,EditorValue>v;for(const auto&p:decalSchema().properties)v.emplace(p.path.value(),p.defaultValue);return v;}
DecalDocumentTarget::DecalDocumentTarget(std::string id):id_(std::move(id)),values_(defaults()){}
TargetDescriptor DecalDocumentTarget::describe() const {
    return {TargetId(id_), "decal", revisionValue(), false, {CapabilityId("eve.editor.target.decal-properties")}};
}
void*DecalDocumentTarget::queryCapability(const CapabilityId&c){return c==CapabilityId("eve.editor.target.decal-properties")?static_cast<IPropertyProvider*>(this):nullptr;}
bool DecalDocumentTarget::matches(const SelectionSnapshot&s)const{return s.items.size()==1&&s.items.front().target==TargetId(id_);}
eve::Result<eve::Revision> DecalDocumentTarget::currentRevision(const SelectionSnapshot& s) const {
    if (!matches(s))
        return eve::Result<eve::Revision>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "Decal selection mismatch", "editor.decal.selection"));
    return eve::Result<eve::Revision>::success(eve::Revision(revisionValue()));
}
PropertySchema DecalDocumentTarget::schema(const SelectionSnapshot&)const{return decalSchema();}
PropertyReadResult DecalDocumentTarget::read(const SelectionSnapshot&s,const PropertyPath&p)const{if(!matches(s))return{};auto i=values_.find(p.value());return i==values_.end()?PropertyReadResult{}:PropertyReadResult{PropertyReadState::Value,i->second,{}};}
const EditorValue*DecalDocumentTarget::value(const std::string&p)const{auto i=values_.find(p);return i==values_.end()?nullptr:&i->second;}
Result<DomainOperation> DecalDocumentTarget::makeSet(const SelectionSnapshot& s, const PropertyPath& p,
                                                     const EditorValue& v, PropertySetMode m) const {
    if (m == PropertySetMode::Reset) return makeReset(s, p);
    auto d = decalSchema().find(p);
    if (!matches(s) || !d || m != PropertySetMode::Absolute)
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.decal.set"),
                                                     "Decal property requires a matching absolute edit");
    auto checked = validatePropertyValue(*d, v);
    if (!checked.ok()) return Result<DomainOperation>::failure(checked.status());
    auto candidate               = *this;
    candidate.values_[p.value()] = normalizeNumericProperty(d->type, v);
    if (hasError(candidate.validate()))
        return eve::editing::failed<DomainOperation>(EditorStatus::Rejected, RuleId("editor.decal.invalid"),
                                                     "Decal property conflicts with projection rules");
    DomainOperation op;
    op.type        = "decal.properties.replace.v1";
    op.inverseType = op.type;
    op.target      = TargetId(id_);
    op.payload =
        EditorValue::Object{{"values", EditorValue::Object(candidate.values_.begin(), candidate.values_.end())}};
    op.inverse    = EditorValue::Object{{"values", EditorValue::Object(values_.begin(), values_.end())}};
    op.hasInverse = true;
    op.affectedProperties.push_back(p.value());
    op.mergeKey = "decal:" + id_ + ":" + p.value();
    return eve::editing::applied<DomainOperation>(std::move(op));
}
Result<DomainOperation>DecalDocumentTarget::makeReset(const SelectionSnapshot&s,const PropertyPath&p)const{auto d=decalSchema().find(p);if(!d)return eve::editing::failed<DomainOperation>(EditorStatus::Unsupported, RuleId("editor.decal.property"), "Unknown decal property");return makeSet(s,p,d->defaultValue,PropertySetMode::Absolute);}
Result<void> DecalDocumentTarget::applyDomainOperation(const DomainOperation& op) {
    if (op.target != TargetId(id_) || op.type != "decal.properties.replace.v1")
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.operation"), "Decal operation mismatch");
    const auto* v = field(op.payload, "values");
    const auto* o = v ? v->getIf<EditorValue::Object>() : nullptr;
    if (!o) return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.payload"), "Decal operation payload is invalid");
    auto candidate = *this;
    candidate.values_.clear();
    const auto schema = decalSchema();
    for (const auto& [k, val] : *o) {
        auto d = schema.find(PropertyPath(k));
        if (!d)
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.unknown"), "Decal payload contains an unknown property");
        if (!validatePropertyValue(*d, val).ok())
            return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.value"), "Decal payload contains an invalid property value");
        candidate.values_[k] = normalizeNumericProperty(d->type, val);
    }
    if (candidate.values_.size() != schema.properties.size() || hasError(candidate.validate()))
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.decal.invalid"), "Decal payload is incomplete or invalid");
    values_ = std::move(candidate.values_);
    bumpRevision();
    widenDirty(0, 0);
    return eve::editing::applied<void>();
}
std::unique_ptr<IDomainOperationTarget>DecalDocumentTarget::cloneDomainState()const{return std::make_unique<DecalDocumentTarget>(*this);}
Result<void>DecalDocumentTarget::commitDomainState(std::unique_ptr<IDomainOperationTarget>candidate){auto*t=dynamic_cast<DecalDocumentTarget*>(candidate.get());if(!t||t->id_!=id_)return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.decal.candidate"), "Decal candidate mismatch");*this=*t;return eve::editing::applied<void>();}
bool DecalDocumentTarget::hasMeshGeometry() const {
    return std::any_of(kMeshLodProperties.begin(), kMeshLodProperties.end(), [&](const char* path) {
        return !value(path)->getIf<std::string>()->empty();
    });
}

std::vector<EditorDiagnostic>DecalDocumentTarget::validate()const{std::vector<EditorDiagnostic>d;
    if (value("mesh.target")->getIf<std::string>()->empty() && hasMeshGeometry())
        d.push_back(diagnostic("editor.decal.mesh-target", DiagnosticSeverity::Error,
                               "A mesh decal requires a target renderable"));
    const auto&normal=*value("transform.normal")->getIf<EditorValue::Array>();double length2=0;for(const auto&v:normal){const auto*n=v.getIf<double>();if(!n||!std::isfinite(*n)){d.push_back(diagnostic("editor.decal.normal",DiagnosticSeverity::Error,"Decal normal must be finite Vec3"));return d;}length2+=*n**n;}if(length2<1e-12)d.push_back(diagnostic("editor.decal.zero-normal",DiagnosticSeverity::Error,"Decal projection normal must be non-zero"));const auto&uv=*value("texture.uvRect")->getIf<EditorValue::Array>();if(uv.size()!=4)d.push_back(diagnostic("editor.decal.uv",DiagnosticSeverity::Error,"Decal UV rect must have four components"));else{double n[4];for(int i=0;i<4;++i){const auto*v=uv[i].getIf<double>();if(!v||!std::isfinite(*v)){d.push_back(diagnostic("editor.decal.uv",DiagnosticSeverity::Error,"Decal UV rect must be finite"));return d;}n[i]=*v;}if(n[0]<0||n[1]<0||n[2]<=0||n[3]<=0||n[0]+n[2]>1||n[1]+n[3]>1)d.push_back(diagnostic("editor.decal.uv-range",DiagnosticSeverity::Error,"Decal UV rect must stay within normalized atlas bounds"));}const auto&blend=*value("blend.mode")->getIf<std::string>();if(blend!="over"&&blend!="add")d.push_back(diagnostic("editor.decal.blend",DiagnosticSeverity::Error,"Decal blend mode must be over or add"));const auto&proj=*value("projection.mode")->getIf<std::string>();if(proj!="planar"&&proj!="triplanar"&&proj!="spherical"&&proj!="world")d.push_back(diagnostic("editor.decal.projection",DiagnosticSeverity::Error,"Decal projection mode must be planar, triplanar, spherical, or world"));const double sharpness=*value("projection.blendSharpness")->getIf<double>();if(!std::isfinite(sharpness)||sharpness<=0.0)d.push_back(diagnostic("editor.decal.sharpness",DiagnosticSeverity::Error,"Decal blend sharpness must be finite and positive"));const double minLayers=*value("projection.parallaxMinLayers")->getIf<double>();const double maxLayers=*value("projection.parallaxMaxLayers")->getIf<double>();if(minLayers>maxLayers)d.push_back(diagnostic("editor.decal.parallax-layers",DiagnosticSeverity::Error,"Decal POM minimum layers must not exceed maximum layers"));if(value("decal.kind")->getIf<std::string>()->empty())d.push_back(diagnostic("editor.decal.kind",DiagnosticSeverity::Error,"Decal kind must not be empty"));if(*value("texture.albedo")->getIf<std::string>()=="")d.push_back(diagnostic("editor.decal.albedo",DiagnosticSeverity::Warning,"Decal has no albedo texture"));if(blend=="add"&&*value("channel.emissive")->getIf<double>()<=0)d.push_back(diagnostic("editor.decal.additive-emissive",DiagnosticSeverity::Warning,"Additive decal has zero emissive strength"));if(*value("lifetime.seconds")->getIf<double>()==0.0&&(*value("lifetime.fadeIn")->getIf<double>()>0.0||*value("lifetime.fadeOut")->getIf<double>()>0.0))d.push_back(diagnostic("editor.decal.persistent-fade",DiagnosticSeverity::Warning,"Persistent decal fade settings have no expiry endpoint"));return d;}
EditorValue DecalDocumentTarget::snapshotValue() const {
    return EditorValue::Object{{"schemaVersion", int64_t{6}}, {"values", EditorValue::Object(values_.begin(), values_.end())}};
}

Result<void> DecalDocumentTarget::loadSnapshot(const EditorValue& snapshot) {
    const auto* versionField = field(snapshot, "schemaVersion");
    const auto* valuesField = field(snapshot, "values");
    const auto* version = versionField ? versionField->getIf<int64_t>() : nullptr;
    const auto* values = valuesField ? valuesField->getIf<EditorValue::Object>() : nullptr;
    if (!version || *version < 1 || *version > 6 || !values)
        return eve::editing::failed<void>(EditorStatus::Unsupported, RuleId("editor.decal.snapshot"),
                                          "Unsupported decal snapshot");

    auto migrated = *values;
    const auto baseline = defaults();
    if (*version < 4) {
        for (const char* key : {"projection.parallaxScale", "projection.parallaxMinLayers",
                                "projection.parallaxMaxLayers", "projection.edgeFadeWidth"})
            migrated.try_emplace(key, baseline.at(key));
    }
    if (*version < 5) {
        for (const char* key : {"receiver.mask", "decal.sortOrder"})
            migrated.try_emplace(key, baseline.at(key));
    }

    if (*version < 6) {
        migrated.try_emplace("mesh.target", baseline.at("mesh.target"));
        for (const char* path : kMeshLodProperties)
            migrated.try_emplace(path, baseline.at(path));
    }

    DomainOperation operation;
    operation.target = TargetId(id_);
    operation.type = "decal.properties.replace.v1";
    operation.payload = EditorValue::Object{{"values", std::move(migrated)}};
    auto result = applyDomainOperation(operation);
    if (result.ok()) clearDirtyRegion();
    return result;
}

}  // namespace eve::decal_editing
