#include "scene/world/core/components/mover.hpp"

#include "scene/world/core/components/passive_skills.hpp"

namespace world {

float walk_speed(const core::Registry& registry, core::EntityId id, const Mover& mover) {
    const float speed = mover.running ? mover.speed * RunSpeedMultiplier : mover.speed;
    return attribute_of(registry, id, Attribute::MoveSpeed, speed);
}

} // namespace world
