#pragma once

#include "core/registry.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// A vehicle (with a Drive) has reached a waypoint within this many tiles of its centre...
inline constexpr float VehicleWaypointReach = 0.75f;
// ... and the end of its path within this many.
inline constexpr float VehicleArriveReach = 0.5f;

// Steers every PathFollower: points its Mover at the centre of the tile it walks to and
// moves on once it is within a step of it. On the last tile it stands exactly on the
// centre, stops and loses the PathFollower. A vehicle (with a Drive), which cannot stop
// on a point, reaches a waypoint within VehicleWaypointReach and the last one within
// VehicleArriveReach, is never put onto the centre, and gets a direction as long as the
// path it has left (so its drive can slow down in time). Runs before UnitTrafficSystem and
// CharacterMoveSystem. The registry must outlive it.
class PathFollowSystem : public System {
public:
    explicit PathFollowSystem(core::Registry& registry) : registry_(registry) {}

    void update(float delta_time) override;

private:
    core::Registry& registry_;
};

} // namespace world
