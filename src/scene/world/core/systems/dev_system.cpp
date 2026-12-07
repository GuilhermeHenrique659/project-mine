#include "scene/world/core/systems/dev_system.hpp"

#include <algorithm>
#include <vector>

#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/spawn.hpp"
#include "scene/world/core/systems/build_system.hpp"

namespace world {

FactionId rival_faction(const core::Registry& registry, FactionId faction) {
    auto highest = static_cast<std::uint16_t>(faction);
    auto highest_other = static_cast<std::uint16_t>(NoFaction);
    for (const core::Entity& entity : registry.entities()) {
        const FactionId owner = owner_of(registry, entity.id);
        if (owner == faction || owner == NoFaction) {
            continue;
        }
        if (registry.has<AiCommander>(entity.id)) {
            return owner;
        }
        highest = std::max(highest, static_cast<std::uint16_t>(owner));
        highest_other = std::max(highest_other, static_cast<std::uint16_t>(owner));
    }
    // Without an AI, every enemy spawn joins the same side: the one already out there.
    if (static_cast<FactionId>(highest_other) != NoFaction) {
        return static_cast<FactionId>(highest_other);
    }
    return static_cast<FactionId>(highest + 1);
}

namespace {

// A weapon and a full stack of Ammo, so a spawned soldier can fight at once.
void arm(core::Registry& registry, core::EntityId soldier) {
    auto* inventory = registry.get<SolidInventory>(soldier);
    if (inventory == nullptr) {
        return;
    }
    inventory->add(items::Weapon, 1);
    inventory->add(items::Ammo, items::Ammo.max_stack);
}

} // namespace

DevSystem::DevSystem(core::Registry& registry, event::EventBus& bus, const EntityFactory& factory,
                     const Terrain& terrain)
    : registry_(registry),
      bus_(bus),
      factory_(factory),
      terrain_(terrain),
      items_subscription_(event::subscribe_scoped<DevItemsRequested>(
          bus, [this](const DevItemsRequested& request) { add_items(request); })),
      spawn_subscription_(event::subscribe_scoped<DevSpawnRequested>(
          bus, [this](const DevSpawnRequested& request) { spawn(request); })),
      heal_subscription_(event::subscribe_scoped<DevHealRequested>(
          bus, [this](const DevHealRequested& request) { heal(request); })),
      god_mode_subscription_(event::subscribe_scoped<DevGodModeRequested>(
          bus, [this](const DevGodModeRequested& request) { set_god_mode(request); })),
      construction_subscription_(event::subscribe_scoped<DevFinishConstructionRequested>(
          bus, [this](const DevFinishConstructionRequested& request) {
              finish_construction(request);
          })),
      personality_subscription_(event::subscribe_scoped<DevAiPersonalityRequested>(
          bus, [this](const DevAiPersonalityRequested& request) { set_ai_personality(request); })) {}

void DevSystem::set_ai_personality(const DevAiPersonalityRequested& request) {
    registry_.each<AiCommander>([&](core::EntityId id, AiCommander& commander) {
        if (owner_of(registry_, id) != request.faction) {
            return;
        }
        commander.aggressiveness = std::clamp(request.aggressiveness, 0.0f, 1.0f);
        commander.conservativeness = std::clamp(request.conservativeness, 0.0f, 1.0f);
    });
}

void DevSystem::add_items(const DevItemsRequested& request) {
    auto* inventory = registry_.get<SolidInventory>(request.target);
    if (inventory == nullptr || request.count <= 0) {
        return;
    }
    inventory->add(item_of(request.item), request.count);
}

void DevSystem::spawn(const DevSpawnRequested& request) {
    const auto* near = registry_.get<Position>(request.near);
    if (near == nullptr) {
        return;
    }
    // Out on a free tile around the one `near` stands on; on it only when none is free.
    const auto id = factory_.spawn(registry_, request.archetype, request.label);
    if (!id) {
        return;
    }
    WorldPoint point = near->point;
    const Building around{BuildingType::Headquarters, tile_containing(near->point), {1, 1}};
    if (const auto tile =
            spawn_tile(registry_, terrain_, around, body_radius_of(registry_, *id, 0.0f))) {
        point = centre_of(*tile);
    }
    if (auto* position = registry_.get<Position>(*id)) {
        position->point = point;
    }
    set_owner(registry_, *id, request.faction);
    if (registry_.has<Soldier>(*id)) {
        arm(registry_, *id);
    }
    if (!request.crewed || !registry_.has<Vehicle>(*id)) {
        return;
    }
    const auto crew = factory_.spawn(registry_, SoldierArchetype, "Soldier");
    if (!crew) {
        return;
    }
    if (auto* position = registry_.get<Position>(*crew)) {
        position->point = point;
    }
    set_owner(registry_, *crew, request.faction);
    arm(registry_, *crew);
    board(registry_, *id, *crew);
    auto* cargo = registry_.get<SolidInventory>(*id);
    if (registry_.has<MountedWeapon>(*id) && cargo != nullptr) {
        cargo->add(items::Ammo, items::Ammo.max_stack);
    }
}

void DevSystem::heal(const DevHealRequested& request) {
    if (auto* health = registry_.get<Health>(request.target)) {
        health->current = health->max;
    }
}

void DevSystem::set_god_mode(const DevGodModeRequested& request) {
    if (registry_.find(request.target) == nullptr) {
        return;
    }
    if (request.enabled) {
        registry_.add(request.target, Invulnerable{});
        return;
    }
    registry_.remove<Invulnerable>(request.target);
}

void DevSystem::finish_construction(const DevFinishConstructionRequested& request) {
    std::vector<core::EntityId> sites;
    registry_.each<ConstructionSite>([&](core::EntityId id, const ConstructionSite&) {
        if (owner_of(registry_, id) == request.faction) {
            sites.push_back(id);
        }
    });
    for (const core::EntityId site : sites) {
        complete_construction(registry_, bus_, site);
    }
}

} // namespace world
