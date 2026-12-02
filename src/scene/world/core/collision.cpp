#include "scene/world/core/collision.hpp"

#include "scene/world/core/occupancy.hpp"

namespace world {

namespace {

// Precision of the contact search: 1 / 2^12 of a step.
constexpr int ContactSearchSteps = 12;

bool tile_blocked(const core::Registry& registry, const Terrain& terrain, TileCoord tile,
                  RouteKey passable) {
    if (terrain.tile_at(tile) == TileType::Water) {
        return true;
    }
    const core::EntityId building = building_at(registry, tile);
    return building != 0 && building != passable.from && building != passable.to;
}

} // namespace

bool body_blocked(const core::Registry& registry, const Terrain& terrain, WorldPoint point,
                  float radius, RouteKey passable) {
    // Every tile the square covers, not only its corners: a body wider than a tile
    // (a vehicle) would otherwise pass over a narrow obstacle between them.
    const TileCoord low = tile_containing({point.x - radius, point.y - radius});
    const TileCoord high = tile_containing({point.x + radius, point.y + radius});
    for (int x = low.x; x <= high.x; ++x) {
        for (int y = low.y; y <= high.y; ++y) {
            if (tile_blocked(registry, terrain, TileCoord{x, y}, passable)) {
                return true;
            }
        }
    }
    return false;
}

WorldPoint furthest_free(const core::Registry& registry, const Terrain& terrain, WorldPoint from,
                         WorldPoint step, float radius, RouteKey passable) {
    const auto along = [from, step](float fraction) {
        return WorldPoint{from.x + step.x * fraction, from.y + step.y * fraction};
    };
    if (!body_blocked(registry, terrain, along(1.0f), radius, passable)) {
        return along(1.0f);
    }
    // Binary search for the largest free fraction of the step.
    float free = 0.0f;
    float hit = 1.0f;
    for (int i = 0; i < ContactSearchSteps; ++i) {
        const float middle = (free + hit) / 2.0f;
        if (body_blocked(registry, terrain, along(middle), radius, passable)) {
            hit = middle;
        } else {
            free = middle;
        }
    }
    return along(free);
}

WorldPoint slide(const core::Registry& registry, const Terrain& terrain, WorldPoint from,
                 WorldPoint step, float radius, RouteKey passable) {
    const WorldPoint to{from.x + step.x, from.y + step.y};
    if (!body_blocked(registry, terrain, to, radius, passable) ||
        body_blocked(registry, terrain, from, radius, passable)) {
        return to;
    }
    WorldPoint at = from;
    at.x = furthest_free(registry, terrain, at, {step.x, 0.0f}, radius, passable).x;
    at.y = furthest_free(registry, terrain, at, {0.0f, step.y}, radius, passable).y;
    return at;
}

} // namespace world
