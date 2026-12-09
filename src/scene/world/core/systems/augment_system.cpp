#include "scene/world/core/systems/augment_system.hpp"

#include <utility>
#include <vector>

#include "scene/world/core/approach.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/selection.hpp"

namespace world {

namespace {

bool is_finished_augmenter(const core::Registry& registry, core::EntityId facility) {
    return registry.has<Building>(facility) && registry.has<Augmenter>(facility) &&
           !registry.has<ConstructionSite>(facility) && registry.has<SolidInventory>(facility);
}

// Whether a unit at `point` stands within reach of its order's finished facility.
bool at_facility(const core::Registry& registry, const AugmentOrder& order, WorldPoint point) {
    return is_finished_augmenter(registry, order.facility) &&
           distance_to_building(registry, order.facility, point) <= AugmentReach;
}

void pay(SolidInventory& stock, Augment augment) {
    for (const ItemStack& stack : augment_spec(augment).cost) {
        stock.remove(stack.item, stack.count);
    }
}

} // namespace

bool augmenter_powered(const core::Registry& registry, core::EntityId facility) {
    const auto* power = registry.get<PowerConsumer>(facility);
    return power == nullptr || power->powered();
}

bool can_afford_augment(const SolidInventory& stock, Augment augment) {
    for (const ItemStack& stack : augment_spec(augment).cost) {
        if (stock.count(stack.item) < stack.count) {
            return false;
        }
    }
    return true;
}

core::EntityId augmenting_unit(const core::Registry& registry, FactionId faction) {
    for (const core::Entity& entity : registry.entities()) {
        const auto* order = registry.get<AugmentOrder>(entity.id);
        const auto* position = registry.get<Position>(entity.id);
        if (order == nullptr || position == nullptr || !order->chosen_there || registry.has<PathFollower>(entity.id) ||
            owner_of(registry, entity.id) != faction || !at_facility(registry, *order, position->point)) {
            continue;
        }
        return entity.id;
    }
    return 0;
}

AugmentSystem::AugmentSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain)
    : registry_(registry),
      terrain_(terrain),
      subscription_(event::subscribe_scoped<UnitsAugmentRequested>(
          bus, [this](const UnitsAugmentRequested& request) { order(request); })),
      move_subscription_(event::subscribe_scoped<UnitsMoveRequested>(
          bus, [this](const UnitsMoveRequested& request) {
              for (const core::EntityId id : request.units) {
                  registry_.remove<AugmentOrder>(id);
              }
          })),
      attack_subscription_(event::subscribe_scoped<UnitsAttackRequested>(
          bus, [this](const UnitsAttackRequested& request) {
              for (const core::EntityId id : request.units) {
                  registry_.remove<AugmentOrder>(id);
              }
          })),
      choice_subscription_(event::subscribe_scoped<AugmentChoiceRequested>(
          bus, [this](const AugmentChoiceRequested& request) { choose(request); })),
      cancel_subscription_(event::subscribe_scoped<AugmentCancelRequested>(
          bus, [this](const AugmentCancelRequested& request) { registry_.remove<AugmentOrder>(request.unit); })) {}

void AugmentSystem::choose(const AugmentChoiceRequested& request) {
    auto* order = registry_.get<AugmentOrder>(request.unit);
    const auto* skills = registry_.get<PassiveSkills>(request.unit);
    if (order == nullptr || order->augment || skills == nullptr ||
        skills->has(augment_spec(request.augment).skill.name) ||
        !is_finished_augmenter(registry_, order->facility) ||
        !can_afford_augment(*registry_.get<SolidInventory>(order->facility), request.augment)) {
        return;
    }
    order->augment = request.augment;
    order->elapsed = 0.0f;
}

void AugmentSystem::order(const UnitsAugmentRequested& request) {
    if (!registry_.has<Building>(request.facility) || !registry_.has<Augmenter>(request.facility)) {
        return;
    }
    for (const core::EntityId id : request.units) {
        const auto* position = registry_.get<Position>(id);
        const auto* skills = registry_.get<PassiveSkills>(id);
        if (position == nullptr || skills == nullptr || !registry_.has<Soldier>(id) || !takes_orders(registry_, id) ||
            !same_faction(registry_, id, request.facility) || !next_augment(*skills)) {
            continue;
        }
        const WorldPoint point = position->point;
        // Going to the facility ends whatever it was doing: an attack would keep it in place.
        registry_.remove<PathFollower>(id);
        registry_.remove<AttackOrder>(id);
        registry_.remove<ResupplyOrder>(id);
        // The player's soldiers wait there for a choice; the AI's get the next in order.
        registry_.add(id, AugmentOrder{request.facility, 0.0f,
                                       request.choose ? std::nullopt : next_augment(*skills), request.choose});
        if (distance_to_building(registry_, request.facility, point) <= AugmentReach) {
            continue;
        }
        // update() drops the order of a soldier that has no path and stays out of reach.
        if (auto path = path_beside(registry_, terrain_, point, request.facility)) {
            registry_.add(id, PathFollower{std::move(*path)});
        }
    }
}

void AugmentSystem::update(float delta_time) {
    std::vector<core::EntityId> done;
    registry_.each<AugmentOrder, Position>([&](core::EntityId id, AugmentOrder& order, const Position& position) {
        if (registry_.has<PathFollower>(id)) {
            return;
        }
        if (!at_facility(registry_, order, position.point)) {
            done.push_back(id);
            return;
        }
        if (!order.augment || !augmenter_powered(registry_, order.facility)) {
            return;
        }
        order.elapsed += delta_time;
        if (order.elapsed < AugmentSeconds) {
            return;
        }
        const Augment augment = *order.augment;
        // The player's soldier stays there for the next choice; the AI's leaves.
        if (order.chosen_there) {
            order.augment.reset();
            order.elapsed = 0.0f;
        } else {
            done.push_back(id);
        }
        const auto* skills = registry_.get<PassiveSkills>(id);
        auto& stock = *registry_.get<SolidInventory>(order.facility);
        if (skills == nullptr || skills->has(augment_spec(augment).skill.name) || !can_afford_augment(stock, augment)) {
            return;
        }
        pay(stock, augment);
        install_augment(registry_, id, augment);
    });
    for (const core::EntityId id : done) {
        registry_.remove<AugmentOrder>(id);
    }
}

} // namespace world
