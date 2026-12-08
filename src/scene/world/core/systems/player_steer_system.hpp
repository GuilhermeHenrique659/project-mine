#pragma once

#include "core/registry.hpp"
#include "scene/world/core/player_steering.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Steers every PlayerControlled entity with a Mover from the player's current steering
// (WorldModel::steer()): on foot its Mover walks (or runs) the steering's direction, turned
// from screen into world space; inside a vehicle it sits still and drives it. It must run
// before the systems that move entities. The registry and the steering must outlive the
// system.
class PlayerSteerSystem : public System {
public:
    PlayerSteerSystem(core::Registry& registry, const PlayerSteering& steering)
        : registry_(registry), steering_(steering) {}

    void update(float delta_time) override;

private:
    core::Registry& registry_;
    const PlayerSteering& steering_;
};

} // namespace world
