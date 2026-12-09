#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/registry.hpp"

namespace world {

// A stat of a character that passive skills can change. The systems that own each stat
// read it through modified() / attribute_of() once a skill needs it.
enum class Attribute {
    MaxHealth,
    MoveSpeed,
    BuildRate,
    Accuracy,
    Damage,
};
inline constexpr Attribute LastAttribute = Attribute::Damage;

// How a modifier changes its attribute: Flat adds `value` to the base, Percent scales the
// result by (1 + value) (0.1 = +10%).
enum class ModifierKind { Flat, Percent };

struct AttributeModifier {
    Attribute attribute = Attribute::MaxHealth;
    ModifierKind kind = ModifierKind::Flat;
    float value = 0.0f;
};

// An always-on skill: a name (its identity, unique on one character) and the attribute
// modifiers it grants.
struct PassiveSkill {
    std::string name;
    std::vector<AttributeModifier> modifiers;
};

// The passive skills a character holds (the player and every unit, see spawn_character()).
// Only the augments among them are saved (AugmentsCodec, restored from augments.hpp).
class PassiveSkills {
public:
    // Adds the skill; false (and nothing changes) when one with its name is already held.
    bool add(PassiveSkill skill);
    // Removes the skill with this name; false when it was not held.
    bool remove(std::string_view name);
    bool has(std::string_view name) const;
    const std::vector<PassiveSkill>& skills() const { return skills_; }

private:
    std::vector<PassiveSkill> skills_;
};

// `base` changed by every modifier of `attribute` the skills grant: (base + flats) x
// (1 + percents), never below 0.
float modified(const PassiveSkills& skills, Attribute attribute, float base);

// modified() with the entity's PassiveSkills; `base` for an entity without any.
float attribute_of(const core::Registry& registry, core::EntityId entity, Attribute attribute,
                   float base);

} // namespace world
