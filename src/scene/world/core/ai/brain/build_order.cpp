#include "scene/world/core/ai/brain/build_order.hpp"

namespace world {

const std::vector<AiBuildStep>& ai_build_order() {
    static const std::vector<AiBuildStep> order{
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Storage, std::nullopt},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::CopperOre},
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Mine, TileType::Coal},
        {BuildingType::Mine, TileType::CopperOre},
        // The chain to arm soldiers: steel, electronics, tools, then weapons, ammo and the
        // barracks they stock (houses and generators come as the guards ask for them). Steel
        // and electronics eat iron ore, steelworks and generators coal: more of both mines.
        {BuildingType::Steelworks, std::nullopt},  {BuildingType::Mine, TileType::IronOre},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::IronOre},
        {BuildingType::ElectronicFactory, std::nullopt},
        {BuildingType::ToolFactory, std::nullopt}, {BuildingType::Steelworks, std::nullopt},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::IronOre},
        {BuildingType::WeaponFactory, std::nullopt}, {BuildingType::AmmoFactory, std::nullopt},
        {BuildingType::Barracks, std::nullopt},
    };
    return order;
}

} // namespace world
