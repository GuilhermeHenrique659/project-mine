#include "scene/world/core/systems/augment_system.hpp"

#include <utility>
#include <vector>

#include "scene/world/core/approach.hpp"
#include "scene/world/core/components/building.hpp"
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

bool is_powered(const core::Registry& registry, core::EntityId facility) {
    const auto* power = registry.get<PowerConsumer>(facility);
    return power == nullptr || power->powered();
}

void pay(SolidInventory& stock, Augment augment) {
    for (const ItemStack& stack : augment_spec(augment).cost) {
        stock.remove(stack.item, stack.count);
    }
}

} // namespace

bool can_afford_augment(const SolidInventory& stock, Augment augment) {
    for (const ItemStack& stack : augment_spec(augment).cost) {
        if (stock.count(stack.item) < stack.count) {
            return false;
        }
    }
    return true;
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
          })) {}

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
        registry_.remove<PathFollower>(id);
        registry_.add(id, AugmentOrder{request.facility, 0.0f});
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
        if (!is_finished_augmenter(registry_, order.facility) ||
            distance_to_building(registry_, order.facility, position.point) > AugmentReach) {
            done.push_back(id);
            return;
        }
        if (!is_powered(registry_, order.facility)) {
            return;
        }
        order.elapsed += delta_time;
        if (order.elapsed < AugmentSeconds) {
            return;
        }
        done.push_back(id);
        const auto* skills = registry_.get<PassiveSkills>(id);
        const auto next = skills != nullptr ? next_augment(*skills) : std::nullopt;
        auto& stock = *registry_.get<SolidInventory>(order.facility);
        if (!next || !can_afford_augment(stock, *next)) {
            return;
        }
        pay(stock, *next);
        install_augment(registry_, id, *next);
    });
    for (const core::EntityId id : done) {
        registry_.remove<AugmentOrder>(id);
    }
}

} // namespace world
