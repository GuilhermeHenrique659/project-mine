#pragma once

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Where a new game parks its Battle Tank: beside the player, within BoardReach.
inline constexpr WorldPoint StartingTankPosition{1.5f, 0.5f};

// The first PlayerControlled entity, 0 when there is none (ids start at 1).
core::EntityId find_player(const core::Registry& registry);

// Sets up the player of a new game: a "character" labelled "Player" at the world origin
// with PlayerControlled and the starting items (StartingIronOre, StartingWeapons,
// StartingAmmo), and a Battle Tank parked at StartingTankPosition, both of `faction`.
// Returns the player.
core::EntityId spawn_new_player(core::Registry& registry, const EntityFactory& factory,
                                FactionId faction);

} // namespace world
