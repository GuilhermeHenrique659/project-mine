#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/player_steering.hpp"
#include "scene/world/core/systems/player_steer_system.hpp"

namespace {

// Screen up: towards the top of the screen.
constexpr world::ScreenPoint ScreenUp{0.0f, -1.0f};

core::EntityId spawn_player(core::Registry& registry) {
    const core::EntityId id = registry.create("player");
    registry.add(id, world::PlayerControlled{});
    registry.add(id, world::Mover{4.0f, {0.0f, 0.0f}});
    return id;
}

world::WorldPoint direction_of(const core::Registry& registry, core::EntityId id) {
    return registry.get<world::Mover>(id)->direction;
}

core::EntityId seat_in_tank(core::Registry& registry, core::EntityId player) {
    const core::EntityId tank = registry.create("tank");
    registry.add(tank, world::Mover{2.0f, {0.0f, 0.0f}});
    registry.add(tank, world::DriveControl{});
    registry.add(tank, world::Vehicle{6, {player}, {}});
    registry.add(player, world::Passenger{tank});
    return tank;
}

} // namespace

TEST(PlayerSteerSystem, SteeringUpWalksTowardsTheTopOfTheScreen) {
    // Given
    core::Registry registry;
    world::PlayerSteering steering{ScreenUp};
    world::PlayerSteerSystem system(registry, steering);
    const core::EntityId id = spawn_player(registry);

    // When
    system.update(0.016f);

    // Then: screen up is world (-1, -1)
    EXPECT_FLOAT_EQ(direction_of(registry, id).x, -1.0f);
    EXPECT_FLOAT_EQ(direction_of(registry, id).y, -1.0f);
}

TEST(PlayerSteerSystem, LettingGoOfTheSteeringStopsThePlayer) {
    // Given
    core::Registry registry;
    world::PlayerSteering steering{ScreenUp, true};
    world::PlayerSteerSystem system(registry, steering);
    const core::EntityId id = spawn_player(registry);
    system.update(0.016f);

    // When
    steering = {};
    system.update(0.016f);

    // Then
    EXPECT_FLOAT_EQ(direction_of(registry, id).x, 0.0f);
    EXPECT_FLOAT_EQ(direction_of(registry, id).y, 0.0f);
    EXPECT_FALSE(registry.get<world::Mover>(id)->running);
}

TEST(PlayerSteerSystem, RunningSteeringMakesThePlayerRun) {
    // Given
    core::Registry registry;
    const world::PlayerSteering steering{ScreenUp, true};
    world::PlayerSteerSystem system(registry, steering);
    const core::EntityId id = spawn_player(registry);

    // When
    system.update(0.016f);

    // Then
    EXPECT_TRUE(registry.get<world::Mover>(id)->running);
}

TEST(PlayerSteerSystem, EntityThatIsNotPlayerControlledIgnoresTheSteering) {
    // Given
    core::Registry registry;
    const world::PlayerSteering steering{ScreenUp};
    world::PlayerSteerSystem system(registry, steering);
    const core::EntityId id = registry.create("cart");
    registry.add(id, world::Mover{4.0f, {0.0f, 0.0f}});

    // When
    system.update(0.016f);

    // Then
    EXPECT_FLOAT_EQ(direction_of(registry, id).x, 0.0f);
    EXPECT_FLOAT_EQ(direction_of(registry, id).y, 0.0f);
}

TEST(PlayerSteerSystem, ThePlayerInsideAVehicleDrivesItInsteadOfWalking) {
    // Given
    core::Registry registry;
    const world::PlayerSteering steering{ScreenUp};
    world::PlayerSteerSystem system(registry, steering);
    const core::EntityId player = spawn_player(registry);
    const core::EntityId tank = seat_in_tank(registry, player);

    // When
    system.update(0.016f);

    // Then: up is full throttle ahead, not a screen direction
    EXPECT_FLOAT_EQ(registry.get<world::DriveControl>(tank)->throttle, 1.0f);
    EXPECT_FLOAT_EQ(registry.get<world::DriveControl>(tank)->steer, 0.0f);
    EXPECT_FLOAT_EQ(direction_of(registry, player).x, 0.0f);
    EXPECT_FLOAT_EQ(direction_of(registry, player).y, 0.0f);
}

TEST(PlayerSteerSystem, LeftAndRightSteerTheVehicleTheyDrive) {
    // Given: screen down-right
    core::Registry registry;
    const world::PlayerSteering steering{{1.0f, 1.0f}};
    world::PlayerSteerSystem system(registry, steering);
    const core::EntityId player = spawn_player(registry);
    const core::EntityId tank = seat_in_tank(registry, player);

    // When
    system.update(0.016f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::DriveControl>(tank)->throttle, -1.0f);
    EXPECT_FLOAT_EQ(registry.get<world::DriveControl>(tank)->steer, 1.0f);
}
