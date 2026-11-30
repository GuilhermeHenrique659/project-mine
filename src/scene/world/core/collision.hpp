#pragma once

#include "core/registry.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Obstacles for a moving body (a character or a vehicle): water and buildings, except the
// two buildings `passable` links (a unit walks into where it works or unloads). The body
// is a square reaching `radius` (tiles) around its point.

// Whether the body at `point` overlaps an obstacle.
bool body_blocked(const core::Registry& registry, const Terrain& terrain, WorldPoint point,
                  float radius, RouteKey passable = {});

// The furthest point from `from` towards `from + step` where the body fits.
WorldPoint furthest_free(const core::Registry& registry, const Terrain& terrain, WorldPoint from,
                         WorldPoint step, float radius, RouteKey passable = {});

// Where a body at `from` ends after trying to move by `step`: the full step when free;
// otherwise each axis goes as far as it can, so it stops touching the obstacle and a
// diagonal step slides along it. A body already overlapping an obstacle (a building placed
// over it) moves freely so it can get out.
WorldPoint slide(const core::Registry& registry, const Terrain& terrain, WorldPoint from,
                 WorldPoint step, float radius, RouteKey passable = {});

} // namespace world
