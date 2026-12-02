#pragma once

#include "core/registry.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Moves every vehicle with a Drive by its strategy's velocity() (stepped before by the
// VehicleDriveSystem); its Mover direction is ignored. With a terrain it collides like the
// player (water and buildings, sliding along them, see slide()), and a step blocked to
// less than half tells the strategy (on_blocked()), which reacts its own way. It also burns
// the vehicle's FuelTank by the distance really moved (burn_fuel()).
// The registry and the terrain must outlive the system.
class VehicleMoveSystem : public System {
public:
    explicit VehicleMoveSystem(core::Registry& registry, const Terrain* terrain = nullptr)
        : registry_(registry), terrain_(terrain) {}

    void update(float delta_time) override;

private:
    core::Registry& registry_;
    const Terrain* terrain_;
};

// How far (in tiles) the body of a driven entity without a Vehicle (its own
// Vehicle::body_radius otherwise) reaches from its position, for collisions.
constexpr float VehicleRadius = CharacterSize / 2.0f;

} // namespace world
