#pragma once

#include <vector>

#include "core/entity.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Someone asks `shooter` to fire at `target`. The ShootSystem fires when the shooter holds
// a weapon and ammo, is off cooldown and the target is within the weapon's range.
struct ShotRequested {
    core::EntityId shooter = 0;
    core::EntityId target = 0;
};

// The player orders units (the selection) to keep shooting `target` until it is destroyed:
// the ShootSystem gives each an AttackOrder.
struct UnitsAttackRequested {
    std::vector<core::EntityId> units;
    core::EntityId target = 0;
};

// A shot was fired (published by the ShootSystem after the ammo is spent), e.g. for effects.
struct ShotFired {
    core::EntityId shooter = 0;
    core::EntityId target = 0;
    // Whether it hit (damaged the target) or missed.
    bool hit = true;
};

// The player fires its equipped weapon (Loadout) along world `direction` (any length; see
// AimedFireSystem).
struct AimedShotRequested {
    core::EntityId shooter = 0;
    world::WorldPoint direction;
};

// An aimed shot was fired from `from`: one end per pellet, where it hit something or ran out
// of range (for the view to draw).
struct AimedShotFired {
    core::EntityId shooter = 0;
    world::WorldPoint from;
    std::vector<world::WorldPoint> ends;
};

// The player takes `weapon` in hand (Q: shotgun, E: handgun).
struct WeaponEquipRequested {
    core::EntityId entity = 0;
    PlayerWeapon weapon = PlayerWeapon::Handgun;
};

// The player dodges along world `direction` (any length; see DodgeSystem).
struct DodgeRequested {
    core::EntityId entity = 0;
    world::WorldPoint direction;
};

} // namespace world
