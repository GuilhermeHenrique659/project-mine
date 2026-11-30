#include <gtest/gtest.h>

#include <numbers>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/systems/character_move_system.hpp"
#include "scene/world/core/systems/vehicle_move_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

// A tank at `at` pointing along `heading` with both tracks at `speed`, and a Mover that
// asks for world +x (which a vehicle ignores).
core::EntityId spawn_tank(core::Registry& registry, world::WorldPoint at, float heading,
                          float speed) {
    const core::EntityId id = registry.create("tank");
    registry.add(id, world::Character{});
    registry.add(id, world::Position{at});
    registry.add(id, world::Mover{10.0f, {1.0f, 0.0f}});
    world::TrackedDrive drive{{10.0f, 1.0f, 1.0f, 1.0f}};
    drive.heading = heading;
    drive.left = drive.right = speed;
    registry.add(id, drive);
    return id;
}

} // namespace

TEST(VehicleMoveSystem, ATrackedVehicleMovesByItsTrackSpeedAlongItsHeading) {
    // Given: it points along +y at 3 tiles/s
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id =
        spawn_tank(registry, {0.0f, 0.0f}, std::numbers::pi_v<float> / 2.0f, 3.0f);

    // When
    system.update(0.5f);

    // Then
    EXPECT_NEAR(registry.get<world::Position>(id)->point.x, 0.0f, 0.001f);
    EXPECT_NEAR(registry.get<world::Position>(id)->point.y, 1.5f, 0.001f);
}

TEST(VehicleMoveSystem, AStillTrackedVehicleDoesNotMoveEvenWithADirection) {
    // Given
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id = spawn_tank(registry, {0.0f, 0.0f}, 0.0f, 0.0f);

    // When
    system.update(0.5f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::Position>(id)->point.x, 0.0f);
    EXPECT_FLOAT_EQ(registry.get<world::Position>(id)->point.y, 0.0f);
}

TEST(VehicleMoveSystem, DrivingIntoABuildingStopsTheVehicleButKeepsItsTurn) {
    // Given: a building right ahead, the tank rolling at 5 tiles/s while turning
    core::Registry registry;
    const world::Terrain terrain(777);
    world::VehicleMoveSystem system(registry, &terrain);
    const core::EntityId building = registry.create("Mine");
    registry.add(building, world::Building{world::BuildingType::Mine, {1, 0}, {1, 1}});
    const core::EntityId id = spawn_tank(registry, {0.5f, 0.5f}, 0.0f, 0.0f);
    world::TrackedDrive& drive = *registry.get<world::TrackedDrive>(id);
    drive.left = 6.0f;
    drive.right = 4.0f;

    // When
    for (int tick = 0; tick < 10; ++tick) system.update(0.05f);

    // Then: it stops before the building, its common speed gone, the turn kept
    EXPECT_LT(registry.get<world::Position>(id)->point.x, 1.0f);
    EXPECT_FLOAT_EQ(drive.left, 1.0f);
    EXPECT_FLOAT_EQ(drive.right, -1.0f);
}

TEST(CharacterMoveSystem, LeavesAVehicleWithADriveToTheVehicleMoveSystem) {
    // Given
    core::Registry registry;
    event::EventBus bus;
    world::CharacterMoveSystem system(registry, bus);
    const core::EntityId id = spawn_tank(registry, {0.0f, 0.0f}, 0.0f, 3.0f);

    // When
    system.update(0.5f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::Position>(id)->point.x, 0.0f);
}
