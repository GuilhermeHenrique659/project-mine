#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

#include "scene/world/core/vehicle_drive.hpp"

namespace {

world::TrackedDrive tank_drive() {
    // 10 tiles/s at most, +5 tiles/s per second, -20 tiles/s per second, 2 tiles wide.
    return world::TrackedDrive{{10.0f, 5.0f, 20.0f, 2.0f}};
}

void drive_for(world::TrackedDrive& drive, world::DriveControl control, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
        world::step_drive(drive, control, 0.01f);
    }
}

} // namespace

TEST(VehicleDrive, FullThrottleAcceleratesGraduallyInsteadOfInstantly) {
    // Given
    world::TrackedDrive drive = tank_drive();

    // When
    drive_for(drive, {1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(velocity_of(drive).x, 5.0f, 0.01f);
    EXPECT_NEAR(velocity_of(drive).y, 0.0f, 0.01f);
}

TEST(VehicleDrive, SpeedNeverExceedsTheMaximum) {
    // Given
    world::TrackedDrive drive = tank_drive();

    // When
    drive_for(drive, {1.0f, 0.0f}, 10.0f);

    // Then
    EXPECT_NEAR(velocity_of(drive).x, 10.0f, 0.01f);
}

TEST(VehicleDrive, ReleasingTheThrottleBrakesOverTimeInsteadOfStoppingAtOnce) {
    // Given
    world::TrackedDrive drive = tank_drive();
    drive_for(drive, {1.0f, 0.0f}, 10.0f);

    // When
    drive_for(drive, {}, 0.25f);

    // Then: 10 - 20 * 0.25 = 5 tiles/s left
    EXPECT_NEAR(velocity_of(drive).x, 5.0f, 0.01f);
    drive_for(drive, {}, 1.0f);
    EXPECT_NEAR(velocity_of(drive).x, 0.0f, 0.001f);
}

TEST(VehicleDrive, ReverseThrottleDrivesBackwards) {
    // Given
    world::TrackedDrive drive = tank_drive();

    // When
    drive_for(drive, {-1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(velocity_of(drive).x, -5.0f, 0.01f);
}

TEST(VehicleDrive, SteeringAlonePivotsInPlaceWithTracksInOppositeDirections) {
    // Given
    world::TrackedDrive drive = tank_drive();

    // When
    drive_for(drive, {0.0f, 1.0f}, 0.5f);

    // Then
    EXPECT_GT(drive.left, 0.0f);
    EXPECT_LT(drive.right, 0.0f);
    EXPECT_NEAR(velocity_of(drive).x, 0.0f, 0.001f);
    EXPECT_NEAR(velocity_of(drive).y, 0.0f, 0.001f);
    EXPECT_GT(drive.heading, 0.0f);
}

TEST(VehicleDrive, MovesAlongItsHeading) {
    // Given
    world::TrackedDrive drive = tank_drive();
    drive.heading = std::numbers::pi_v<float> / 2.0f;

    // When
    drive_for(drive, {1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(velocity_of(drive).x, 0.0f, 0.01f);
    EXPECT_NEAR(velocity_of(drive).y, 5.0f, 0.01f);
}

TEST(VehicleDrive, ATargetBehindIsTurnedToWithoutThrottle) {
    // Given
    const world::TrackedDrive drive = tank_drive();

    // When
    const world::DriveControl control = control_towards(drive, {-1.0f, 0.1f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 0.0f);
    EXPECT_GT(std::abs(control.steer), 0.0f);
}

TEST(VehicleDrive, ATargetAheadGetsFullThrottleAndNoSteering) {
    // Given
    const world::TrackedDrive drive = tank_drive();

    // When
    const world::DriveControl control = control_towards(drive, {3.0f, 0.0f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 1.0f);
    EXPECT_FLOAT_EQ(control.steer, 0.0f);
}
