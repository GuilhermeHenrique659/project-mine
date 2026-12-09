#pragma once

#include <vector>

#include "core/entity.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// The player asks to recruit one soldier at a building (a barracks). The RecruitSystem
// spawns it on the building when it is a finished, powered Recruiter; otherwise nothing.
struct SoldierRecruitRequested {
    core::EntityId building = 0;
};

// The player orders units (the selection) to walk to a tile. The MoveOrderSystem gives each
// soldier among them a path to its own tile around `goal` (see formation_tiles).
struct UnitsMoveRequested {
    std::vector<core::EntityId> units;
    TileCoord goal;
};

// Units must walk closer to `goal` without dropping what they are doing (unlike
// UnitsMoveRequested, which cancels attack and resupply orders): the ShootSystem sends it
// for an attacker whose target is out of range. The MoveOrderSystem paths them like a move.
struct UnitsApproachRequested {
    std::vector<core::EntityId> units;
    TileCoord goal;
};

// The player orders units (the selection) to resupply at a Supply building. The
// ResupplySystem walks each soldier among them next to it, where it takes a weapon and an
// ammo stack.
struct UnitsResupplyRequested {
    std::vector<core::EntityId> units;
    core::EntityId supply = 0;
};

// Units (soldiers) are ordered to an Augmentation Facility (an Augmenter) to have their next
// augment installed there (see AugmentSystem). The AI sends it; the player's command comes later.
struct UnitsAugmentRequested {
    std::vector<core::EntityId> units;
    core::EntityId facility = 0;
};

// The player asks to resupply the vehicle they sit in from a supply within reach (the
// vehicle panel's Resupply button). The ResupplySystem refuels it and tops its Ammo up when
// can_resupply_vehicle(); otherwise nothing.
struct VehicleResupplyRequested {
    core::EntityId vehicle = 0;
};

} // namespace world
