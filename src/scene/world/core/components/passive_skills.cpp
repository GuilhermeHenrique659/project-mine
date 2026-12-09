#include "scene/world/core/components/passive_skills.hpp"

#include <algorithm>

namespace world {

bool PassiveSkills::add(PassiveSkill skill) {
    if (has(skill.name)) {
        return false;
    }
    skills_.push_back(std::move(skill));
    return true;
}

bool PassiveSkills::remove(std::string_view name) {
    const auto removed = std::erase_if(skills_, [name](const PassiveSkill& skill) { return skill.name == name; });
    return removed > 0;
}

bool PassiveSkills::has(std::string_view name) const {
    return std::ranges::any_of(skills_, [name](const PassiveSkill& skill) { return skill.name == name; });
}

float modified(const PassiveSkills& skills, Attribute attribute, float base) {
    float flat = 0.0f;
    float percent = 0.0f;
    for (const PassiveSkill& skill : skills.skills()) {
        for (const AttributeModifier& modifier : skill.modifiers) {
            if (modifier.attribute != attribute) {
                continue;
            }
            (modifier.kind == ModifierKind::Flat ? flat : percent) += modifier.value;
        }
    }
    return std::max(0.0f, (base + flat) * (1.0f + percent));
}

float attribute_of(const core::Registry& registry, core::EntityId entity, Attribute attribute,
                   float base) {
    const PassiveSkills* skills = registry.get<PassiveSkills>(entity);
    if (skills == nullptr) {
        return base;
    }
    return modified(*skills, attribute, base);
}

} // namespace world
