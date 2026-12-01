#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

#include "scene/world/core/drive/wheeled_drive.hpp"

namespace {

// 10 tiles/s ahead, 4 back, +5 / -20 tiles/s per second, axles 2 tiles apart, wheels
// turning 0.5 rad and swinging there almost at once, traction far above what it needs.
constexpr world::WheeledDriveSpec Truck{10.0f, 4.0f, 5.0f, 20.0f, 2.0f, 0.5f, 100.0f, 1000.0f};

// The same truck on slippery tyres: 4 tiles/s of velocity change per second at most.
constexpr world::WheeledDriveSpec SlipperyTruck{10.0f, 4.0f, 5.0f, 20.0f, 2.0f, 0.5f, 100.0f, 4.0f};

// Rolling 10 tiles/s along +x.
constexpr world::WheeledState Cruising{0.0f, 10.0f, 0.0f, {10.0f, 0.0f}};

void drive_for(world::WheeledDrive& drive, world::DriveControl control, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
        drive.step(control, 0.01f);
    }
}

float angle_of(world::WorldPoint vector) { return std::atan2(vector.y, vector.x); }

} // namespace

TEST(WheeledDrive, FullThrottleAcceleratesUpToTheMaximumSpeed) {
    // Given
    world::WheeledDrive drive(Truck);

    // When
    drive_for(drive, {1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(drive.velocity().x, 5.0f, 0.01f);
    drive_for(drive, {1.0f, 0.0f}, 10.0f);
    EXPECT_NEAR(drive.velocity().x, 10.0f, 0.01f);
}

TEST(WheeledDrive, ReverseIsCappedAtTheSlowerReverseSpeed) {
    // Given
    world::WheeledDrive drive(Truck);

    // When
    drive_for(drive, {-1.0f, 0.0f}, 10.0f);

    // Then
    EXPECT_NEAR(drive.velocity().x, -4.0f, 0.01f);
}

TEST(WheeledDrive, ReleasingTheThrottleBrakesToAStop) {
    // Given
    world::WheeledDrive drive(Truck, Cruising);

    // When
    drive_for(drive, {}, 0.25f);

    // Then: 10 - 20 * 0.25 = 5 tiles/s left
    EXPECT_NEAR(drive.velocity().x, 5.0f, 0.01f);
    drive_for(drive, {}, 1.0f);
    EXPECT_NEAR(drive.velocity().x, 0.0f, 0.001f);
}

TEST(WheeledDrive, SteeringWhileStandingStillDoesNotTurnIt) {
    // Given
    world::WheeledDrive drive(Truck);

    // When
    drive_for(drive, {0.0f, 1.0f}, 2.0f);

    // Then
    EXPECT_FLOAT_EQ(drive.state().heading, 0.0f);
    EXPECT_NEAR(drive.state().steer_angle, 0.5f, 0.001f);
}

TEST(WheeledDrive, TurnsAtSpeedTimesTanOfTheSteerOverTheWheelbase) {
    // Given: rolling 5 tiles/s with the wheels already at full lock
    world::WheeledDrive drive(Truck, {0.0f, 5.0f, 0.5f, {5.0f, 0.0f}});

    // When: holding that speed and lock for a second
    drive_for(drive, {0.5f, 1.0f}, 1.0f);

    // Then: 5 * tan(0.5) / 2 radians turned
    EXPECT_NEAR(drive.state().heading, 5.0f * std::tan(0.5f) / 2.0f, 0.01f);
}

TEST(WheeledDrive, TheSameSteeringTurnsItTheOtherWayInReverse) {
    // Given
    world::WheeledDrive ahead(Truck);
    world::WheeledDrive back(Truck);

    // When
    drive_for(ahead, {1.0f, 1.0f}, 1.0f);
    drive_for(back, {-1.0f, 1.0f}, 1.0f);

    // Then
    EXPECT_GT(ahead.state().heading, 0.1f);
    EXPECT_LT(back.state().heading, -0.1f);
}

TEST(WheeledDrive, ASharpTurnAtSpeedOnPoorGripSlidesWide) {
    // Given
    world::WheeledDrive gripping(Truck, Cruising);
    world::WheeledDrive slipping(SlipperyTruck, Cruising);

    // When
    drive_for(gripping, {1.0f, 1.0f}, 0.3f);
    drive_for(slipping, {1.0f, 1.0f}, 0.3f);

    // Then: the gripping truck goes where it points, the slipping one lags behind its body
    EXPECT_NEAR(angle_of(gripping.velocity()), gripping.state().heading, 0.01f);
    EXPECT_LT(angle_of(slipping.velocity()), slipping.state().heading - 0.3f);
}

TEST(WheeledDrive, BlockedItStopsDead) {
    // Given
    world::WheeledDrive drive(Truck, Cruising);

    // When
    drive.on_blocked();
    drive.step({}, 0.01f);

    // Then
    EXPECT_FLOAT_EQ(drive.velocity().x, 0.0f);
    EXPECT_FLOAT_EQ(drive.state().speed, 0.0f);
}

TEST(WheeledDrive, NoDirectionGivesNoControl) {
    // Given
    world::WheeledDrive drive(Truck, Cruising);

    // When
    const world::DriveControl control = drive.control_towards({0.0f, 0.0f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, 0.0f);
}

TEST(WheeledDrive, DrivesStraightAtADirectionAhead) {
    // Given
    world::WheeledDrive drive(Truck);

    // When
    const world::DriveControl control = drive.control_towards({20.0f, 0.0f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 1.0f);
    EXPECT_FLOAT_EQ(control.steer, 0.0f);
}

TEST(WheeledDrive, SteersForwardAlongAnArcToADirectionAtTheSide) {
    // Given: straight ahead points +x; +y is clockwise on screen
    world::WheeledDrive drive(Truck);

    // When
    const world::DriveControl control = drive.control_towards({0.0f, 20.0f});

    // Then
    EXPECT_GT(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, 1.0f);
}

TEST(WheeledDrive, SlowsDownToStopWithinTheDistanceLeft) {
    // Given
    world::WheeledDrive drive(Truck);

    // When
    const world::DriveControl far = drive.control_towards({20.0f, 0.0f});
    const world::DriveControl near = drive.control_towards({0.2f, 0.0f});

    // Then: sqrt(20 * 0.2) = 2 tiles/s of 10
    EXPECT_FLOAT_EQ(far.throttle, 1.0f);
    EXPECT_NEAR(near.throttle, 0.2f, 0.001f);
}

TEST(WheeledDrive, BacksUpSteeringTheOtherWayToADirectionBehind) {
    // Given
    world::WheeledDrive drive(Truck);

    // When: behind it, a little clockwise
    const world::DriveControl control = drive.control_towards({-20.0f, 2.0f});

    // Then: reversing with the wheels turned counter-clockwise swings the nose clockwise
    EXPECT_LT(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, -1.0f);
}

TEST(WheeledDrive, BacksUpToAPointTooCloseAtTheSideForItsTightestTurn) {
    // Given: its tightest turn is a circle of 2 / tan(0.5) = 3.66 tiles centred at (0, 3.66)
    world::WheeledDrive drive(Truck);

    // When: a point ahead at the side but inside that circle
    const world::DriveControl control = drive.control_towards({0.5f, 2.0f});

    // Then
    EXPECT_LT(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, -1.0f);
}

TEST(WheeledDrive, OnceBackingUpItKeepsReversingUntilRoughlyFacingTheDirection) {
    // Given: already reversing
    world::WheeledDrive reversing(Truck, {0.0f, -2.0f, -0.5f, {-2.0f, 0.0f}});

    // When: a right angle off, which a truck rolling forward would drive to
    const world::DriveControl control = reversing.control_towards({0.0f, 20.0f});

    // Then
    EXPECT_LT(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, -1.0f);
}

TEST(WheeledDrive, OnceBackingUpItKeepsReversingUntilThePointIsClearOfItsTightestTurn) {
    // Given: already reversing; its tightest turn is a circle of 3.66 tiles centred at (0, 3.66)
    world::WheeledDrive reversing(Truck, {0.0f, -2.0f, -0.5f, {-2.0f, 0.0f}});

    // When: a point just outside that circle, ahead at the side (3.76 tiles from its centre)
    const world::DriveControl control = reversing.control_towards({3.0f, 1.4f});

    // Then: not far enough out yet to make the turn forward
    EXPECT_LT(control.throttle, 0.0f);
}
