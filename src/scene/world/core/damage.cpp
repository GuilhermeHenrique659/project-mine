#include "scene/world/core/damage.hpp"

#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/dodge.hpp"

namespace world {

void apply_damage(core::Registry& registry, core::EntityId target, int amount) {
    auto* health = registry.get<Health>(target);
    if (health == nullptr || registry.has<Invulnerable>(target)) {
        return;
    }
    if (const auto* dodger = registry.get<Dodger>(target); dodger != nullptr && is_dodging(*dodger)) {
        return;
    }
    health->current -= amount;
    if (health->current > 0) {
        return;
    }
    if (registry.has<TrainingTarget>(target)) {
        health->current = health->max;
        return;
    }
    registry.destroy(target);
}

} // namespace world
