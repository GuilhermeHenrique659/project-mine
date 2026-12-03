#include "scene/world/core/territory.hpp"

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/territory_claim.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

std::uint64_t key_of(TileCoord tile) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(tile.x)) << 32) |
           static_cast<std::uint32_t>(tile.y);
}

// The cached map of a tracked registry; `dirty` is set by the hooks.
struct TerritoryCache {
    bool installed = false;
    mutable bool dirty = true;
    mutable ClaimMap map;
};

} // namespace

void ClaimMap::claim(TileCoord tile, FactionId faction) {
    tiles_.emplace(key_of(tile), faction);
}

FactionId ClaimMap::at(TileCoord tile) const {
    const auto found = tiles_.find(key_of(tile));
    return found == tiles_.end() ? NoFaction : found->second;
}

ClaimMap compute_claims(const core::Registry& registry) {
    ClaimMap claims;
    for (const core::Entity& entity : registry.entities()) {
        const core::EntityId id = entity.id;
        const auto* building = registry.get<Building>(id);
        const auto* claim = registry.get<TerritoryClaim>(id);
        const FactionId faction = owner_of(registry, id);
        if (building == nullptr || claim == nullptr || faction == NoFaction ||
            registry.has<ConstructionSite>(id)) {
            continue;
        }
        const TileCoord middle{building->tile.x + building->size.width / 2,
                               building->tile.y + building->size.height / 2};
        for (int y = middle.y - claim->radius; y <= middle.y + claim->radius; ++y) {
            for (int x = middle.x - claim->radius; x <= middle.x + claim->radius; ++x) {
                claims.claim({x, y}, faction);
            }
        }
        for (int dy = 0; dy < building->size.height; ++dy) {
            for (int dx = 0; dx < building->size.width; ++dx) {
                claims.claim({building->tile.x + dx, building->tile.y + dy}, faction);
            }
        }
    }
    return claims;
}

FactionId claimant_at(const core::Registry& registry, TileCoord tile) {
    const TerritoryCache* cache = registry.find_context<TerritoryCache>();
    if (cache == nullptr || !cache->installed) {
        return compute_claims(registry).at(tile);
    }
    if (cache->dirty) {
        cache->map = compute_claims(registry);
        cache->dirty = false;
    }
    return cache->map.at(tile);
}

void track_territory(core::Registry& registry) {
    TerritoryCache& cache = registry.context<TerritoryCache>();
    if (cache.installed) {
        return;
    }
    cache.installed = true;
    const auto invalidate = [&cache](core::EntityId, const auto&) { cache.dirty = true; };
    registry.on_add<Building>(invalidate);
    registry.on_remove<Building>(invalidate);
    registry.on_add<Owner>(invalidate);
    registry.on_remove<Owner>(invalidate);
    registry.on_add<TerritoryClaim>(invalidate);
    registry.on_remove<TerritoryClaim>(invalidate);
    registry.on_add<ConstructionSite>(invalidate);
    registry.on_remove<ConstructionSite>(invalidate);
}

} // namespace world
