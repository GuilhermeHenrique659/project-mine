#pragma once

namespace world {

// A finished building with this claims the square of tiles within `radius` tiles of its
// footprint's centre tile (and its own footprint) for its owner's faction; see territory.hpp.
// A building without one claims nothing. Not saved: it comes from the catalog entry.
struct TerritoryClaim {
    int radius = 0;
};

} // namespace world
