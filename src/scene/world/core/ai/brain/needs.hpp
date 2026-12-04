#pragma once

#include <optional>
#include <vector>

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/brain/build_order.hpp"
#include "scene/world/core/ai/brain/priorities.hpp"

namespace world {

// What a faction can lack, for the dynamic build planner (docs/ai-war-plan.md, step f).
enum class AiNeed { Housing, Power, Input, ChainLink, Military, Supply, Storage };

// A building the faction lacks and how much it matters now (higher is more urgent).
struct AiNeedScore {
    AiNeed need = AiNeed::Housing;
    BuildingType type = BuildingType::House;
    // The ore a mine must stand on; none for any other building.
    std::optional<TileType> ore;
    float score = 0.0f;
};

// The building that makes `item` for the planner: a mine on the ore of a raw ore, the Steelworks,
// ElectronicFactory or ToolFactory of steel, electronics or tools; none for any other item.
std::optional<AiBuildStep> ai_producer_of(Item item);

// Every building the faction lacks, highest score first (ties keep the order of AiNeed): only
// positive scores, only types the catalogue builds. A need's base weight (AiTuning) is scaled by
// the personality: military and supply by 0.5 + aggressiveness; power, housing and storage by
// 0.5 + conservativeness. Pure: it only reads the AiWorld.
std::vector<AiNeedScore> ai_needs(const AiWorld& world, FactionId faction, const AiPersonality& personality,
                                  const AiPriorities& priorities);

} // namespace world
