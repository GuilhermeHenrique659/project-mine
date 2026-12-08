#pragma once

#include "scene/world/core/isometric.hpp"

namespace world {

// How the player steers its character right now, as the controls ask: a direction in
// screen space (up = towards the top of the screen, y grows downwards; each axis -1, 0 or
// 1) and whether it runs. A default value stands still. On foot the direction is turned
// into a world direction; driving, up/down is the throttle and left/right steers.
struct PlayerSteering {
    ScreenPoint direction;
    bool running = false;
};

} // namespace world
