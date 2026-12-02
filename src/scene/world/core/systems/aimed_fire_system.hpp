#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Aimed shots: the player's guns (Loadout) and the weapon of the vehicle the player drives
// (aimed_weapon_of()). On AimedShotRequested, a shooter with an aimed weapon, off cooldown
// (the Loadout's, or a vehicle's Shooter cooldown, which the ShootSystem counts down), not
// in a vehicle itself, crewed if it is one, and holding at least one Ammo fires along the
// direction: it spends one Ammo, restarts the cooldown, traces the pellets
// (trace_pellets) and deals the weapon's damage to what each pellet hits (several pellets
// on one target add up), then publishes AimedShotFired. Aimed shots do not roll to hit:
// the aim decides. WeaponEquipRequested changes the equipped weapon. update() counts the
// cooldowns down. The registry and the bus must outlive it.
class AimedFireSystem : public System {
public:
    AimedFireSystem(core::Registry& registry, event::EventBus& bus);

    void update(float delta_time) override;

private:
    void fire(core::EntityId shooter, WorldPoint direction);
    // The cooldown an aimed shot restarts: the Loadout's for the player's guns, the Shooter's
    // for a vehicle's weapon (shared with its ordered shots).
    float* cooldown_of(core::EntityId shooter);

    core::Registry& registry_;
    event::EventBus& bus_;
    event::ScopedSubscription fire_subscription_;
    event::ScopedSubscription equip_subscription_;
};

} // namespace world
