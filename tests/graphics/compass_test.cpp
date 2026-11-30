#include <gtest/gtest.h>

#include "graphics/compass.hpp"

using graphics::compass_direction;
using graphics::Direction;

TEST(Compass, EachAngleSnapsToTheNearestOfTheEightPoints) {
    // When / Then
    EXPECT_EQ(compass_direction(0.0f), Direction::North);
    EXPECT_EQ(compass_direction(22.0f), Direction::North);
    EXPECT_EQ(compass_direction(23.0f), Direction::NorthEast);
    EXPECT_EQ(compass_direction(90.0f), Direction::East);
    EXPECT_EQ(compass_direction(180.0f), Direction::South);
    EXPECT_EQ(compass_direction(270.0f), Direction::West);
    EXPECT_EQ(compass_direction(315.0f), Direction::NorthWest);
}

TEST(Compass, AnglesNearAFullTurnWrapBackToNorth) {
    // When / Then
    EXPECT_EQ(compass_direction(359.0f), Direction::North);
    EXPECT_EQ(compass_direction(360.0f), Direction::North);
    EXPECT_EQ(compass_direction(-90.0f), Direction::West);
}
