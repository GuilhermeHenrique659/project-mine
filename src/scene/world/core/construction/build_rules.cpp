#include "scene/world/core/construction/build_rules.hpp"

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/territory.hpp"

namespace world {

namespace {

// Whether any tile the construction would cover on `origin` is water or taken.
bool footprint_blocked(const core::Registry& registry, const Construction& construction,
                       TileCoord origin, const Terrain& terrain) {
    for (const TileCoord tile : footprint_tiles(Building{{}, origin, construction.size})) {
        if (terrain.tile_at(tile) == TileType::Water || building_at(registry, tile) != 0) {
            return true;
        }
    }
    return false;
}

// Whether any tile the construction would cover on `origin` is claimed by another faction.
bool in_enemy_territory(const core::Registry& registry, const Construction& construction,
                        TileCoord origin, FactionId faction) {
    for (const TileCoord tile : footprint_tiles(Building{{}, origin, construction.size})) {
        const FactionId claimant = claimant_at(registry, tile);
        if (claimant != NoFaction && claimant != faction) {
            return true;
        }
    }
    return false;
}

bool can_pay(const std::vector<ItemStack>& cost, const SolidInventory* payer) {
    for (const ItemStack& stack : cost) {
        if (payer == nullptr || payer->count(stack.item) < stack.count) {
            return false;
        }
    }
    return true;
}

} // namespace

BuildResult check_unlocked(const core::Registry& registry, const Construction& construction,
                           FactionId faction) {
    if (!construction.type) {
        return BuildResult::NotBuildable;
    }
    for (const auto& rule : construction.rules) {
        const BuildResult result = rule->check_unlocked(registry, *construction.type, faction);
        if (result != BuildResult::Ok) {
            return result;
        }
    }
    return BuildResult::Ok;
}

BuildResult can_place(const core::Registry& registry, const Construction& construction,
                      TileCoord tile, const Terrain& terrain, FactionId faction) {
    const BuildResult unlocked = check_unlocked(registry, construction, faction);
    if (unlocked != BuildResult::Ok) {
        return unlocked;
    }
    if (footprint_blocked(registry, construction, tile, terrain)) {
        return BuildResult::TileBlocked;
    }
    if (in_enemy_territory(registry, construction, tile, faction)) {
        return BuildResult::EnemyTerritory;
    }
    for (const auto& rule : construction.rules) {
        const BuildResult result = rule->check_site(terrain, tile);
        if (result != BuildResult::Ok) {
            return result;
        }
    }
    return BuildResult::Ok;
}

BuildResult can_build(const core::Registry& registry, const Construction& construction,
                      TileCoord tile, const Terrain& terrain, FactionId faction,
                      const SolidInventory* payer) {
    const BuildResult placed = can_place(registry, construction, tile, terrain, faction);
    if (placed != BuildResult::Ok) {
        return placed;
    }
    return can_pay(construction.cost, payer) ? BuildResult::Ok : BuildResult::NotEnoughResources;
}

BuildResult build(core::Registry& registry, const EntityFactory& factory,
                  const Construction& construction, TileCoord tile, const Terrain& terrain,
                  core::EntityId payer) {
    SolidInventory* inventory = registry.get<SolidInventory>(payer);
    const BuildResult result =
        can_build(registry, construction, tile, terrain, owner_of(registry, payer), inventory);
    if (result != BuildResult::Ok) {
        return result;
    }
    for (const ItemStack& stack : construction.cost) {
        inventory->remove(stack.item, stack.count);
    }
    const auto id = factory.spawn(registry, BuildingArchetype, construction.name);
    make_building(registry, *id, construction, tile);
    inherit_owner(registry, *id, payer);
    return BuildResult::Ok;
}

} // namespace world
