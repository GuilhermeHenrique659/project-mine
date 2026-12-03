#include "scene/world/core/ai/brain/build_order.hpp"

#include <algorithm>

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
        // A second barracks lets the army grow (recruit() keeps a share per barracks).
        {BuildingType::Barracks, std::nullopt},
    };
    return order;
}

std::vector<AiBuildStep> personal_build_order(const std::vector<AiBuildStep>& order,
                                              const AiPriorities& priorities) {
    std::vector<AiBuildStep> personal = order;
    if (!priorities.early_barracks) {
        return personal;
    }
    const auto is_type = [](BuildingType type) {
        return [type](const AiBuildStep& step) { return step.type == type; };
    };
    const auto barracks = std::find_if(personal.begin(), personal.end(), is_type(BuildingType::Barracks));
    const auto factory = std::find_if(personal.begin(), personal.end(), is_type(BuildingType::WeaponFactory));
    if (barracks == personal.end() || factory == personal.end() || barracks < factory) {
        return personal;
    }
    std::rotate(factory, barracks, barracks + 1);
    return personal;
}

} // namespace world
