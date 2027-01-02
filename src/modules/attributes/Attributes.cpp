#include "attributes/Attributes.h"

#include "common/SquirrelOwnership.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cmath>
#include <limits>
#include <utility>

namespace eve::attributes {
namespace {

AttributeSet& requireSet(AttributeSet* set) {
    if (set == nullptr) throw Exception("AttributeSet has no native owner");
    return *set;
}

double checkedScriptValue(double value) {
    constexpr double limit = std::numeric_limits<float>::max();
    if (!std::isfinite(value) || value < -limit || value > limit)
        throw Exception("Attribute value is outside the finite script number range");
    return value;
}

const AttributeModifier* scriptModifier(AttributeSet* set, SQInteger index) {
    auto& values = requireSet(set);
    return std::in_range<int>(index) ? values.modifierAt(static_cast<int>(index)) : nullptr;
}

}  // namespace

Module_IMPL(Attributes, new Attributes());

AttributeSet* Attributes::newSet(const std::string& subject) { return new AttributeSet(subject); }

void Attributes::expose(ssq::Table& table) {
    auto cls = table.addClass(name, Attributes::create, false);
    expose(cls);

    auto set = table.addClass<AttributeSet>("AttributeSet", std::function<AttributeSet*()>([]() -> AttributeSet* {
                                                throw Exception("Use Attributes.newSet to create an AttributeSet");
                                            }),
                                            false);
    set.addFunc("getSubject", [](AttributeSet* s) -> std::string { return requireSet(s).subject(); });
    set.addFunc("setBase", [](AttributeSet* s, const std::string& key, float value) -> void {
        requireSet(s).setBase(key, checkedScriptValue(value));
    });
    set.addFunc("modifyBase", [](AttributeSet* s, const std::string& key, float value) -> void {
        auto& values = requireSet(s);
        values.setBase(key, checkedScriptValue(values.getBase(key) + static_cast<double>(value)));
    });
    set.addFunc("has", [](AttributeSet* s, const std::string& key) -> bool { return requireSet(s).has(key); });
    set.addFunc("getBase", [](AttributeSet* s, const std::string& key, float fallback) -> float {
        return static_cast<float>(checkedScriptValue(requireSet(s).getBase(key, fallback)));
    });
    set.addFunc("getFinal", [](AttributeSet* s, const std::string& key, float fallback) -> float {
        return static_cast<float>(checkedScriptValue(requireSet(s).getFinal(key, fallback)));
    });
    set.addFunc("addModifier",
                [](AttributeSet* s, const std::string& id, const std::string& attribute, const std::string& source,
                   const std::string& operation, float value, SQInteger priority) -> bool {
                    auto& values = requireSet(s);
                    return std::in_range<ModifierPriority>(priority) &&
                           values.addModifier(id, attribute, source, operation, value,
                                              static_cast<ModifierPriority>(priority));
                });
    set.addFunc("removeModifier",
                [](AttributeSet* s, const std::string& id) -> bool { return requireSet(s).removeModifier(id).ok(); });
    set.addFunc("removeBySource", [](AttributeSet* s, const std::string& source, const std::string& attribute) -> int {
        auto result = requireSet(s).removeBySource(source, attribute);
        return result.ok() ? result.value() : 0;
    });
    set.addFunc("clearModifiers", [](AttributeSet* s) -> void { requireSet(s).clearModifiers(); });
    set.addFunc("getModifierCount", [](AttributeSet* s) -> int { return requireSet(s).modifierCount(); });
    set.addFunc("getModifierId", [](AttributeSet* s, SQInteger index) -> std::string {
        const auto* m = scriptModifier(s, index);
        return m ? m->id : std::string{};
    });
    set.addFunc("getModifierAttribute", [](AttributeSet* s, SQInteger index) -> std::string {
        const auto* m = scriptModifier(s, index);
        return m ? m->attribute : std::string{};
    });
    set.addFunc("getModifierSource", [](AttributeSet* s, SQInteger index) -> std::string {
        const auto* m = scriptModifier(s, index);
        return m ? m->source : std::string{};
    });
    set.addFunc("getModifierOperation", [](AttributeSet* s, SQInteger index) -> std::string {
        const auto* m = scriptModifier(s, index);
        if (!m) return std::string{};
        if (m->operation == AttributeOperation::Custom) return m->policyId;
        return std::string(attributeOperationName(m->operation));
    });
    set.addFunc("getModifierPriority", [](AttributeSet* s, SQInteger index) -> int {
        const auto* m = scriptModifier(s, index);
        return m ? m->priority : 0;
    });
    set.addFunc("getModifierSequence", [](AttributeSet* s, SQInteger index) -> SQInteger {
        const auto* m = scriptModifier(s, index);
        if (m && !std::in_range<SQInteger>(m->sequence))
            throw Exception("Attribute modifier sequence is outside the script integer range");
        return m ? static_cast<SQInteger>(m->sequence) : SQInteger{0};
    });
}

void Attributes::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Attributes::getName);
    cls.addFunc("newSet", script::makeOwnedSquirrelFactory(cls.getHandle(), &Attributes::newSet));
}

}  // namespace eve::attributes
