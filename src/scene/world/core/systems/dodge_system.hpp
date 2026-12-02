#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Dodging (Space). On DodgeRequested, a Dodger that is not dashing, is off cooldown and is
// not in a vehicle starts a dash along the direction: for DodgeDuration it moves
// DodgeDistance in a straight line, whatever its Mover asks (the walk is cancelled each
// tick), sliding along water and buildings like a walk (with a terrain), and cannot be hit.
// Once the dash ends the DodgeCooldown starts. It must run after the input system and
// before the CharacterMoveSystem. Everything passed must outlive it.
class DodgeSystem : public System {
public:
    DodgeSystem(core::Registry& registry, event::EventBus& bus, const Terrain* terrain = nullptr);

    void update(float delta_time) override;

private:
    void start(core::EntityId id, WorldPoint direction);

    core::Registry& registry_;
    const Terrain* terrain_;
    event::ScopedSubscription subscription_;
};

} // namespace world
