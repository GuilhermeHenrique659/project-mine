#pragma once

#include <optional>
#include <vector>

#include "core/entity.hpp"
#include "core/registry.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// How close (tiles) a pellet must pass to a character's position to hit it; a vehicle is
// hit within its Vehicle::body_radius when that is larger.
inline constexpr float ShotHitRadius = 0.35f;

// Where one pellet of an aimed shot ends: on what it hit (`target`), or at the weapon's
// range when it hit nothing (`target` 0).
struct Pellet {
    WorldPoint end;
    core::EntityId target = 0;
};

// The pellets `shooter` fires with `weapon` along world `direction` (any length): weapon.pellets
// straight lines from its position, spread evenly over the weapon's cone. Each stops at the
// first thing it meets that can be hit: a building covering the tile it crosses, or a
// character it passes within ShotHitRadius of, or vehicle within its body_radius. Passed through: the shooter,
// passengers, dodging bodies (see Dodger) and everything of the shooter's own faction except
// a TrainingTarget. Empty when the shooter has no position or the direction is zero. Used
// both to fire (AimedFireSystem) and to show the aim.
// The aimed weapon `shooter` fires: the player weapon in its Loadout, else its vehicle's
// MountedWeapon as one straight pellet (the tank's cannon), with that weapon's range, damage
// and cooldown. Empty for anything else, and for a mounted weapon with a blast radius (the
// artillery lobs its shells onto a tile instead).
std::optional<AimedWeaponStats> aimed_weapon_of(const core::Registry& registry,
                                                core::EntityId shooter);

// Where a shell of `shooter`'s blast weapon (its weapon_of() with a blast_radius: the
// artillery) would land when aimed at `aim`, for the view to show: `centre` is the target
// on the aimed tile (shootable_at(), as WorldModel::shoot_at() picks it) or, with none, the
// aim itself; `fires` says whether a shot would go: there is a target, between the weapon's
// min_range and range of the shooter; `caught` is everything its blast would damage there
// (in_blast()), friend or foe.
struct BlastPreview {
    WorldPoint centre;
    float radius = 0.0f;
    bool fires = false;
    std::vector<core::EntityId> caught;
};

// The landing of `shooter`'s blast weapon aimed at `aim`; empty when its weapon has no blast.
std::optional<BlastPreview> blast_preview(const core::Registry& registry, core::EntityId shooter,
                                          WorldPoint aim);

// What a blast of `radius` tiles at `impact` damages: every entity with Health whose
// Position is within it, except `shooter` and passengers. In entity order.
std::vector<core::EntityId> in_blast(const core::Registry& registry, WorldPoint impact,
                                     float radius, core::EntityId shooter);

std::vector<Pellet> trace_pellets(const core::Registry& registry, core::EntityId shooter,
                                  WorldPoint direction, const AimedWeaponStats& weapon);

} // namespace world
