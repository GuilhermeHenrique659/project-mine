#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/systems/character_move_system.hpp"
#include "scene/world/core/systems/vehicle_move_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"
#include "support/fake_drive.hpp"

namespace {

// A vehicle at `at` moving at `velocity`, with a Mover that asks for world +x (which a
// vehicle with a drive ignores).
core::EntityId spawn_vehicle(core::Registry& registry, world::WorldPoint at,
                             world::WorldPoint velocity) {
    const core::EntityId id = registry.create("tank");
    registry.add(id, world::Character{});
    registry.add(id, world::Position{at});
    registry.add(id, world::Mover{10.0f, {1.0f, 0.0f}});
    add_fake_drive(registry, id).moving = velocity;
    return id;
}

FakeDrive& drive_of(core::Registry& registry, core::EntityId id) {
    return static_cast<FakeDrive&>(*registry.get<world::Drive>(id)->strategy);
}

} // namespace

TEST(VehicleMoveSystem, AVehicleMovesByItsDrivesVelocity) {
    // Given
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id = spawn_vehicle(registry, {0.0f, 0.0f}, {0.0f, 3.0f});

    // When
    system.update(0.5f);

    // Then: along +y, not the Mover's +x
    EXPECT_NEAR(registry.get<world::Position>(id)->point.x, 0.0f, 0.001f);
    EXPECT_NEAR(registry.get<world::Position>(id)->point.y, 1.5f, 0.001f);
    EXPECT_EQ(drive_of(registry, id).blocked, 0);
}

TEST(VehicleMoveSystem, AStillVehicleDoesNotMoveEvenWithADirection) {
    // Given
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id = spawn_vehicle(registry, {0.0f, 0.0f}, {0.0f, 0.0f});

    // When
    system.update(0.5f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::Position>(id)->point.x, 0.0f);
    EXPECT_FLOAT_EQ(registry.get<world::Position>(id)->point.y, 0.0f);
}

TEST(VehicleMoveSystem, DrivingIntoABuildingStopsItThereAndTellsTheDrive) {
    // Given: a building right ahead
    core::Registry registry;
    const world::Terrain terrain(777);
    world::VehicleMoveSystem system(registry, &terrain);
    const core::EntityId building = registry.create("Mine");
    registry.add(building, world::Building{world::BuildingType::Mine, {1, 0}, {1, 1}});
    const core::EntityId id = spawn_vehicle(registry, {0.5f, 0.5f}, {5.0f, 0.0f});

    // When
    for (int tick = 0; tick < 10; ++tick) system.update(0.05f);

    // Then
    EXPECT_LT(registry.get<world::Position>(id)->point.x, 1.0f);
    EXPECT_GT(drive_of(registry, id).blocked, 0);
}

TEST(VehicleMoveSystem, ABigVehicleStopsAsFarFromABuildingAsItsBodyReaches) {
    // Given: a vehicle whose body reaches 1 tile, driving at a building 3 tiles ahead
    core::Registry registry;
    const world::Terrain terrain(777);
    world::VehicleMoveSystem system(registry, &terrain);
    const core::EntityId building = registry.create("Mine");
    registry.add(building, world::Building{world::BuildingType::Mine, {3, 0}, {1, 1}});
    const core::EntityId id = spawn_vehicle(registry, {0.5f, 0.5f}, {5.0f, 0.0f});
    registry.add(id, world::Vehicle{2, {}, {}, 1.0f});

    // When
    for (int tick = 0; tick < 20; ++tick) system.update(0.05f);

    // Then: its front stops at the wall, its centre a whole tile short of it
    EXPECT_LE(registry.get<world::Position>(id)->point.x, 2.0f);
    EXPECT_GT(drive_of(registry, id).blocked, 0);
}

TEST(CharacterMoveSystem, LeavesAVehicleWithADriveToTheVehicleMoveSystem) {
    // Given
    core::Registry registry;
    event::EventBus bus;
    world::CharacterMoveSystem system(registry, bus);
    const core::EntityId id = spawn_vehicle(registry, {0.0f, 0.0f}, {3.0f, 0.0f});

    // When
    system.update(0.5f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::Position>(id)->point.x, 0.0f);
}

TEST(VehicleMoveSystemFuel, DrivingBurnsFuelInProportionToTheDistanceTravelled) {
    // Given: a vehicle burning 0.5 per tile, driving 4 tiles in a second
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id = spawn_vehicle(registry, {0.0f, 0.0f}, {0.0f, 4.0f});
    registry.add(id, world::FuelTank{300, 0.5f});

    // When
    system.update(1.0f);

    // Then: 2 fuel burned
    EXPECT_EQ(registry.get<world::FuelTank>(id)->amount(), 298);
}

TEST(VehicleMoveSystemFuel, AParkedVehicleBurnsNothing) {
    // Given
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id = spawn_vehicle(registry, {0.0f, 0.0f}, {0.0f, 0.0f});
    registry.add(id, world::FuelTank{300, 0.5f});

    // When
    system.update(10.0f);

    // Then
    EXPECT_EQ(registry.get<world::FuelTank>(id)->amount(), 300);
}

TEST(VehicleMoveSystemFuel, ASlowVehicleStillBurnsFuelOverManyTicks) {
    // Given: 0.01 tiles per tick at 0.5 per tile: 0.005 fuel a tick
    core::Registry registry;
    world::VehicleMoveSystem system(registry);
    const core::EntityId id = spawn_vehicle(registry, {0.0f, 0.0f}, {0.0f, 0.6f});
    registry.add(id, world::FuelTank{300, 0.5f});

    // When: 300 ticks, 3 tiles in all (1.5 fuel)
    for (int i = 0; i < 300; ++i) {
        system.update(1.0f / 60.0f);
    }

    // Then: one whole unit burned so far, the half stays as the remainder
    EXPECT_EQ(registry.get<world::FuelTank>(id)->amount(), 299);
}
