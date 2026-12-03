#include "scene/world/core/ai/brain/ai_brain.hpp"

#include <utility>

#include "scene/world/core/ai/brain/expand.hpp"
#include "scene/world/core/ai/brain/exploit.hpp"
#include "scene/world/core/ai/brain/explore.hpp"
#include "scene/world/core/ai/brain/exterminate.hpp"

namespace world {

AiBrain::AiBrain(AiWorld& world, std::vector<AiBuildStep> order, AiPersonality personality)
    : world_(world), order_(std::move(order)), personality_(personality) {}

void AiBrain::think(FactionId faction, float clock) {
    const std::optional<TileCoord> home = world_.home_of(faction);
    if (!home) {
        return;
    }
    AiMemory& memory = memory_[faction];
    explore(world_, faction);
    use_workforce(world_, faction);
    expand(world_, memory, order_, personality_, faction, clock);
    recruit(world_, faction);
    exterminate(world_, memory, faction, *home);
}

} // namespace world
