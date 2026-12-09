#include "scene/world/core/approach.hpp"

#include <algorithm>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/pathfinding/pathfinder.hpp"

namespace world {

namespace {

// The free tiles touching a building's footprint (its first ring), row by row.
std::vector<TileCoord> tiles_around(const Building& building, const BlockedFn& is_blocked) {
    std::vector<TileCoord> tiles;
    const int left = building.tile.x - 1;
    const int top = building.tile.y - 1;
    const int right = building.tile.x + building.size.width;
    const int bottom = building.tile.y + building.size.height;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            const bool border = x == left || x == right || y == top || y == bottom;
            if (border && !is_blocked({x, y})) {
                tiles.push_back({x, y});
            }
        }
    }
    return tiles;
}

int distance_squared(TileCoord a, TileCoord b) {
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

} // namespace

std::optional<std::vector<TileCoord>> path_beside(const core::Registry& registry, const Terrain& terrain,
                                                  WorldPoint from, core::EntityId building) {
    const auto* footprint = registry.get<Building>(building);
    if (footprint == nullptr) {
        return std::nullopt;
    }
    const BlockedFn blocked = [&](TileCoord tile) {
        return building_at(registry, tile) != 0 || terrain.tile_at(tile) == TileType::Water;
    };
    const TileCoord start = tile_containing(from);
    std::vector<TileCoord> goals = tiles_around(*footprint, blocked);
    std::sort(goals.begin(), goals.end(), [start](TileCoord a, TileCoord b) {
        return distance_squared(start, a) < distance_squared(start, b);
    });
    for (const TileCoord goal : goals) {
        if (auto path = find_path(start, goal, blocked)) {
            return path;
        }
    }
    return std::nullopt;
}

} // namespace world
