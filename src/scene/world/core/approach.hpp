#pragma once

#include <optional>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// A path (A*, around water and buildings) from the tile under `from` to the nearest free tile
// touching the footprint of `building` that can be reached; none when no such tile can be.
// How a unit walks up to a building to use it (resupply, augments).
std::optional<std::vector<TileCoord>> path_beside(const core::Registry& registry, const Terrain& terrain,
                                                  WorldPoint from, core::EntityId building);

} // namespace world
