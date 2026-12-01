#include "scene/world/core/ai/ai_bases.hpp"

#include <cmath>
#include <cstdint>
#include <optional>

#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

constexpr float Pi = 3.14159265358979f;
constexpr std::uint64_t RingSalt = 0x3C6EF372FE94F82Bull;

// A number in [0, 1) drawn from the seed (splitmix64).
float unit_from(std::uint64_t seed) {
    std::uint64_t z = seed + RingSalt + 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<float>(z >> 40) / static_cast<float>(1ull << 24);
}

// Whether a headquarters of `size` on `origin`, and the ring of tiles around it (where its
// workers come out), is all grass.
bool is_dry_site(const Terrain& terrain, TileCoord origin, TileSize size) {
    for (int y = origin.y - 1; y <= origin.y + size.height; ++y) {
        for (int x = origin.x - 1; x <= origin.x + size.width; ++x) {
            if (terrain.tile_at({x, y}) != TileType::Grass) {
                return false;
            }
        }
    }
    return true;
}

// The dry site nearest `ideal`, searched square ring by square ring out to
// AiSiteSearchRadius; none when there is none.
std::optional<TileCoord> nearest_dry_site(const Terrain& terrain, TileCoord ideal, TileSize size) {
    const int limit = static_cast<int>(AiSiteSearchRadius);
    for (int ring = 0; ring <= limit; ++ring) {
        for (int dy = -ring; dy <= ring; ++dy) {
            for (int dx = -ring; dx <= ring; ++dx) {
                const bool border = std::abs(dx) == ring || std::abs(dy) == ring;
                const TileCoord origin{ideal.x + dx, ideal.y + dy};
                if (border && is_dry_site(terrain, origin, size)) {
                    return origin;
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace

std::vector<TileCoord> ai_base_sites(const Terrain& terrain, int count) {
    std::vector<TileCoord> sites;
    if (count <= 0) {
        return sites;
    }
    const TileSize size = find_construction(BuildingType::Headquarters)->size;
    const float turn = unit_from(terrain.seed()) * 2.0f * Pi;
    for (int i = 0; i < count; ++i) {
        const float angle = turn + 2.0f * Pi * static_cast<float>(i) / static_cast<float>(count);
        // The ideal spot is the footprint's centre on the ring.
        const TileCoord ideal{
            static_cast<int>(std::round(std::cos(angle) * AiBaseDistance)) - size.width / 2,
            static_cast<int>(std::round(std::sin(angle) * AiBaseDistance)) - size.height / 2};
        if (const auto site = nearest_dry_site(terrain, ideal, size)) {
            sites.push_back(*site);
        }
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
