#include "scene/world/core/systems/player_input_system.hpp"

#include "input/action.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

namespace {

// Movement the player asks for, in screen space (y grows downwards).
ScreenPoint held_direction(const input::InputHandler& input) {
    ScreenPoint direction;
    if (input.is_held(input::Action::MoveUp)) direction.y -= 1.0f;
    if (input.is_held(input::Action::MoveDown)) direction.y += 1.0f;
    if (input.is_held(input::Action::MoveLeft)) direction.x -= 1.0f;
    if (input.is_held(input::Action::MoveRight)) direction.x += 1.0f;
    return direction;
}

} // namespace

void PlayerInputSystem::update(float /*delta_time*/) {
    const WorldPoint direction = screen_direction_to_world(held_direction(input_));
    const bool running = input_.is_held(input::Action::Run);
    // Driving: up/down is the throttle, left/right steers (clockwise on screen for right).
    const ScreenPoint held = held_direction(input_);
    const DriveControl control{-held.y, held.x};
    registry_.each<PlayerControlled, Mover>(
        [this, direction, running, control](core::EntityId id, PlayerControlled&, Mover& mover) {
            // Inside a vehicle the player drives it and sits still.
            const Passenger* seat = registry_.get<Passenger>(id);
            DriveControl* vehicle =
                seat != nullptr ? registry_.get<DriveControl>(seat->vehicle) : nullptr;
            if (vehicle == nullptr) {
                mover.direction = direction;
                mover.running = running;
                return;
            }
            mover.direction = {};
            mover.running = false;
            *vehicle = control;
        });
}

} // namespace world
