#pragma once

#include <optional>
#include <vector>

#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// One step of an AI's build order: a building, on a kind of ore for a mine.
struct AiBuildStep {
    BuildingType type = BuildingType::Mine;
    std::optional<TileType> ore = std::nullopt;
};

// The order an AI builds its base in: an iron mine, a storage, then coal, copper and more
// iron mines, then the chain that arms soldiers: steelworks, electronic, tool, weapon and
// ammo factories and a barracks, with a second steelworks, three more iron mines and two more
// coal mines along the way. A step is done while the faction has as many buildings of its kind (on its ore)
// as the steps up to it ask for, so a lost building is built again.
const std::vector<AiBuildStep>& ai_build_order();

} // namespace world
