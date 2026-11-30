#include <gtest/gtest.h>

#include <numbers>

#include "core/registry.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/systems/vehicle_drive_system.hpp"

namespace {

// A tank pointing along world +x: 10 tiles/s at most, +5/s gained, -20/s lost per second.
core::EntityId spawn_tank(core::Registry& registry) {
    const core::EntityId id = registry.create("tank");
    registry.add(id, world::Vehicle{2, {}});
    registry.add(id, world::Mover{10.0f, {}});
    registry.add(id, world::DriveControl{});
    registry.add(id, world::Facing{});
    registry.add(id, world::TrackedDrive{{10.0f, 5.0f, 20.0f, 2.0f}});
    return id;
}

core::EntityId seat(core::Registry& registry, core::EntityId tank, bool player) {
    const core::EntityId id = registry.create("crew");
    if (player) {
        registry.add(id, world::PlayerControlled{});
    }
    registry.add(id, world::Passenger{tank});
    registry.get<world::Vehicle>(tank)->passengers.push_back(id);
    return id;
}

} // namespace

TEST(VehicleDriveSystem, AnEmptyVehicleBrakesEvenWithADirection) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_tank(registry);
    registry.get<world::TrackedDrive>(tank)->left = 10.0f;
    registry.get<world::TrackedDrive>(tank)->right = 10.0f;
    registry.get<world::Mover>(tank)->direction = {1.0f, 0.0f};

    // When
    system.update(0.25f);

    // Then: still rolling at 10 - 20 * 0.25
    EXPECT_NEAR(registry.get<world::TrackedDrive>(tank)->left, 5.0f, 0.001f);
    EXPECT_NEAR(registry.get<world::TrackedDrive>(tank)->right, 5.0f, 0.001f);
}

TEST(VehicleDriveSystem, AUnitDriverAcceleratesTowardsTheDirectionAhead) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_tank(registry);
    seat(registry, tank, false);
    registry.get<world::Mover>(tank)->direction = {4.0f, 0.0f};

    // When
    system.update(0.5f);

    // Then
    EXPECT_NEAR(registry.get<world::TrackedDrive>(tank)->left, 2.5f, 0.001f);
    EXPECT_NEAR(registry.get<world::TrackedDrive>(tank)->right, 2.5f, 0.001f);
}

TEST(VehicleDriveSystem, ThePlayerDriverUsesTheirControlNotTheDirection) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_tank(registry);
    seat(registry, tank, true);
    registry.get<world::Mover>(tank)->direction = {4.0f, 0.0f};
    *registry.get<world::DriveControl>(tank) = {-1.0f, 0.0f};

    // When
    system.update(0.5f);

    // Then
    EXPECT_NEAR(registry.get<world::TrackedDrive>(tank)->left, -2.5f, 0.001f);
}

TEST(VehicleDriveSystem, TheVehicleFacesItsHeading) {
    // Given
    core::Registry registry;
    world::VehicleDriveSystem system(registry);
    const core::EntityId tank = spawn_tank(registry);
    registry.get<world::TrackedDrive>(tank)->heading = std::numbers::pi_v<float> / 2.0f;

    // When
    system.update(0.01f);

    // Then
    EXPECT_FLOAT_EQ(registry.get<world::Facing>(tank)->degrees, world::facing_of({0.0f, 1.0f}));
}
