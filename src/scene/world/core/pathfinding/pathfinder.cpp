#include "scene/world/core/pathfinding/pathfinder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <queue>
#include <unordered_map>

namespace world {

namespace {

constexpr float Diagonal = 1.41421356f;

std::uint64_t key_of(TileCoord tile) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(tile.x)) << 32) |
           static_cast<std::uint32_t>(tile.y);
}

// Octile distance: exact on an empty 8-neighbour grid, so A* stays optimal.
float heuristic(TileCoord from, TileCoord to) {
    const int dx = std::abs(from.x - to.x);
    const int dy = std::abs(from.y - to.y);
    return static_cast<float>(std::max(dx, dy)) +
           (Diagonal - 1.0f) * static_cast<float>(std::min(dx, dy));
}

// What the search knows of one tile: its best cost so far and where it came from, whether it
// is done, and whether it can be walked (asked once: -1 = not asked yet).
struct Cell {
    float cost = 0.0f;
    TileCoord parent{};
    bool reached = false;
    bool closed = false;
    std::int8_t walkable = -1;
};

struct Open {
    float priority;
    TileCoord tile;
    bool operator>(const Open& other) const { return priority > other.priority; }
};

using Cells = std::unordered_map<std::uint64_t, Cell>;

std::vector<TileCoord> rebuild(const Cells& cells, TileCoord start, TileCoord goal) {
    std::vector<TileCoord> path{goal};
    TileCoord at = goal;
    while (!(at == start)) {
        at = cells.at(key_of(at)).parent;
        path.push_back(at);
    }
    std::reverse(path.begin(), path.end());
    return path;
}

} // namespace

std::optional<std::vector<TileCoord>> find_path(TileCoord start, TileCoord goal,
                                                const BlockedFn& is_blocked, int max_nodes) {
    Cells cells;
    // Room for a short search (most are) without rehashing; a long one grows as it goes.
    cells.reserve(1024);
    // The cell of a tile, with its walkability asked the first time only.
    const auto cell_of = [&](TileCoord tile) -> Cell& {
        Cell& cell = cells[key_of(tile)];
        if (cell.walkable < 0) {
            cell.walkable = tile == start || tile == goal || !is_blocked(tile) ? 1 : 0;
        }
        return cell;
    };

    std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
    Cell& first = cell_of(start);
    first.reached = true;
    first.parent = start;
    open.push({heuristic(start, goal), start});

    int expanded = 0;
    while (!open.empty()) {
        const TileCoord at = open.top().tile;
        open.pop();
        Cell& current = cells[key_of(at)];
        if (current.closed) {
            continue;
        }
        if (at == goal) {
            return rebuild(cells, start, goal);
        }
        if (++expanded > max_nodes) {
            return std::nullopt;
        }
        current.closed = true;
        const float cost = current.cost;

        for (int dx = -1; dx <= 1; ++dx) {
            for (int dy = -1; dy <= 1; ++dy) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                const TileCoord next{at.x + dx, at.y + dy};
                Cell& neighbour = cell_of(next);
                if (neighbour.walkable == 0 || neighbour.closed) {
                    continue;
                }
                const bool diagonal = dx != 0 && dy != 0;
                if (diagonal && (cell_of({at.x + dx, at.y}).walkable == 0 ||
                                 cell_of({at.x, at.y + dy}).walkable == 0)) {
                    continue;
                }
                const float next_cost = cost + (diagonal ? Diagonal : 1.0f);
                if (neighbour.reached && neighbour.cost <= next_cost) {
                    continue;
                }
                neighbour.reached = true;
                neighbour.cost = next_cost;
                neighbour.parent = at;
                open.push({next_cost + heuristic(next, goal), next});
            }
        }
    }
    return std::nullopt;
}

} // namespace world
