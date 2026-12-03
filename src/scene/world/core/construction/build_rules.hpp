#pragma once

#include "core/registry.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/build_rule.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// The rules that do not depend on where or who pays, for `faction` building it:
// NotBuildable, then the check_unlocked() of each of the construction's rules in order, else
// Ok. The build bar uses it to disable entries.
BuildResult check_unlocked(const core::Registry& registry, const Construction& construction,
                           FactionId faction);

// Every rule but the cost, for `faction` placing `construction` on `tile`, in order:
// check_unlocked(), TileBlocked, EnemyTerritory (a tile claimed by another faction, see
// territory.hpp), the check_site() of each of its rules. Where it could stand
// once paid for (the AI looks for sites with it).
BuildResult can_place(const core::Registry& registry, const Construction& construction,
                      TileCoord tile, const Terrain& terrain, FactionId faction);

// can_place(), then NotEnoughResources when `payer` (null = pays nothing, so only an empty
// cost passes) lacks part of the cost.
BuildResult can_build(const core::Registry& registry, const Construction& construction,
                      TileCoord tile, const Terrain& terrain, FactionId faction,
                      const SolidInventory* payer);

// Applies every rule of can_build() for the payer's faction, with the cost paid from the
// SolidInventory of `payer`;
// when they pass, takes the cost and spawns the building (through the factory, so it is
// saved), labelled with the construction's name and owned by the payer's faction.
BuildResult build(core::Registry& registry, const EntityFactory& factory,
                  const Construction& construction, TileCoord tile, const Terrain& terrain,
                  core::EntityId payer);

} // namespace world
