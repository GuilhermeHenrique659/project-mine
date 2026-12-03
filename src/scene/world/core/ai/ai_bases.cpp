#include "scene/world/core/ai/ai_bases.hpp"

#include <algorithm>
#include <cstdint>

#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

std::vector<TileCoord> ai_base_sites(const Terrain& terrain, int count) {
    std::vector<TileCoord> sites;
    const TileSize size = find_construction(BuildingType::Headquarters)->size;
    const int bases = std::min(count, StartAreaCount - 1);
    for (int i = 1; i <= bases; ++i) {
        const TileCoord centre = terrain.start_areas()[static_cast<std::size_t>(i)];
        sites.push_back({centre.x - size.width / 2, centre.y - size.height / 2});
    }
    return sites;
}

std::vector<BuildRequested> start_ai_bases(core::Registry& registry, const EntityFactory& factory,
                                           const Terrain& terrain, int count) {
    std::vector<BuildRequested> requests;
    auto faction = static_cast<std::uint16_t>(FirstAiFaction);
    for (const TileCoord site : ai_base_sites(terrain, count)) {
        const auto commander = factory.spawn(registry, AiCommanderArchetype, "AI Commander");
        if (!commander) {
            break;
        }
        set_owner(registry, *commander, static_cast<FactionId>(faction++));
        registry.get<SolidInventory>(*commander)->add(items::IronOre, StartingIronOre);
        requests.push_back({BuildingType::Headquarters, site, *commander});
    }
    return requests;
}

} // namespace world
