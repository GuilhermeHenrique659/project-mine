#include "scene/world/core/systems/shoot_system.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

std::optional<WeaponStats> held_weapon(const SolidInventory& inventory) {
    for (const auto& slot : inventory.slots()) {
        if (!slot) {
            continue;
        }
        if (const auto stats = weapon_stats(slot->item.type)) {
            return stats;
        }
    }
    return std::nullopt;
}

std::optional<WeaponStats> weapon_of(const core::Registry& registry, core::EntityId shooter) {
    if (const auto* mounted = registry.get<MountedWeapon>(shooter)) {
        return mounted->stats;
    }
    const auto* inventory = registry.get<SolidInventory>(shooter);
    if (inventory == nullptr) {
        return std::nullopt;
    }
    return held_weapon(*inventory);
}

HitRoll random_hit_roll() {
    auto generator = std::make_shared<std::mt19937>(std::random_device{}());
    return [generator] { return std::uniform_real_distribution<float>{0.0f, 1.0f}(*generator); };
}

float hit_chance(const WeaponStats& weapon, int experience) {
    return std::clamp(weapon.accuracy + experience * AccuracyPerExperience, 0.0f, 1.0f);
}

ShootSystem::ShootSystem(core::Registry& registry, event::EventBus& bus, HitRoll roll)
    : registry_(registry),
      bus_(bus),
      roll_(std::move(roll)),
      subscription_(event::subscribe_scoped<ShotRequested>(
          bus, [this](const ShotRequested& request) { shoot(request.shooter, request.target); })),
      attack_subscription_(event::subscribe_scoped<UnitsAttackRequested>(
          bus,
          [this](const UnitsAttackRequested& request) {
              for (const core::EntityId unit : request.units) {
                  if (registry_.has<Shooter>(unit) && unit != request.target) {
                      registry_.add(unit, AttackOrder{request.target, std::nullopt});
                  }
              }
          })),
      move_subscription_(event::subscribe_scoped<UnitsMoveRequested>(
          bus, [this](const UnitsMoveRequested& request) {
              for (const core::EntityId unit : request.units) {
                  registry_.remove<AttackOrder>(unit);
              }
          })) {}

void ShootSystem::update(float delta_time) {
    registry_.each<Shooter>([&](core::EntityId, Shooter& shooter) {
        shooter.cooldown = std::max(0.0f, shooter.cooldown - delta_time);
    });
    registry_.each<AttackOrder>([&](core::EntityId id, AttackOrder& order) {
        const core::EntityId target = order.target;
        if (!registry_.is_alive(target)) {
            registry_.remove<AttackOrder>(id);
            return;
        }
        const auto reach = reach_of(id, target);
        if (reach == Reach::TooClose) {
            // It cannot fire this close, nor would walking up help: an ordered attack holds, a
            // guard goes back to guarding (and may pick an enemy it can hit).
            if (!order.chase) {
                registry_.remove<AttackOrder>(id);
            }
            return;
        }
        if (reach == Reach::TooFar) {
            // An enemy it engaged on its own got away: back to guarding, no chase.
            if (!order.chase) {
                registry_.remove<AttackOrder>(id);
                return;
            }
            const TileCoord goal = tile_containing(registry_.get<Position>(target)->point);
            if (order.approach_goal == goal) {
                return;
            }
            order.approach_goal = goal;
            bus_.publish(UnitsApproachRequested{{id}, goal});
            return;
        }
        if (reach && registry_.has<PathFollower>(id)) {
            registry_.remove<PathFollower>(id);
            if (auto* mover = registry_.get<Mover>(id)) {
                mover->direction = {};
            }
        }
        shoot(id, target);
        const auto* inventory = registry_.get<SolidInventory>(id);
        if (!registry_.is_alive(target) || inventory == nullptr ||
            inventory->count(items::Ammo) == 0) {
            registry_.remove<AttackOrder>(id);
        }
    });
}

std::optional<ShootSystem::Reach> ShootSystem::reach_of(core::EntityId shooter_id,
                                                       core::EntityId target) const {
    const auto* from = registry_.get<Position>(shooter_id);
    const auto* to = registry_.get<Position>(target);
    if (from == nullptr || to == nullptr) {
        return std::nullopt;
    }
    const auto weapon = weapon_of(registry_, shooter_id);
    if (!weapon) {
        return std::nullopt;
    }
    const float away = distance(from->point, to->point);
    if (away > weapon->range) {
        return Reach::TooFar;
    }
    if (away < weapon->min_range) {
        return Reach::TooClose;
    }
    return Reach::InRange;
}

bool ShootSystem::is_moving(core::EntityId id) const {
    const auto* drive = registry_.get<Drive>(id);
    return drive != nullptr && length(drive->strategy->velocity()) > StandingSpeed;
}

void ShootSystem::shoot(core::EntityId shooter_id, core::EntityId target) {
    auto* shooter = registry_.get<Shooter>(shooter_id);
    auto* inventory = registry_.get<SolidInventory>(shooter_id);
    const auto* from = registry_.get<Position>(shooter_id);
    const auto* to = registry_.get<Position>(target);
    if (shooter == nullptr || inventory == nullptr || from == nullptr || to == nullptr ||
        shooter_id == target || shooter->cooldown > 0.0f || inventory->count(items::Ammo) == 0) {
        return;
    }
    // Nobody fires from a seat, and an empty vehicle has nobody to fire it.
    if (registry_.has<Passenger>(shooter_id) ||
        (registry_.has<Vehicle>(shooter_id) && !is_crewed(registry_, shooter_id))) {
        return;
    }
    if (reach_of(shooter_id, target) != Reach::InRange) {
        return;
    }
    const auto weapon = weapon_of(registry_, shooter_id);
    if (weapon->fires_stationary && is_moving(shooter_id)) {
        return;
    }
    inventory->remove(items::Ammo, 1);
    shooter->cooldown = weapon->cooldown;
    const bool hit = roll_() < hit_chance(*weapon, shooter->experience);
    ++shooter->experience;
    bus_.publish(ShotFired{shooter_id, target, hit});
    if (!hit) {
        return;
    }
    if (weapon->blast_radius <= 0.0f) {
        damage(target, weapon->damage);
        return;
    }
    // The shell bursts on the target: everything within the blast is hurt, not only it.
    const WorldPoint impact = to->point;
    std::vector<core::EntityId> caught;
    registry_.each<Health>([&](core::EntityId id, Health&) {
        const auto* at = registry_.get<Position>(id);
        if (id == shooter_id || at == nullptr || registry_.has<Passenger>(id) ||
            distance(at->point, impact) > weapon->blast_radius) {
            return;
        }
        caught.push_back(id);
    });
    for (const core::EntityId id : caught) {
        damage(id, weapon->damage);
    }
}

void ShootSystem::damage(core::EntityId target, int amount) {
    auto* health = registry_.get<Health>(target);
    if (health == nullptr) {
        return;
    }
    health->current -= amount;
    if (health->current > 0) {
        return;
    }
    if (registry_.has<TrainingTarget>(target)) {
        health->current = MaxHealth;
        return;
    }
    registry_.destroy(target);
}

} // namespace world
