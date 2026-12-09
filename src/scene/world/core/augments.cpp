#include "scene/world/core/augments.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "scene/world/core/components/combat.hpp"

namespace world {

namespace {

constexpr std::size_t AugmentCount = static_cast<std::size_t>(LastAugment) + 1;

AugmentSpec spec(Augment augment, std::vector<ItemStack> cost, std::string name, Attribute attribute,
                 ModifierKind kind, float value) {
    return AugmentSpec{augment, std::move(cost), PassiveSkill{std::move(name), {{attribute, kind, value}}}};
}

const std::array<AugmentSpec, AugmentCount>& augment_specs() {
    static const std::array<AugmentSpec, AugmentCount> specs{
        spec(Augment::DermalPlating, {{items::Steel, 30}, {items::Tool, 10}}, "Dermal Plating",
             Attribute::MaxHealth, ModifierKind::Percent, 0.5f),
        spec(Augment::LegActuators, {{items::Steel, 20}, {items::Electronics, 20}}, "Leg Actuators",
             Attribute::MoveSpeed, ModifierKind::Percent, 0.25f),
        spec(Augment::OcularImplant, {{items::Electronics, 30}, {items::Tool, 10}}, "Ocular Implant",
             Attribute::Accuracy, ModifierKind::Flat, 0.15f),
        spec(Augment::ArmServos,
             {{items::Weapon, 1}, {items::Ammo, 50}, {items::Electronics, 20}, {items::Steel, 20}},
             "Arm Servos", Attribute::Damage, ModifierKind::Percent, 0.3f),
    };
    return specs;
}

} // namespace

const AugmentSpec& augment_spec(Augment augment) {
    return augment_specs()[static_cast<std::size_t>(augment)];
}

std::optional<Augment> find_augment(std::string_view name) {
    for (const AugmentSpec& spec : augment_specs()) {
        if (spec.skill.name == name) {
            return spec.augment;
        }
    }
    return std::nullopt;
}

std::optional<Augment> next_augment(const PassiveSkills& skills) {
    for (const AugmentSpec& spec : augment_specs()) {
        if (!skills.has(spec.skill.name)) {
            return spec.augment;
        }
    }
    return std::nullopt;
}

AugmentLevel augment_level(const PassiveSkills& skills) {
    int held = 0;
    for (const AugmentSpec& spec : augment_specs()) {
        held += skills.has(spec.skill.name) ? 1 : 0;
    }
    return static_cast<AugmentLevel>(std::min(held, static_cast<int>(LastAugmentLevel)));
}

const char* to_string(AugmentLevel level) {
    switch (level) {
        case AugmentLevel::Augmented: return "Augmented";
        case AugmentLevel::Enhanced: return "Enhanced";
        case AugmentLevel::Cyborg: return "Cyborg";
        case AugmentLevel::Synthetic: return "Synthetic";
        case AugmentLevel::Human: break;
    }
    return "Human";
}

bool install_augment(core::Registry& registry, core::EntityId unit, Augment augment) {
    auto* skills = registry.get<PassiveSkills>(unit);
    if (skills == nullptr || !skills->add(augment_spec(augment).skill)) {
        return false;
    }
    refresh_max_health(registry, unit);
    return true;
}

void refresh_max_health(core::Registry& registry, core::EntityId unit) {
    auto* health = registry.get<Health>(unit);
    if (health == nullptr) {
        return;
    }
    const int lost = health->max - health->current;
    health->max = static_cast<int>(
        std::lround(attribute_of(registry, unit, Attribute::MaxHealth, static_cast<float>(MaxHealth))));
    health->current = std::max(1, health->max - lost);
}

} // namespace world
