#include "scene/world/core/systems/character_move_system.hpp"

#include <cmath>
#include <vector>

#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/route_follower.hpp"
#include "scene/world/core/components/unit.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/events/character_state_changed.hpp"
#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/occupancy.hpp"

namespace world {


bool CharacterMoveSystem::collides(core::EntityId id) const {
    if (registry_.has<PlayerControlled>(id)) {
        return true;
    }
    // A unit stuck too long walks through as a ghost (see UnitTraffic).
    const UnitTraffic* traffic = registry_.get<UnitTraffic>(id);
    return registry_.has<Unit>(id) && (traffic == nullptr || !traffic->ghost);
}

void CharacterMoveSystem::move(core::EntityId id, Position& position, WorldPoint step) const {
    const WorldPoint to{position.point.x + step.x, position.point.y + step.y};
    if (terrain_ == nullptr || !collides(id)) {
        position.point = to;
        return;
    }
    // A unit goes into the buildings its route links (it works or unloads there).
    const RouteFollower* follower = registry_.get<RouteFollower>(id);
    const RouteKey passable = follower != nullptr ? follower->route : RouteKey{};
    position.point = slide(registry_, *terrain_, position.point, step, PlayerRadius, passable);
}

void CharacterMoveSystem::spread(core::EntityId id, Position& position,
                                 float delta_time) const {
    const UnitTraffic* traffic = registry_.get<UnitTraffic>(id);
    if (traffic == nullptr || (traffic->spread.x == 0.0f && traffic->spread.y == 0.0f)) {
        return;
    }
    const WorldPoint step{traffic->spread.x * delta_time, traffic->spread.y * delta_time};
    if (terrain_ == nullptr) {
        position.point = {position.point.x + step.x, position.point.y + step.y};
        return;
    }
    // A unit inside a building (a worker at work, or waiting in the headquarters) spreads
    // only over that building; others only drift into free space.
    const core::EntityId inside = building_at(registry_, tile_containing(position.point));
    if (inside != 0) {
        const auto within = [&](WorldPoint point) {
            for (const float dx : {-PlayerRadius, PlayerRadius}) {
                for (const float dy : {-PlayerRadius, PlayerRadius}) {
                    if (building_at(registry_, tile_containing({point.x + dx, point.y + dy})) !=
                        inside) {
                        return false;
                    }
                }
            }
            return true;
        };
        WorldPoint at = position.point;
        if (const WorldPoint x{at.x + step.x, at.y}; within(x)) at = x;
        if (const WorldPoint y{at.x, at.y + step.y}; within(y)) at = y;
        position.point = at;
        return;
    }
    if (body_blocked(registry_, *terrain_, position.point, PlayerRadius)) {
        return;
    }
    WorldPoint at = position.point;
    at.x = furthest_free(registry_, *terrain_, at, {step.x, 0.0f}, PlayerRadius).x;
    at.y = furthest_free(registry_, *terrain_, at, {0.0f, step.y}, PlayerRadius).y;
    position.point = at;
}

void CharacterMoveSystem::update(float delta_time) {
    std::vector<core::EntityId> changed;
    registry_.each<Character, Position, Mover>(
        [this, delta_time, &changed](core::EntityId id, Character& character,
                                     Position& position, Mover& mover) {
            // A passenger rides along (see VehicleSystem): it neither walks nor is pushed. A
            // vehicle with a drive is moved by the VehicleMoveSystem.
            if (registry_.has<Passenger>(id) || registry_.has<TrackedDrive>(id)) {
                return;
            }
            const float length = std::hypot(mover.direction.x, mover.direction.y);
            const bool moving = length > 0.0f;
            if (moving) {
                const float speed = mover.running ? mover.speed * RunSpeedMultiplier : mover.speed;
                const float step = speed * delta_time / length;
                move(id, position, {mover.direction.x * step, mover.direction.y * step});
                // It looks where it walks; standing still keeps the last facing.
                if (Facing* facing = registry_.get<Facing>(id)) {
                    facing->direction = facing_of(mover.direction);
                }
            } else {
                spread(id, position, delta_time);
            }

            CharacterState state = CharacterState::Idle;
            if (moving) {
                state = mover.running ? CharacterState::Running : CharacterState::Moving;
            }
            if (character.state == state) {
                return;
            }
            character.state = state;
            changed.push_back(id);
        });

    // Published after the loop so subscribers are free to change the registry.
    for (const core::EntityId id : changed) {
        bus_.publish(CharacterStateChanged{id});
    }
}

} // namespace world
