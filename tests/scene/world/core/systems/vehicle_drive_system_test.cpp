#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/systems/vehicle_drive_system.hpp"
#include "support/fake_drive.hpp"

namespace {

// A vehicle whose Mover asks for world +x (where its units want to go).
core::EntityId spawn_vehicle(core::Registry& registry) {
    const core::EntityId id = registry.create("tank");
    registry.add(id, world::Vehicle{2, {}, {}});
    registry.add(id, world::Mover{10.0f, {1.0f, 0.0f}});
    registry.add(id, world::DriveControl{});
    registry.add(id, world::Facing{});
    return id;
}

core::EntityId seat(core::Registry& registry, core::EntityId vehicle, bool player) {
    const core::EntityId id = registry.create("crew");
    if (player) {
        registry.add(id, world::PlayerControlled{});
    }
    registry.add(id, world::Passenger{vehicle});
    registry.get<world::Vehicle>(vehicle)->passengers.push_back(id);
    return id;
}

} // namespace

TEST(VehicleDriveSystem, AnEmptyVehicleIsSteppedWithNoControl) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    FakeDrive& drive = add_fake_drive(registry, tank);

    // When
    system.update(0.25f);

    // Then
    ASSERT_EQ(drive.steps.size(), 1u);
    EXPECT_FLOAT_EQ(drive.steps[0].throttle, 0.0f);
    EXPECT_FLOAT_EQ(drive.steps[0].steer, 0.0f);
}

TEST(VehicleDriveSystem, AUnitCrewLetsTheDriveSteerTowardsTheWayItIsOrdered) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    FakeDrive& drive = add_fake_drive(registry, tank);
    seat(registry, tank, false);

    // When
    system.update(0.25f);

    // Then: asked towards the Mover direction, stepped with its answer
    ASSERT_TRUE(drive.asked_towards);
    EXPECT_FLOAT_EQ(drive.asked_towards->x, 1.0f);
    ASSERT_EQ(drive.steps.size(), 1u);
    EXPECT_FLOAT_EQ(drive.steps[0].throttle, drive.towards.throttle);
    EXPECT_FLOAT_EQ(drive.steps[0].steer, drive.towards.steer);
}

TEST(VehicleDriveSystem, ThePlayerDriverUsesTheirControlNotTheDirection) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    FakeDrive& drive = add_fake_drive(registry, tank);
    seat(registry, tank, true);
    *registry.get<world::DriveControl>(tank) = {-1.0f, 0.5f};

    // When
    system.update(0.25f);

    // Then
    EXPECT_FALSE(drive.asked_towards);
    ASSERT_EQ(drive.steps.size(), 1u);
    EXPECT_FLOAT_EQ(drive.steps[0].throttle, -1.0f);
    EXPECT_FLOAT_EQ(drive.steps[0].steer, 0.5f);
}

TEST(VehicleDriveSystem, TheVehicleFacesWhereItsDrivePoints) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    FakeDrive& drive = add_fake_drive(registry, tank);
    drive.facing = {0.0f, 1.0f};

    // When
    system.update(0.01f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::Facing>(tank)->degrees, world::facing_of({0.0f, 1.0f}));
}

TEST(VehicleDriveSystem, AVehicleOnTheMoveIsMovingAndIdleOnceStopped) {
    // Given: rolling
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    registry.add(tank, world::Character{});
    FakeDrive& drive = add_fake_drive(registry, tank);
    drive.moving = {3.0f, 0.0f};

    // When
    system.update(0.25f);
    const world::CharacterState rolling = registry.get<world::Character>(tank)->state;
    drive.moving = {};
    system.update(0.25f);

    // Then: its sheet plays "drive" while it rolls, "idle" once parked
    EXPECT_EQ(rolling, world::CharacterState::Moving);
    EXPECT_EQ(registry.get<world::Character>(tank)->state, world::CharacterState::Idle);
}

TEST(VehicleDriveSystemFuel, AnEmptyTankGivesNoControlToAPlayerOrAUnitDriver) {
    // Given: a crewed vehicle with an empty tank, the player pushing full ahead
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    FakeDrive& drive = add_fake_drive(registry, tank);
    registry.add(tank, world::FuelTank{100, 0.5f});
    registry.get<world::FuelTank>(tank)->tank.remove(world::items::Diesel, 100);
    registry.get<world::DriveControl>(tank)->throttle = 1.0f;
    registry.get<world::DriveControl>(tank)->steer = 1.0f;
    const core::EntityId driver = seat(registry, tank, true);

    // When: the player drives, then a unit does
    system.update(0.25f);
    registry.remove<world::PlayerControlled>(driver);
    system.update(0.25f);

    // Then
    ASSERT_EQ(drive.steps.size(), 2u);
    for (const world::DriveControl& step : drive.steps) {
        EXPECT_FLOAT_EQ(step.throttle, 0.0f);
        EXPECT_FLOAT_EQ(step.steer, 0.0f);
    }
}

TEST(VehicleDriveSystemFuel, TheVehicleDrivesAgainAsSoonAsItHasFuel) {
    // Given: an empty tank
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_vehicle(registry);
    FakeDrive& drive = add_fake_drive(registry, tank);
    registry.add(tank, world::FuelTank{100, 0.5f});
    auto& fuel = *registry.get<world::FuelTank>(tank);
    fuel.tank.remove(world::items::Diesel, 100);
    registry.get<world::DriveControl>(tank)->throttle = 1.0f;
    seat(registry, tank, true);
    system.update(0.25f);

    // When
    fuel.tank.add(world::items::Diesel, 5);
    system.update(0.25f);

    // Then
    ASSERT_EQ(drive.steps.size(), 2u);
    EXPECT_FLOAT_EQ(drive.steps[0].throttle, 0.0f);
    EXPECT_FLOAT_EQ(drive.steps[1].throttle, 1.0f);
}
