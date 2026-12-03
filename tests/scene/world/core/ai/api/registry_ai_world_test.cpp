#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/ai/api/registry_ai_world.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

TEST(RegistryAiWorld, PersonalityCarriesTheTraitsOfTheFactionsCommander) {
    // Given
    core::Registry registry;
    event::EventBus bus;
    const world::Terrain terrain(7);
    const world::RouteNetwork network{world::default_route_planner()};
    const world::EntityFactory factory = world::make_entity_factory();
    const core::EntityId commander = *factory.spawn(registry, world::AiCommanderArchetype, "AI");
    world::set_owner(registry, commander, world::FactionId{3});
    registry.get<world::AiCommander>(commander)->aggressiveness = 0.2f;
    registry.get<world::AiCommander>(commander)->conservativeness = 0.9f;
    const world::RegistryAiWorld world_view(registry, bus, terrain, network);

    // When
    const world::AiPersonality personality = world_view.personality(world::FactionId{3});

    // Then
    EXPECT_FLOAT_EQ(personality.aggressiveness, 0.2f);
    EXPECT_FLOAT_EQ(personality.conservativeness, 0.9f);
}
