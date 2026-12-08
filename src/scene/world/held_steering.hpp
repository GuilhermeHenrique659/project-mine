#pragma once

#include "input/input_handler.hpp"
#include "scene/world/core/player_steering.hpp"

namespace scene::world {

// The steering the held move actions ask for (MoveUp/Down/Left/Right, Run), in screen space:
// opposite actions cancel each other, none held stands still. The world controller hands it
// to WorldModel::steer() every frame.
::world::PlayerSteering held_steering(const input::InputHandler& input);

} // namespace scene::world
