#pragma once

#include <cstddef>

#include "core/entity.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Someone asked to place a building on a tile (the build system checks the rules). The
// cost comes out of the SolidInventory of `payer`, and the building belongs to the
// payer's faction (see Owner): a player places it with their character, an AI with its own.
struct BuildRequested {
    BuildingType type = BuildingType::Headquarters;
    TileCoord tile{};
    core::EntityId payer = 0;
};

// A building was placed on a tile (a construction site or, with no effort, a finished
// building). Anything that depends on where buildings stand (routes) recalculates on it.
struct BuildingPlaced {
    TileCoord tile{};
};

// Published once when a construction site reaches its effort and becomes a finished
// building (a building with no effort is finished at once and publishes nothing).
struct BuildingCompleted {
    core::EntityId entity = 0;
};

// The player sets a building to make its production method `method` (an index into its
// ProductionMethods). The ProductionMethodSystem applies it when the method is available.
struct ProductionMethodRequested {
    core::EntityId building = 0;
    std::size_t method = 0;
};

} // namespace world
