#include "scene/world/core/systems/path_follow_system.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"

namespace world {

namespace {

// Closer than this to a tile centre counts as being on it even when standing still.
constexpr float ArriveEpsilon = 0.001f;

WorldPoint centre_of(TileCoord tile) { return {tile.x + 0.5f, tile.y + 0.5f}; }

float distance(WorldPoint a, WorldPoint b) { return std::hypot(b.x - a.x, b.y - a.y); }

// A walker: steps onto each centre and stands exactly on the last.
bool walk(PathFollower& follower, Position& position, Mover& mover, float delta_time) {
    const float speed = mover.running ? mover.speed * RunSpeedMultiplier : mover.speed;
    const float step = std::max(speed * delta_time, ArriveEpsilon);
    while (follower.waypoint < follower.tiles.size()) {
        const WorldPoint target = centre_of(follower.tiles[follower.waypoint]);
        const float dx = target.x - position.point.x;
        const float dy = target.y - position.point.y;
        const bool last = follower.waypoint + 1 == follower.tiles.size();
        if (std::hypot(dx, dy) > step) {
            mover.direction = {dx, dy};
            return false;
        }
        if (last) {
            position.point = target;
        }
        ++follower.waypoint;
    }
    return true;
}

// Whether the path bends sharply (more than 45 degrees) at `tiles[at]`.
bool corner_at(const std::vector<TileCoord>& tiles, std::size_t at) {
    if (at == 0 || at + 1 >= tiles.size()) {
        return false;
    }
    const int in_x = tiles[at].x - tiles[at - 1].x;
    const int in_y = tiles[at].y - tiles[at - 1].y;
    const int out_x = tiles[at + 1].x - tiles[at].x;
    const int out_y = tiles[at + 1].y - tiles[at].y;
    const float along = static_cast<float>(in_x * out_x + in_y * out_y) /
                        (std::hypot(in_x, in_y) * std::hypot(out_x, out_y));
    return along < 0.75f;
}

// How far a vehicle can go along its path before it must have slowed: to the next sharp
// corner after its waypoint, or the end.
float run_left(const PathFollower& follower, float to_waypoint) {
    float left = to_waypoint;
    for (std::size_t i = follower.waypoint;
         i + 1 < follower.tiles.size() && !corner_at(follower.tiles, i); ++i) {
        left += distance(centre_of(follower.tiles[i]), centre_of(follower.tiles[i + 1]));
    }
    return left;
}

// Whether `at` is already beyond the waypoint along the path's next leg (it went wide and
// missed it): a vehicle carries on instead of circling back to it.
bool passed(const PathFollower& follower, WorldPoint at) {
    const WorldPoint here = centre_of(follower.tiles[follower.waypoint]);
    const WorldPoint next = centre_of(follower.tiles[follower.waypoint + 1]);
    return (at.x - here.x) * (next.x - here.x) + (at.y - here.y) * (next.y - here.y) > 0.0f;
}

// A vehicle: it cannot stop on a point, so a waypoint is reached within a reach of it and
// the last one within VehicleArriveReach (never snapped onto). Its direction points at the
// waypoint and is as long as it can go before the next sharp corner or the end, so its
// drive can slow down in time.
bool steer(PathFollower& follower, const Position& position, Mover& mover) {
    while (follower.waypoint < follower.tiles.size()) {
        const WorldPoint target = centre_of(follower.tiles[follower.waypoint]);
        const bool last = follower.waypoint + 1 == follower.tiles.size();
        const float away = distance(position.point, target);
        if (!last && passed(follower, position.point)) {
            ++follower.waypoint;
            continue;
        }
        if (away > (last ? VehicleArriveReach : VehicleWaypointReach)) {
            const float left = run_left(follower, away);
            mover.direction = {(target.x - position.point.x) / away * left,
                               (target.y - position.point.y) / away * left};
            return false;
        }
        ++follower.waypoint;
    }
    return true;
}

} // namespace

void PathFollowSystem::update(float delta_time) {
    std::vector<core::EntityId> arrived;
    registry_.each<PathFollower, Position, Mover>(
        [&](core::EntityId id, PathFollower& follower, Position& position, Mover& mover) {
            mover.direction = {};
            const bool done = registry_.has<Drive>(id) ? steer(follower, position, mover)
                                                       : walk(follower, position, mover, delta_time);
            if (done) {
                arrived.push_back(id);
            }
        });
    for (const core::EntityId id : arrived) {
        registry_.remove<PathFollower>(id);
    }
}

} // namespace world
