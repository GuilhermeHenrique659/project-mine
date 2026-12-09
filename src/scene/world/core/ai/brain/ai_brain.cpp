#include "scene/world/core/ai/brain/ai_brain.hpp"

#include <utility>

#include "scene/world/core/ai/ai_tuning.hpp"

#include "scene/world/core/ai/brain/expand.hpp"
#include "scene/world/core/ai/brain/exploit.hpp"
#include "scene/world/core/ai/brain/explore.hpp"
#include "scene/world/core/ai/brain/exterminate.hpp"

namespace world {

namespace {

// The personality a site is chosen with: the danger aversion of the priorities, and a reach that
// grows with the mines the faction already has.
AiPersonality site_personality(AiPersonality personality, const AiPriorities& priorities, int mines) {
    personality.danger_aversion = priorities.danger_aversion;
    personality.distance_scale *= 1.0f + static_cast<float>(mines) / static_cast<float>(AiMinesPerReach);
    return personality;
}

} // namespace

AiBrain::AiBrain(AiWorld& world, std::vector<AiBuildStep> opening)
    : world_(world), opening_(std::move(opening)) {}

int AiBrain::mines_of(FactionId faction) const {
    int mines = 0;
    for (const TileType ore : {TileType::IronOre, TileType::Coal, TileType::CopperOre}) {
        mines += world_.built_count(faction, BuildingType::Mine, ore);
    }
    return mines;
}

void AiBrain::think(FactionId faction, float clock) {
    const std::optional<TileCoord> home = world_.home_of(faction);
    if (!home) {
        return;
    }
    AiMemory& memory = memory_[faction];
    explore(world_, memory, faction, *home, clock);
    use_workforce(world_, faction);
    const AiPersonality personality = world_.personality(faction);
    const AiPriorities priorities = ai_priorities(personality);
    expand(world_, memory, opening_, personality, priorities, site_personality(personality, priorities, mines_of(faction)),
           faction, clock);
    recruit(world_, faction, priorities.army_per_barracks);
    exterminate(world_, memory, priorities, faction, *home);
    // After the attack orders: only the soldiers left at home go under the knife.
    augment(world_, faction);
}

} // namespace world
