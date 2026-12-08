#include "scene/world/core/systems/player_steer_system.hpp"

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

void PlayerSteerSystem::update(float /*delta_time*/) {
    const WorldPoint direction = screen_direction_to_world(steering_.direction);
    const bool running = steering_.running;
    // Driving: up/down is the throttle, left/right steers (clockwise on screen for right).
    const DriveControl control{-steering_.direction.y, steering_.direction.x};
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
