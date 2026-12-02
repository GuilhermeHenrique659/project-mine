#include "scene/world/core/construction/build_rule.hpp"

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/systems/production_system.hpp"

namespace world {

namespace {

// Whether `faction` has a building of `type` (finished or not).
bool any_of_type(const core::Registry& registry, BuildingType type, FactionId faction) {
    for (const core::Entity& entity : registry.entities()) {
        const Building* building = registry.get<Building>(entity.id);
        if (building != nullptr && building->type == type &&
            owner_of(registry, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

} // namespace

bool has_headquarters(const core::Registry& registry, FactionId faction) {
    return any_of_type(registry, BuildingType::Headquarters, faction);
}

BuildResult BuildRule::check_unlocked(const core::Registry&, BuildingType, FactionId) const {
    return BuildResult::Ok;
}

BuildResult BuildRule::check_site(const Terrain&, TileCoord) const {
    return BuildResult::Ok;
}

BuildResult UniqueRule::check_unlocked(const core::Registry& registry, BuildingType type,
                                       FactionId faction) const {
    return any_of_type(registry, type, faction) ? BuildResult::AlreadyExists : BuildResult::Ok;
}

BuildResult NeedsHeadquartersRule::check_unlocked(const core::Registry& registry,
                                                  BuildingType, FactionId faction) const {
    return has_headquarters(registry, faction) ? BuildResult::Ok : BuildResult::NeedsHeadquarters;
}

BuildResult NeedsOreRule::check_site(const Terrain& terrain, TileCoord tile) const {
    const std::optional<Item> ore = item_from_tile(terrain.tile_at(tile));
    return ore && ore->category == category_ ? BuildResult::Ok : BuildResult::NeedsOre;
}

} // namespace world
