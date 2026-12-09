#pragma once

#include <optional>

#include "core/entity.hpp"
#include "scene/world/core/augments.hpp"

namespace world {

// Marks a unit as a soldier (see spawn_soldier). Only the marker is saved, through the
// soldier archetype; its inventory is saved like any other.
struct Soldier {};

// A building where the player recruits soldiers (SoldierRecruitRequested, see
// RecruitSystem): only once finished and powered.
struct Recruiter {};

// A building soldiers resupply at (the Barracks): its inventory has a section filtered to
// Weapon and one to Ammo, and an ordered soldier takes a weapon and an ammo stack from them
// (see ResupplySystem).
struct Supply {};

// A soldier walking to `supply` to take a weapon and an ammo stack there (see
// ResupplySystem). Not saved.
struct ResupplyOrder {
    core::EntityId supply = 0;
};

// A building that installs augments in units (the Augmentation Facility, see AugmentSystem):
// its inventory has sections filtered to what the augments cost.
struct Augmenter {};

// A unit walking to, or standing at, `facility` to have `augment` installed; without one it
// waits there for the player's choice. `chosen_there` marks an order where the augment is
// chosen at the facility (the player's; the augment panel shows it). `elapsed` counts the
// seconds of the install (see AugmentSystem). Not saved.
struct AugmentOrder {
    core::EntityId facility = 0;
    float elapsed = 0.0f;
    std::optional<Augment> augment;
    bool chosen_there = false;
};

} // namespace world
