#pragma once

#include <cstdint>
#include <unordered_map>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Which faction claims each tile. A tile no one claims is held by NoFaction.
class ClaimMap {
public:
    // Claims `tile` for `faction` unless some faction already holds it (first wins).
    void claim(TileCoord tile, FactionId faction);

    FactionId at(TileCoord tile) const;

private:
    std::unordered_map<std::uint64_t, FactionId> tiles_;
};

// The territory every finished building with a TerritoryClaim and a faction holds: the square
// of tiles within its claim radius (Chebyshev) of the tile at the middle of its footprint,
// plus its footprint. Buildings are taken in ascending entity id (ids are never reused, so
// that is the order they were created in): a tile an earlier building claimed stays with its
// faction. A pure function of the registry, so there is no state to save, and a destroyed
// building's tiles are free again (or fall to the next claimant) the next time it is computed.
ClaimMap compute_claims(const core::Registry& registry);

// The faction claiming `tile`, NoFaction when none. On a tracked registry (see
// track_buildings()) the map is cached and rebuilt only after a building, its owner or its
// claim changed; on an untracked one it is computed on every call.
FactionId claimant_at(const core::Registry& registry, TileCoord tile);

// Installs the hooks that invalidate the cached map. Called by track_buildings().
void track_territory(core::Registry& registry);

} // namespace world
