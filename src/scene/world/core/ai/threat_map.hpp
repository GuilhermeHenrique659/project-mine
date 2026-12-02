#pragma once

#include <map>
#include <utility>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Side (in tiles) of one cell of the threat map.
inline constexpr int ThreatCellSize = 16;

// Where each faction's military stands, summed over coarse cells: every armed unit of a
// faction on the map (a Shooter with Health and a Position, not riding inside a vehicle) counts its health
// over MaxHealth (a soldier 1, a battle tank 4). Rebuilt from the registry when needed (the
// AI does each time it thinks); nothing in it is saved.
class ThreatMap {
public:
    void rebuild(const core::Registry& registry);

    // The strength of every faction but `faction` whose cell centre lies within `radius`
    // tiles of `tile`.
    float danger_for(FactionId faction, TileCoord tile, int radius) const;

private:
    // (cell x, cell y) -> strength per faction.
    std::map<std::pair<int, int>, std::map<FactionId, float>> cells_;
};

} // namespace world
