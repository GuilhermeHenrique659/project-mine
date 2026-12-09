#include "scene/world/core/systems/aimed_fire_system.hpp"

#include <algorithm>
#include <vector>

#include "scene/world/core/aiming.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/damage.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

AimedFireSystem::AimedFireSystem(core::Registry& registry, event::EventBus& bus)
    : registry_(registry),
      bus_(bus),
      fire_subscription_(event::subscribe_scoped<AimedShotRequested>(
          bus, [this](const AimedShotRequested& request) { fire(request.shooter, request.direction); })),
      equip_subscription_(event::subscribe_scoped<WeaponEquipRequested>(
          bus, [this](const WeaponEquipRequested& request) {
              if (auto* loadout = registry_.get<Loadout>(request.entity)) {
                  loadout->equipped = request.weapon;
              }
          })) {}

void AimedFireSystem::update(float delta_time) {
    registry_.each<Loadout>([delta_time](core::EntityId, Loadout& loadout) {
        loadout.cooldown = std::max(0.0f, loadout.cooldown - delta_time);
    });
}

float* AimedFireSystem::cooldown_of(core::EntityId shooter) {
    if (auto* loadout = registry_.get<Loadout>(shooter)) {
        return &loadout->cooldown;
    }
    auto* gunner = registry_.get<Shooter>(shooter);
    return gunner != nullptr ? &gunner->cooldown : nullptr;
}

void AimedFireSystem::fire(core::EntityId shooter, WorldPoint direction) {
    const auto weapon_found = aimed_weapon_of(registry_, shooter);
    float* cooldown = cooldown_of(shooter);
    auto* inventory = registry_.get<SolidInventory>(shooter);
    const auto* position = registry_.get<Position>(shooter);
    if (!weapon_found || cooldown == nullptr || inventory == nullptr || position == nullptr ||
        *cooldown > 0.0f || inventory->count(items::Ammo) == 0 ||
        registry_.has<Passenger>(shooter) || length(direction) <= 0.0f) {
        return;
    }
    // An empty vehicle has nobody to fire it.
    if (registry_.has<Vehicle>(shooter) && !is_crewed(registry_, shooter)) {
        return;
    }
    const AimedWeaponStats weapon = *weapon_found;
    inventory->remove(items::Ammo, 1);
    *cooldown = weapon.cooldown;
    const WorldPoint from = position->point;
    const std::vector<Pellet> pellets = trace_pellets(registry_, shooter, direction, weapon);
    AimedShotFired fired{shooter, from, {}};
    for (const Pellet& pellet : pellets) {
        fired.ends.push_back(pellet.end);
    }
    // Damage after tracing, so a target destroyed by one pellet does not change where the
    // others of the same blast went.
    const int damage = shot_damage(registry_, shooter, weapon.damage);
    for (const Pellet& pellet : pellets) {
        if (pellet.target != 0 && registry_.is_alive(pellet.target)) {
            apply_damage(registry_, pellet.target, damage);
        }
    }
    bus_.publish(fired);
}

} // namespace world
