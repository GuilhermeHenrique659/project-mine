#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/items/item.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// An extra condition on a site's origin tile (the kind of ore under a mine); none = any.
using SiteFilter = std::function<bool(TileCoord)>;

// The origin tile nearest `near` (square ring by square ring, out to `radius` tiles) where
// `faction` could place `construction` (can_place(), the cost aside) and that `accept`s;
// none when there is none.
std::optional<TileCoord> nearest_site(const core::Registry& registry, const Terrain& terrain,
                                      const Construction& construction, FactionId faction,
                                      TileCoord near, int radius, const SiteFilter& accept = {});

// Whether workers could walk from the building `from` to `to` the way the RouteNetwork
// paths routes: around water and every other building, within MaxPathSearchNodes.
bool can_walk_to(const core::Registry& registry, const Terrain& terrain, core::EntityId from,
                 TileCoord to);

// Whether `entity` is one the AI of `faction` pays from: its commander or one of its finished
// buildings (ai_payer, AiWorld::lacking_cost).
bool ai_pays_from(const core::Registry& registry, FactionId faction, core::EntityId entity);

// Who pays `cost` for the AI of `faction`: its commander when it holds the whole cost, else
// the first finished building of the faction whose SolidInventory does (a mine full of ore,
// a storage), 0 when none. An AI has no body to carry ore by hand, so it pays from where
// the goods are.
core::EntityId ai_payer(const core::Registry& registry, FactionId faction,
                        const std::vector<ItemStack>& cost);

} // namespace world
