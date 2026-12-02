#include "scene/world/core/systems/dodge_system.hpp"

#include <algorithm>

#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/dodge.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/systems/character_move_system.hpp"

namespace world {

DodgeSystem::DodgeSystem(core::Registry& registry, event::EventBus& bus, const Terrain* terrain)
    : registry_(registry),
      terrain_(terrain),
      subscription_(event::subscribe_scoped<DodgeRequested>(
          bus, [this](const DodgeRequested& request) { start(request.entity, request.direction); })) {}

void DodgeSystem::start(core::EntityId id, WorldPoint direction) {
    auto* dodger = registry_.get<Dodger>(id);
    const float magnitude = length(direction);
    if (dodger == nullptr || is_dodging(*dodger) || dodger->cooldown > 0.0f ||
        magnitude <= 0.0f || registry_.has<Passenger>(id)) {
        return;
    }
    dodger->time_left = DodgeDuration;
    dodger->direction = {direction.x / magnitude, direction.y / magnitude};
}

void DodgeSystem::update(float delta_time) {
    constexpr float Speed = DodgeDistance / DodgeDuration;
    registry_.each<Dodger, Position>([&](core::EntityId id, Dodger& dodger, Position& position) {
        if (!is_dodging(dodger)) {
            dodger.cooldown = std::max(0.0f, dodger.cooldown - delta_time);
            return;
        }
        if (auto* mover = registry_.get<Mover>(id)) {
            mover->direction = {};
        }
        const float travel = Speed * std::min(delta_time, dodger.time_left);
        const WorldPoint step{dodger.direction.x * travel, dodger.direction.y * travel};
        position.point = terrain_ == nullptr
                             ? WorldPoint{position.point.x + step.x, position.point.y + step.y}
                             : slide(registry_, *terrain_, position.point, step, PlayerRadius);
        dodger.time_left = std::max(0.0f, dodger.time_left - delta_time);
        if (!is_dodging(dodger)) {
            dodger.cooldown = DodgeCooldown;
        }
    });
}

} // namespace world
