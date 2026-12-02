#include "scene/world/core/spawn.hpp"

#include <set>
#include <utility>

#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/unit.hpp"
#include "scene/world/core/occupancy.hpp"

namespace world {

namespace {

// The tiles a unit stands on, collected once per search: a building bringing out many units
// at once (a headquarters' workers) would otherwise rescan every entity for every tile tried.
std::set<std::pair<int, int>> unit_tiles(const core::Registry& registry) {
    std::set<std::pair<int, int>> tiles;
    for (const core::Entity& entity : registry.entities()) {
        const Position* position = registry.get<Position>(entity.id);
        if (position != nullptr && registry.has<Unit>(entity.id)) {
            const TileCoord tile = tile_containing(position->point);
            tiles.insert({tile.x, tile.y});
        }
    }
    return tiles;
}

} // namespace

std::optional<TileCoord> spawn_tile(const core::Registry& registry, const Terrain& terrain,
                                    const Building& building, float clearance) {
    const std::set<std::pair<int, int>> units = unit_tiles(registry);
    const auto is_free = [&](TileCoord tile) {
        return building_at(registry, tile) == 0 && terrain.tile_at(tile) != TileType::Water &&
               !units.contains({tile.x, tile.y}) &&
               !body_blocked(registry, terrain, centre_of(tile), clearance);
    };
    // Rings around the footprint, nearest first; each ring only adds its border tiles.
    const int left = building.tile.x;
    const int top = building.tile.y;
    const int right = left + building.size.width - 1;
    const int bottom = top + building.size.height - 1;
    for (int ring = 1; ring <= MaxSpawnRing; ++ring) {
        for (int y = top - ring; y <= bottom + ring; ++y) {
            for (int x = left - ring; x <= right + ring; ++x) {
                const bool border = x == left - ring || x == right + ring || y == top - ring ||
                                    y == bottom + ring;
                if (border && is_free({x, y})) {
                    return TileCoord{x, y};
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace world
