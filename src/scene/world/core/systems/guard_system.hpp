#pragma once

#include "core/registry.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Seconds between two looks around of the guards.
inline constexpr float GuardInterval = 0.5f;

// Units defend themselves: every GuardInterval, each unit on guard (a Unit with a weapon and
// Ammo, crewed if a vehicle, not riding, walking an order, boarding, already attacking or
// PlayerControlled) opens fire on the nearest enemy (are_enemies(): another faction, never
// nobody's) character within its weapon's range (and beyond its min_range): an AttackOrder
// that does not chase (AttackOrder::chase), which the ShootSystem fires. Every faction's
// units alike, the player's soldiers included; buildings are not engaged. Runs before the
// ShootSystem. The registry must outlive it.
class GuardSystem : public System {
public:
    explicit GuardSystem(core::Registry& registry);

    void update(float delta_time) override;

private:
    core::Registry& registry_;
    float since_look_ = 0.0f;
};

} // namespace world
