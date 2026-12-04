#include "scene/world/core/ai/brain/build_order.hpp"

namespace world {

const std::vector<AiBuildStep>& ai_opening() {
    static const std::vector<AiBuildStep> opening{
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Storage, std::nullopt},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::CopperOre},
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Mine, TileType::Coal},
        {BuildingType::Mine, TileType::CopperOre}, {BuildingType::Steelworks, std::nullopt},
    };
    return opening;
}

} // namespace world
