#include "scene/world/core/ai/ai_military.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/territory_claim.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

namespace {

// Whether `id` is a finished building of another faction than `faction` that claims territory.
bool is_target(const core::Registry& registry, FactionId faction, core::EntityId id) {
    if (!registry.is_alive(id) || registry.has<ConstructionSite>(id) || !registry.has<TerritoryClaim>(id)) {
        return false;
    }
    const FactionId owner = owner_of(registry, id);
    return registry.has<Building>(id) && owner != NoFaction && owner != faction;
}

bool is_known_target(const core::Registry& registry, FactionId faction, core::EntityId id,
                     const FogOfWar* fog) {
    return is_target(registry, faction, id) && (fog == nullptr || fog->knows(registry, faction, id));
}

// Whether the territory (or footprint) of the finished claiming building `id` holds `tile`.
bool covers(const core::Registry& registry, core::EntityId id, TileCoord tile) {
    const Building& building = *registry.get<Building>(id);
    const TileCoord middle = building_centre(building);
    const int radius = registry.get<TerritoryClaim>(id)->radius;
    if (std::abs(tile.x - middle.x) <= radius && std::abs(tile.y - middle.y) <= radius) {
        return true;
    }
    return tile.x >= building.tile.x && tile.x < building.tile.x + building.size.width &&
           tile.y >= building.tile.y && tile.y < building.tile.y + building.size.height;
}

} // namespace

TileCoord building_centre(const Building& building) {
    return {building.tile.x + building.size.width / 2, building.tile.y + building.size.height / 2};
}

std::vector<core::EntityId> armed_soldiers(const core::Registry& registry, FactionId faction) {
    std::vector<core::EntityId> soldiers;
    for (const core::Entity& entity : registry.entities()) {
        const core::EntityId id = entity.id;
        const auto* carried = registry.get<SolidInventory>(id);
        if (!registry.has<Soldier>(id) || carried == nullptr || registry.has<Passenger>(id) ||
            owner_of(registry, id) != faction || carried->count(items::Weapon) == 0 ||
            carried->count(items::Ammo) == 0) {
            continue;
        }
        soldiers.push_back(id);
    }
    std::sort(soldiers.begin(), soldiers.end());
    return soldiers;
}

std::vector<core::EntityId> attack_group(const std::vector<core::EntityId>& armed, int attack_army,
                                         int home_guard) {
    if (armed.size() < static_cast<std::size_t>(attack_army)) {
        return {};
    }
    return {armed.begin() + home_guard, armed.end()};
}

core::EntityId nearest_target(const core::Registry& registry, FactionId faction, TileCoord from,
                              const FogOfWar* fog) {
    core::EntityId best = 0;
    float best_distance = std::numeric_limits<float>::max();
    for (const core::Entity& entity : registry.entities()) {
        if (!is_known_target(registry, faction, entity.id, fog)) {
            continue;
        }
        const TileCoord centre = building_centre(*registry.get<Building>(entity.id));
        const float away = std::hypot(static_cast<float>(centre.x - from.x), static_cast<float>(centre.y - from.y));
        if (away < best_distance) {
            best_distance = away;
            best = entity.id;
        }
    }
    return best;
}

core::EntityId choose_target(const core::Registry& registry, FactionId faction, TileCoord from,
                             core::EntityId preferred, const FogOfWar* fog) {
    return is_known_target(registry, faction, preferred, fog) ? preferred
                                                              : nearest_target(registry, faction, from, fog);
}

core::EntityId blocking_building(const core::Registry& registry, FactionId faction, TileCoord tile) {
    // Buildings in ascending id, as compute_claims() takes them: the first to cover the tile holds it.
    for (const core::Entity& entity : registry.entities()) {
        const core::EntityId id = entity.id;
        if (registry.has<ConstructionSite>(id) || !registry.has<TerritoryClaim>(id) ||
            !registry.has<Building>(id) || owner_of(registry, id) == NoFaction ||
            !covers(registry, id, tile)) {
            continue;
        }
        return owner_of(registry, id) == faction ? 0 : id;
    }
    return 0;
}

} // namespace world
