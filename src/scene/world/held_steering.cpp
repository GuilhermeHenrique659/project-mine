#include "scene/world/held_steering.hpp"

#include "input/action.hpp"

namespace scene::world {

::world::PlayerSteering held_steering(const input::InputHandler& input) {
    ::world::PlayerSteering steering;
    if (input.is_held(input::Action::MoveUp)) steering.direction.y -= 1.0f;
    if (input.is_held(input::Action::MoveDown)) steering.direction.y += 1.0f;
    if (input.is_held(input::Action::MoveLeft)) steering.direction.x -= 1.0f;
    if (input.is_held(input::Action::MoveRight)) steering.direction.x += 1.0f;
    steering.running = input.is_held(input::Action::Run);
    return steering;
}

} // namespace scene::world
