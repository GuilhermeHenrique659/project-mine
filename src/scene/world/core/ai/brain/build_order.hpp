#pragma once

#include <optional>
#include <vector>

#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// One step of an AI's opening: a building, on a kind of ore for a mine.
struct AiBuildStep {
    BuildingType type = BuildingType::Mine;
    std::optional<TileType> ore = std::nullopt;
};

// The fixed opening every AI builds first: an iron mine, a storage, coal, copper and more mines,
// then the first steelworks. A step is done while the faction has as many buildings of its kind
// (on its ore) as the steps up to it ask for, so a lost building is built again. Once it is
// done the build planner (brain/expand.hpp) picks every next building from what the faction lacks.
const std::vector<AiBuildStep>& ai_opening();

} // namespace world
