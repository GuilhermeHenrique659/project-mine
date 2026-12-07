#pragma once

#include <memory>
#include <vector>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/ai/brain/build_order.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

class AiBrain;
class RegistryAiWorld;

// Plays every AI faction (one per AiCommander), every AiThinkInterval, through the same
// requests the player's screen sends: it refreshes the world and lets the AiBrain (which holds
// every decision, see brain/ai_brain.hpp) think for each. Everything passed must outlive it.
class AiSystem : public System {
public:
    AiSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
             const RouteNetwork& network, std::vector<AiBuildStep> opening = ai_opening(),
             const FogOfWar* fog = nullptr);

    ~AiSystem() override;

    void update(float delta_time) override;

private:
    // The only way the decisions touch the world (see api/ai_world.hpp).
    std::unique_ptr<RegistryAiWorld> world_;
    std::unique_ptr<AiBrain> brain_;
    float since_thought_ = 0.0f;
    float clock_ = 0.0f; // seconds played
};

} // namespace world
