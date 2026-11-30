#pragma once

#include "core/registry.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Moves every vehicle with a TrackedDrive by its track speed along its heading
// (velocity_of); the VehicleDriveSystem sets those speeds before it. Its Mover direction
// is ignored. With a terrain it collides like the player (water and buildings, sliding
// along them, see slide()), and a blocked step cancels the tracks' common speed so it
// stops, keeping only its turn. A new kind of drive is moved here too.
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

// How far (in tiles) a vehicle's body reaches from its position, for collisions: as
// far as a character's for now.
constexpr float VehicleRadius = CharacterSize / 2.0f;

} // namespace world
