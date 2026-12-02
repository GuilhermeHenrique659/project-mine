#include <gtest/gtest.h>

#include "scene/world/core/components/facing.hpp"

using world::facing_of;

TEST(Facing, ScreenAxesGiveTheFourCardinalAngles) {
    // Given: screen up, right, down and left in world space

    // When / Then: 0 is North, clockwise
    EXPECT_NEAR(facing_of({-1.0f, -1.0f}), 0.0f, 0.01f);
    EXPECT_NEAR(facing_of({1.0f, -1.0f}), 90.0f, 0.01f);
    EXPECT_NEAR(facing_of({1.0f, 1.0f}), 180.0f, 0.01f);
    EXPECT_NEAR(facing_of({-1.0f, 1.0f}), 270.0f, 0.01f);
}

TEST(Facing, WorldAxesGiveTheDiagonalAnglesOnTheTwoToOneScreen) {
    // Given: the world axes, drawn 2:1 on screen

    // When / Then
    EXPECT_NEAR(facing_of({1.0f, 0.0f}), 116.57f, 0.01f);
    EXPECT_NEAR(facing_of({0.0f, 1.0f}), 243.43f, 0.01f);
    EXPECT_NEAR(facing_of({-1.0f, 0.0f}), 296.57f, 0.01f);
    EXPECT_NEAR(facing_of({0.0f, -1.0f}), 63.43f, 0.01f);
}

TEST(Facing, AnInBetweenDirectionKeepsItsExactAngle) {
    // Given: slightly left of screen right
    const world::WorldPoint direction{0.9f, -1.1f};

    // When
    const float degrees = facing_of(direction);

    // Then: not snapped to East
    EXPECT_GT(degrees, 80.0f);
    EXPECT_LT(degrees, 90.0f);
}

TEST(Facing, AnglesLeftOfNorthStayWithinOneTurn) {
    // Given: just left of screen up

    // When
    const float degrees = facing_of({-1.0f, -0.9f});

    // Then
    EXPECT_GT(degrees, 350.0f);
    EXPECT_LT(degrees, 360.0f);
}

TEST(Facing, NoDirectionFacesSouth) {
    // When / Then
    EXPECT_FLOAT_EQ(facing_of({0.0f, 0.0f}), world::SouthDegrees);
}

TEST(Facing, TheDirectionOfAFacingPointsWhereItLooks) {
    // Given: directions all round
    for (const world::WorldPoint direction :
         {world::WorldPoint{1.0f, 0.0f}, world::WorldPoint{0.0f, -1.0f},
          world::WorldPoint{-3.0f, 1.0f}, world::WorldPoint{0.5f, 2.0f}}) {
        // When
        const world::WorldPoint back = world::direction_of(world::facing_of(direction));

        // Then: parallel to it, same way, unit length
        const float scale = world::length(direction);
        EXPECT_NEAR(back.x, direction.x / scale, 1e-4f);
        EXPECT_NEAR(back.y, direction.y / scale, 1e-4f);
    }
}
