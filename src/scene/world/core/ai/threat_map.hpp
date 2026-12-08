#pragma once

#include <map>
#include <utility>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Side (in tiles) of one cell of the threat map: a cell is a fog-of-war chunk, so a faction
// sees the units of a cell exactly when it sees its chunk.
inline constexpr int ThreatCellSize = ChunkSize;

// Where each faction's military stands, summed over coarse cells: every armed unit of a
// faction on the map (a Shooter with Health and a Position, not riding inside a vehicle) counts its health
// over MaxHealth (a soldier 1, a battle tank 4). Rebuilt from the registry when needed (the
// AI does each time it thinks); nothing in it is saved.
class ThreatMap {
public:
    // With a fog, danger_for() counts only the units the asking faction sees (FogOfWar::sees);
    // without one, every unit. The fog must outlive the map.
    void rebuild(const core::Registry& registry, const FogOfWar* fog = nullptr);

    // The strength of every faction but `faction` whose cell centre lies within `radius`
    // tiles of `tile` (with a fog, in the cells whose chunk `faction` sees only).
    float danger_for(FactionId faction, TileCoord tile, int radius) const;

private:
    // (cell x, cell y) -> strength per faction.
    std::map<std::pair<int, int>, std::map<FactionId, float>> cells_;
    const FogOfWar* fog_ = nullptr; // not owned
};

} // namespace world
