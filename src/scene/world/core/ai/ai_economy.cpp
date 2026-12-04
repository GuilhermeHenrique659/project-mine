#include "scene/world/core/ai/ai_economy.hpp"

#include <cstdlib>

#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/build_rules.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/pathfinding/pathfinder.hpp"

namespace world {

namespace {

bool holds(const SolidInventory* inventory, const std::vector<ItemStack>& cost) {
    if (inventory == nullptr) {
        return false;
    }
    for (const ItemStack& stack : cost) {
        if (inventory->count(stack.item) < stack.count) {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<TileCoord> nearest_site(const core::Registry& registry, const Terrain& terrain,
                                      const Construction& construction, FactionId faction,
                                      TileCoord near, int radius, const SiteFilter& accept) {
    for (int ring = 0; ring <= radius; ++ring) {
        for (int dy = -ring; dy <= ring; ++dy) {
            for (int dx = -ring; dx <= ring; ++dx) {
                if (std::abs(dx) != ring && std::abs(dy) != ring) {
                    continue;
                }
                const TileCoord tile{near.x + dx, near.y + dy};
                // The filter is cheap: it goes first.
                if ((!accept || accept(tile)) &&
                    can_place(registry, construction, tile, terrain, faction) == BuildResult::Ok) {
                    return tile;
                }
            }
        }
    }
    return std::nullopt;
}

bool can_walk_to(const core::Registry& registry, const Terrain& terrain, core::EntityId from,
                 TileCoord to) {
    const Building* start = registry.get<Building>(from);
    if (start == nullptr) {
        return false;
    }
    const BlockedFn is_blocked = [&](TileCoord tile) {
        const core::EntityId occupant = building_at(registry, tile);
        if (occupant != 0) {
            return occupant != from;
        }
        return terrain.tile_at(tile) == TileType::Water;
    };
    return find_path(start->tile, to, is_blocked).has_value();
}

bool ai_pays_from(const core::Registry& registry, FactionId faction, core::EntityId entity) {
    if (owner_of(registry, entity) != faction) {
        return false;
    }
    return registry.has<AiCommander>(entity) ||
           (registry.has<Building>(entity) && !registry.has<ConstructionSite>(entity));
}

core::EntityId ai_payer(const core::Registry& registry, FactionId faction,
                        const std::vector<ItemStack>& cost) {
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<AiCommander>(entity.id) && owner_of(registry, entity.id) == faction &&
            holds(registry.get<SolidInventory>(entity.id), cost)) {
            return entity.id;
        }
    }
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<Building>(entity.id) && !registry.has<ConstructionSite>(entity.id) &&
            owner_of(registry, entity.id) == faction &&
            holds(registry.get<SolidInventory>(entity.id), cost)) {
            return entity.id;
        }
    }
    return 0;
}

} // namespace world
