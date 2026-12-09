#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

// A body augment an Augmentation Facility installs in a unit, in this order (see
// next_augment()). Each is held as a PassiveSkill named after it.
enum class Augment { DermalPlating, LegActuators, OcularImplant, ArmServos };
inline constexpr Augment LastAugment = Augment::ArmServos;

// What an augment costs (taken from the facility's stock) and the skill it grants.
struct AugmentSpec {
    Augment augment = Augment::DermalPlating;
    std::vector<ItemStack> cost;
    PassiveSkill skill;
};

// How far a unit has gone from flesh to machine: one level per augment it holds.
enum class AugmentLevel { Human, Augmented, Enhanced, Cyborg, Synthetic };
inline constexpr AugmentLevel LastAugmentLevel = AugmentLevel::Synthetic;

// Seconds a unit stands at the facility while one augment is installed.
inline constexpr float AugmentSeconds = 10.0f;

const AugmentSpec& augment_spec(Augment augment);
// The augment whose skill has this name; none for any other name.
std::optional<Augment> find_augment(std::string_view name);

// The first augment, in order, the skills do not hold yet; none once all are held.
std::optional<Augment> next_augment(const PassiveSkills& skills);
AugmentLevel augment_level(const PassiveSkills& skills);
// Name of a level for the player to read ("Cyborg").
const char* to_string(AugmentLevel level);

// Gives the unit the augment's skill and refreshes the stats stored on it: its Health max
// follows Attribute::MaxHealth (the health gained is added to its current health too).
// False (nothing changes) when it has no PassiveSkills or already holds the augment.
bool install_augment(core::Registry& registry, core::EntityId unit, Augment augment);

// Sets the unit's Health max to MaxHealth after its skills, keeping the health it lost.
void refresh_max_health(core::Registry& registry, core::EntityId unit);

} // namespace world
