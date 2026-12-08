#pragma once

#include <vector>

#include "core/entity.hpp"
#include "core/registry.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// How many armed soldiers an AI needs before it sends an attack.
inline constexpr int AiAttackArmySize = 8;

// How many armed soldiers stay home when the rest attack.
inline constexpr int AiHomeGuard = 3;

// How far (in tiles) from its headquarters' centre a soldier may stand without being sent home.
inline constexpr int AiRallyRadius = 14;

// The centre tile of a building's footprint.
TileCoord building_centre(const Building& building);

// The soldiers of `faction` that carry a Weapon and Ammo and sit in no vehicle, by entity id.
std::vector<core::EntityId> armed_soldiers(const core::Registry& registry, FactionId faction);

// Who attacks out of the armed soldiers (by id): all but the `home_guard` lowest ids, or nobody
// below `attack_army` (AiAttackArmySize and AiHomeGuard at the neutral personality).
std::vector<core::EntityId> attack_group(const std::vector<core::EntityId>& armed, int attack_army,
                                         int home_guard);

// The finished building with a TerritoryClaim of another faction nearest `from`, 0 for none.
// With a fog, only buildings `faction` knows of (FogOfWar::knows) count.
core::EntityId nearest_target(const core::Registry& registry, FactionId faction, TileCoord from,
                              const FogOfWar* fog = nullptr);

// `preferred` while it is such a building, else nearest_target().
core::EntityId choose_target(const core::Registry& registry, FactionId faction, TileCoord from,
                             core::EntityId preferred, const FogOfWar* fog = nullptr);

// The finished building of a faction other than `faction` whose territory holds `tile` (the
// one compute_claims() gives it), 0 for none.
core::EntityId blocking_building(const core::Registry& registry, FactionId faction, TileCoord tile);

} // namespace world
