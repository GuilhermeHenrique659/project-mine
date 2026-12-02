#pragma once

#include <optional>

#include "core/entity.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Hit points a soldier or the player character starts with.
inline constexpr int MaxHealth = 100;

// An entity that can fire the weapon in its inventory (see ShootSystem). `cooldown` is the
// seconds left before it can fire again; `experience` counts the shots it has fired and
// raises its hit chance (see hit_chance). Not saved.
struct Shooter {
    float cooldown = 0.0f;
    int experience = 0;
};

// Hit points of an entity that can be shot; it is destroyed when they reach 0. `max` is its
// own ceiling (a tank has more than a soldier; a building's comes from its catalog entry).
// Saved as "health.current" (see HealthCodec).
struct Health {
    int current = MaxHealth;
    int max = MaxHealth;
};

// A standing order to shoot `target` whenever the shooter can, kept until the target is
// gone, the shooter runs out of ammo or gets a move order (see ShootSystem). Not saved.
struct AttackOrder {
    core::EntityId target = 0;
    // The tile last sent as a UnitsApproachRequested goal: asked again only when the target
    // is on another tile, so an approach that cannot bring it in range is not re-sent each tick.
    std::optional<TileCoord> approach_goal;
    // Whether the shooter walks after a target out of range (a player's or AI's order) or
    // drops the order instead (an enemy it engaged on its own, see GuardSystem).
    bool chase = true;
};

// Marks something to practise shooting on (the Training Target building): shots damage its
// Health as usual, but at 0 it is restored to its max instead of being destroyed.
struct TrainingTarget {};

// Takes no damage at all (the developer tools' god mode, see DevGodModeRequested). Not saved.
struct Invulnerable {};

} // namespace world
