#include "scene/world/core/ai/ai_system.hpp"

#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/ai/api/registry_ai_world.hpp"
#include "scene/world/core/ai/brain/ai_brain.hpp"

namespace world {

AiSystem::AiSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                   const RouteNetwork& network, std::vector<AiBuildStep> opening,
                   const FogOfWar* fog)
    : world_(std::make_unique<RegistryAiWorld>(registry, bus, terrain, network, fog)),
      brain_(std::make_unique<AiBrain>(*world_, std::move(opening))) {}

AiSystem::~AiSystem() = default;

void AiSystem::update(float delta_time) {
    clock_ += delta_time;
    since_thought_ += delta_time;
    if (since_thought_ < AiThinkInterval) {
        return;
    }
    since_thought_ -= AiThinkInterval;
    world_->refresh();
    for (const FactionId faction : world_->ai_factions()) {
        brain_->think(faction, clock_);
    }
}

} // namespace world
