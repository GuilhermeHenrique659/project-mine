#include "scene/world/core/systems/guard_system.hpp"

#include <utility>
#include <vector>

#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/unit.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/systems/shoot_system.hpp"

namespace world {

namespace {

// Whether the unit stands ready to fire on its own: armed with ammo, crewed if a vehicle, and
// not busy (riding, walking somewhere, already attacking or steered by the player).
bool on_guard(const core::Registry& registry, core::EntityId id) {
    if (!registry.has<Unit>(id) || registry.has<PlayerControlled>(id) || registry.has<Passenger>(id) ||
        registry.has<AttackOrder>(id) || registry.has<PathFollower>(id) || registry.has<BoardOrder>(id)) {
        return false;
    }
    if (registry.has<Vehicle>(id) && !is_crewed(registry, id)) {
        return false;
    }
    const auto* inventory = registry.get<SolidInventory>(id);
    return inventory != nullptr && inventory->count(items::Ammo) > 0 && weapon_of(registry, id);
}

} // namespace

GuardSystem::GuardSystem(core::Registry& registry) : registry_(registry) {}

void GuardSystem::update(float delta_time) {
    since_look_ += delta_time;
    if (since_look_ < GuardInterval) {
        return;
    }
    since_look_ -= GuardInterval;
    std::vector<std::pair<core::EntityId, core::EntityId>> engagements;
    registry_.each<Shooter, Position>([&](core::EntityId id, Shooter&, Position& at) {
        if (!on_guard(registry_, id)) {
            return;
        }
        const WeaponStats weapon = *weapon_of(registry_, id);
        core::EntityId nearest = 0;
        float best = 0.0f;
        registry_.each<Character, Health, Position>(
            [&](core::EntityId target, Character&, Health&, Position& there) {
                if (registry_.has<Passenger>(target) || !are_enemies(registry_, id, target)) {
                    return;
                }
                const float away = distance(at.point, there.point);
                if (away > weapon.range || away < weapon.min_range || (nearest != 0 && away >= best)) {
                    return;
                }
                nearest = target;
                best = away;
            });
        if (nearest != 0) {
            engagements.emplace_back(id, nearest);
        }
    });
    for (const auto& [guard, target] : engagements) {
        registry_.add(guard, AttackOrder{target, std::nullopt, false});
    }
}

} // namespace world
