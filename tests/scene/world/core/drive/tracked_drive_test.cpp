#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

#include "scene/world/core/drive/tracked_drive.hpp"
#include "scene/world/core/entities/battle_tank.hpp"

namespace {

// 10 tiles/s at most, +5 tiles/s per second, -20 tiles/s per second, 2 tiles wide.
constexpr world::TrackedDriveSpec Tank{10.0f, 5.0f, 20.0f, 2.0f};

// Both tracks at 10 tiles/s with the hull just swung to +y.
constexpr world::TrackedState Swung{std::numbers::pi_v<float> / 2.0f, 10.0f, 10.0f};

void drive_for(world::TrackedDrive& drive, world::DriveControl control, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 100.0f); ++i) {
        drive.step(control, 0.01f);
    }
}

} // namespace

TEST(TrackedDrive, FullThrottleAcceleratesGraduallyInsteadOfInstantly) {
    // Given
    world::TrackedDrive drive(Tank);

    // When
    drive_for(drive, {1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(drive.velocity().x, 5.0f, 0.01f);
    EXPECT_NEAR(drive.velocity().y, 0.0f, 0.01f);
}

TEST(TrackedDrive, SpeedNeverExceedsTheMaximum) {
    // Given
    world::TrackedDrive drive(Tank);

    // When
    drive_for(drive, {1.0f, 0.0f}, 10.0f);

    // Then
    EXPECT_NEAR(drive.velocity().x, 10.0f, 0.01f);
}

TEST(TrackedDrive, ReleasingTheThrottleBrakesOverTimeInsteadOfStoppingAtOnce) {
    // Given
    world::TrackedDrive drive(Tank);
    drive_for(drive, {1.0f, 0.0f}, 10.0f);

    // When
    drive_for(drive, {}, 0.25f);

    // Then: 10 - 20 * 0.25 = 5 tiles/s left
    EXPECT_NEAR(drive.velocity().x, 5.0f, 0.01f);
    drive_for(drive, {}, 1.0f);
    EXPECT_NEAR(drive.velocity().x, 0.0f, 0.001f);
}

TEST(TrackedDrive, ReverseThrottleDrivesBackwards) {
    // Given
    world::TrackedDrive drive(Tank);

    // When
    drive_for(drive, {-1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(drive.velocity().x, -5.0f, 0.01f);
}

TEST(TrackedDrive, SteeringAlonePivotsInPlaceWithTracksInOppositeDirections) {
    // Given
    world::TrackedDrive drive(Tank);

    // When
    drive_for(drive, {0.0f, 1.0f}, 0.5f);

    // Then
    EXPECT_GT(drive.state().left, 0.0f);
    EXPECT_LT(drive.state().right, 0.0f);
    EXPECT_NEAR(drive.velocity().x, 0.0f, 0.001f);
    EXPECT_NEAR(drive.velocity().y, 0.0f, 0.001f);
    EXPECT_GT(drive.state().heading, 0.0f);
}

TEST(TrackedDrive, MovesAlongItsHeading) {
    // Given
    world::TrackedDrive drive(Tank, {std::numbers::pi_v<float> / 2.0f});

    // When
    drive_for(drive, {1.0f, 0.0f}, 1.0f);

    // Then
    EXPECT_NEAR(drive.velocity().x, 0.0f, 0.01f);
    EXPECT_NEAR(drive.velocity().y, 5.0f, 0.01f);
}

TEST(TrackedDrive, ATargetBehindIsTurnedToWithoutThrottle) {
    // Given
    const world::TrackedDrive drive(Tank);

    // When
    const world::DriveControl control = drive.control_towards({-1.0f, 0.1f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 0.0f);
    EXPECT_GT(std::abs(control.steer), 0.0f);
}

TEST(TrackedDrive, AFarTargetAheadGetsFullThrottleAndNoSteering) {
    // Given
    const world::TrackedDrive drive(Tank);

    // When
    const world::DriveControl control = drive.control_towards({30.0f, 0.0f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 1.0f);
    EXPECT_FLOAT_EQ(control.steer, 0.0f);
}

TEST(TrackedDrive, ANearGoalAheadGetsLessThrottleSoItCanStopThere) {
    // Given
    const world::TrackedDrive drive(Tank);

    // When: one tile left (the direction is as long as the way left)
    const world::DriveControl control = drive.control_towards({1.0f, 0.0f});

    // Then
    EXPECT_GT(control.throttle, 0.0f);
    EXPECT_LT(control.throttle, 1.0f);
}

TEST(TrackedDrive, ATargetWellOffToTheSideIsTurnedToBeforeDrivingOn) {
    // Given
    const world::TrackedDrive drive(Tank);

    // When: 60 degrees off, far away
    const world::DriveControl control = drive.control_towards({15.0f, 26.0f});

    // Then
    EXPECT_FLOAT_EQ(control.throttle, 0.0f);
    EXPECT_GT(control.steer, 0.0f);
}

TEST(TrackedDrive, TurningStartsGraduallyInsteadOfAtFullRateAtOnce) {
    // Given: tracks already spinning opposite ways at full speed
    world::TrackedDrive drive(Tank, {0.0f, 10.0f, -10.0f});

    // When
    drive.step({0.0f, 1.0f}, 0.05f);

    // Then: the tracks ask for 20 / 2 = 10 rad/s, it only gets part of the way there
    EXPECT_GT(drive.state().turn_rate, 0.0f);
    EXPECT_LT(drive.state().turn_rate, 5.0f);
}

TEST(TrackedDrive, LettingGoOfTheSteeringStopsTheTurnSmoothly) {
    // Given: turning steadily in place
    world::TrackedDrive drive(Tank);
    drive_for(drive, {0.0f, 1.0f}, 3.0f);
    const float turning = drive.state().turn_rate;

    // When
    drive_for(drive, {}, 0.1f);

    // Then: still turning, slower
    EXPECT_GT(drive.state().turn_rate, 0.0f);
    EXPECT_LT(drive.state().turn_rate, turning);
}

TEST(TrackedDrive, LettingGoOfTheSteeringStopsThePivotQuicklyButTheTankRollsOn) {
    // Given: rolling at 8 tiles/s while turning (left 10, right 6)
    world::TrackedDriveSpec spec = Tank;
    spec.pivot_braking = 100.0f;
    world::TrackedDrive drive(spec, {0.0f, 10.0f, 6.0f});

    // When: no control for 0.1 s
    drive_for(drive, {}, 0.1f);

    // Then: the tracks' difference is gone, the common speed only braked by 20 * 0.1
    EXPECT_NEAR(drive.state().left, drive.state().right, 0.01f);
    EXPECT_NEAR(drive.state().left, 6.0f, 0.1f);
}

TEST(TrackedDrive, TheBattleTankStopsAFullPivotWithinAFewDegreesOfLettingGo) {
    // Given: the Battle Tank pivoting in place at full rate
    world::TrackedDrive drive(world::BattleTankDrive);
    drive_for(drive, {0.0f, 1.0f}, 5.0f);
    const float released_at = drive.state().heading;

    // When: the steering is let go
    drive_for(drive, {}, 2.0f);

    // Then: it stopped turning less than 25 degrees further on
    const float overshoot = std::remainder(drive.state().heading - released_at,
                                           2.0f * std::numbers::pi_v<float>);
    EXPECT_LT(std::abs(overshoot), 25.0f * std::numbers::pi_v<float> / 180.0f);
    EXPECT_NEAR(drive.state().turn_rate, 0.0f, 0.01f);
}

TEST(TrackedDrive, RightAfterTheHullSwingsItGoesWhereTheHullPointsWithNoSideSlip) {
    // Given: full speed, the hull just swung from +x to +y
    world::TrackedDrive drive(Tank, Swung);

    // When
    drive.step({1.0f, 0.0f}, 0.01f);

    // Then
    EXPECT_NEAR(drive.velocity().x, 0.0f, 0.01f);
    EXPECT_NEAR(drive.velocity().y, 10.0f, 0.01f);
}

TEST(TrackedDrive, HittingAnObstacleStopsItButKeepsTheTurn) {
    // Given: rolling at 5 tiles/s while turning (left 6, right 4)
    world::TrackedDrive drive(Tank, {0.0f, 6.0f, 4.0f});

    // When
    drive.on_blocked();

    // Then: the common speed is gone, the difference stays
    EXPECT_FLOAT_EQ(drive.state().left, 1.0f);
    EXPECT_FLOAT_EQ(drive.state().right, -1.0f);
    EXPECT_FLOAT_EQ(drive.velocity().x, 0.0f);
    EXPECT_FLOAT_EQ(drive.velocity().y, 0.0f);
}
