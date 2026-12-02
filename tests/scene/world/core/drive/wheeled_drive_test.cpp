#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

#include "scene/world/core/drive/wheeled_drive.hpp"

namespace {

// 10 tiles/s ahead, 4 back, +5 / -20 tiles/s per second, axles 2 tiles apart, wheels
// turning 0.5 rad and swinging there almost at once, traction far above what it needs.
constexpr world::WheeledDriveSpec Truck{10.0f, 4.0f, 5.0f, 20.0f, 2.0f, 0.5f, 100.0f, 1000.0f};

// The same truck on tyres that hold 4 tiles/s^2 of sideways acceleration at most.
constexpr world::WheeledDriveSpec SlipperyTruck{10.0f, 4.0f, 5.0f, 20.0f, 2.0f, 0.5f, 100.0f, 4.0f};

// Rolling 10 tiles/s along +x.
constexpr world::WheeledState Cruising{0.0f, 10.0f, 0.0f};

void drive_for(world::WheeledDrive& drive, world::DriveControl control, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
        drive.step(control, 0.01f);
    }
}

// Where the rear axle goes: half a wheelbase behind the centre, whose own velocity is given.
world::WorldPoint rear_axle_velocity(const world::WheeledDrive& drive, float wheelbase) {
    const world::WorldPoint ahead = drive.forward();
    const float swing = drive.state().turn_rate * wheelbase / 2.0f;
    return {drive.velocity().x + ahead.y * swing, drive.velocity().y - ahead.x * swing};
}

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
    world::WheeledDrive drive(Truck, {0.0f, 5.0f, 0.5f});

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

TEST(WheeledDrive, AFullLockTurnAtSpeedOpensUpToWhatTheTyresHoldWithoutSliding) {
    // Given: 10 tiles/s with the wheels at full lock; 0.5 rad would turn 10 * tan(0.5) / 2 = 2.7
    // rad/s, but the tyres hold only 4 / 10 = 0.4 rad/s
    world::WheeledDrive drive(SlipperyTruck, {0.0f, 10.0f, 0.5f});

    // When
    drive.step({1.0f, 1.0f}, 0.01f);

    // Then: it turns no faster than that, and its rear axle still rolls along the heading
    EXPECT_NEAR(drive.state().turn_rate, 0.4f, 0.001f);
    const world::WorldPoint rear = rear_axle_velocity(drive, 2.0f);
    EXPECT_NEAR(rear.x, 10.0f * std::cos(drive.state().heading), 0.01f);
    EXPECT_NEAR(rear.y, 10.0f * std::sin(drive.state().heading), 0.01f);
}

TEST(WheeledDrive, AFullLockTurnAtLowSpeedStillTurnsAtTheFullSteer) {
    // Given: 1 tile/s, so the tyres hold 4 rad/s, far above what the wheels ask for
    world::WheeledDrive drive(SlipperyTruck, {0.0f, 1.0f, 0.5f});

    // When
    drive.step({0.1f, 1.0f}, 0.01f);

    // Then: 1 * tan(0.5) / 2
    EXPECT_NEAR(drive.state().turn_rate, std::tan(0.5f) / 2.0f, 0.001f);
}

TEST(WheeledDrive, TurningSwingsTheCentreSidewaysAboutTheRearAxle) {
    // Given: 5 tiles/s, wheels at full lock (turning clockwise), heading +x
    world::WheeledDrive drive(Truck, {0.0f, 5.0f, 0.5f});

    // When
    drive.step({0.5f, 1.0f}, 0.001f);

    // Then: the centre moves sideways towards the turn by turn_rate * wheelbase / 2 (+y)
    const float turn_rate = 5.0f * std::tan(0.5f) / 2.0f;
    EXPECT_NEAR(drive.velocity().y, turn_rate * 2.0f / 2.0f, 0.01f);
    EXPECT_NEAR(drive.velocity().x, 5.0f, 0.05f);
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
    // Given: its tightest turn is a circle of 2 / tan(0.5) = 3.66 tiles centred at (-1, 3.66) on its rear axle line
    world::WheeledDrive drive(Truck);

    // When: a point ahead at the side but inside that circle
    const world::DriveControl control = drive.control_towards({0.5f, 2.0f});

    // Then
    EXPECT_LT(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, -1.0f);
}

TEST(WheeledDrive, OnceBackingUpItKeepsReversingUntilRoughlyFacingTheDirection) {
    // Given: already reversing
    world::WheeledDrive reversing(Truck, {0.0f, -2.0f, -0.5f});

    // When: a right angle off, which a truck rolling forward would drive to
    const world::DriveControl control = reversing.control_towards({0.0f, 20.0f});

    // Then
    EXPECT_LT(control.throttle, 0.0f);
    EXPECT_FLOAT_EQ(control.steer, -1.0f);
}

TEST(WheeledDrive, OnceBackingUpItKeepsReversingUntilThePointIsClearOfItsTightestTurn) {
    // Given: already reversing; its tightest turn is a circle of 3.66 tiles centred at (-1, 3.66) on its rear axle line
    world::WheeledDrive reversing(Truck, {0.0f, -2.0f, -0.5f});

    // When: a point just outside that circle, ahead at the side (4.42 tiles from its centre, under 1.25 radii)
    const world::DriveControl control = reversing.control_towards({2.8f, 1.4f});

    // Then: not far enough out yet to make the turn forward
    EXPECT_LT(control.throttle, 0.0f);
}
