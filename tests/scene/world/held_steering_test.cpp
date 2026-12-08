#include <set>
#include <utility>

#include <gtest/gtest.h>

#include "input/input_handler.hpp"
#include "input/input_map.hpp"
#include "scene/world/held_steering.hpp"
#include "support/fake_keyboard.hpp"

namespace {

struct HeldKeys {
    FakeKeyboard keyboard;
    input::InputHandler handler{keyboard, input::InputMap::world_defaults()};

    ::world::PlayerSteering steering(std::set<input::Key> down) {
        keyboard.down = std::move(down);
        handler.update();
        return scene::world::held_steering(handler);
    }
};

} // namespace

TEST(HeldSteering, HeldMoveKeysCombineIntoOneScreenDirection) {
    // Given
    HeldKeys keys;

    // When
    const ::world::PlayerSteering steering = keys.steering({input::Key::W, input::Key::D});

    // Then: up-right on screen
    EXPECT_FLOAT_EQ(steering.direction.x, 1.0f);
    EXPECT_FLOAT_EQ(steering.direction.y, -1.0f);
    EXPECT_FALSE(steering.running);
}

TEST(HeldSteering, OppositeKeysCancelEachOther) {
    // Given
    HeldKeys keys;

    // When
    const ::world::PlayerSteering steering = keys.steering({input::Key::A, input::Key::D});

    // Then
    EXPECT_FLOAT_EQ(steering.direction.x, 0.0f);
    EXPECT_FLOAT_EQ(steering.direction.y, 0.0f);
}

TEST(HeldSteering, HoldingShiftRuns) {
    // Given
    HeldKeys keys;

    // When
    const ::world::PlayerSteering steering = keys.steering({input::Key::S, input::Key::LeftShift});

    // Then
    EXPECT_FLOAT_EQ(steering.direction.y, 1.0f);
    EXPECT_TRUE(steering.running);
}
