#include "scene/world/core/ai/ai_bases.hpp"

#include <algorithm>
#include <cstdint>
#include <map>

#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

// SplitMix64 of the seed and the faction, then of the trait: a value in [0, 1).
float draw_trait(std::uint64_t seed, std::uint16_t faction, std::uint64_t trait) {
    std::uint64_t value = seed ^ (0x9E3779B97F4A7C15ull * (faction + 1)) ^ (0xD1B54A32D192ED03ull * (trait + 1));
    value += 0x9E3779B97F4A7C15ull;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
    value ^= value >> 31;
    return static_cast<float>(value >> 40) / static_cast<float>(1u << 24);
}

} // namespace

std::vector<AiTraits> ai_traits(const core::Registry& registry) {
    std::map<FactionId, AiTraits> by_faction;
    for (const core::Entity& entity : registry.entities()) {
        const AiCommander* commander = registry.get<AiCommander>(entity.id);
        if (commander == nullptr) {
            continue;
        }
        const FactionId faction = owner_of(registry, entity.id);
        by_faction[faction] = {faction, commander->aggressiveness, commander->conservativeness};
    }
    std::vector<AiTraits> traits;
    for (const auto& [faction, entry] : by_faction) {
        traits.push_back(entry);
    }
    return traits;
}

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
        set_owner(registry, *commander, static_cast<FactionId>(faction));
        if (auto* traits = registry.get<AiCommander>(*commander)) {
            traits->aggressiveness = draw_trait(terrain.seed(), faction, 0);
            traits->conservativeness = draw_trait(terrain.seed(), faction, 1);
        }
        ++faction;
        registry.get<SolidInventory>(*commander)->add(items::IronOre, StartingIronOre);
        requests.push_back({BuildingType::Headquarters, site, *commander});
    }
    return requests;
}

} // namespace world
