#include "scene/world/core/fog/fog_of_war.hpp"

#include <algorithm>
#include <cstdlib>
#include <unordered_set>

#include "scene/world/core/components/position.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

int floor_div(int value, int divisor) {
    const int quotient = value / divisor;
    return (value % divisor != 0 && value < 0) ? quotient - 1 : quotient;
}

std::uint64_t key_of(ChunkCoord chunk) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(chunk.x)) << 32) |
           static_cast<std::uint32_t>(chunk.y);
}

ChunkCoord chunk_from_key(std::uint64_t key) {
    return {static_cast<int>(static_cast<std::uint32_t>(key >> 32)),
            static_cast<int>(static_cast<std::uint32_t>(key))};
}

// Calls `visit` with the key of every chunk the footprint overlaps.
template <typename Visit>
void for_each_chunk(const Building& building, Visit visit) {
    const ChunkCoord first = chunk_of(building.tile);
    const ChunkCoord last = chunk_of({building.tile.x + building.size.width - 1,
                                      building.tile.y + building.size.height - 1});
    for (int y = first.y; y <= last.y; ++y) {
        for (int x = first.x; x <= last.x; ++x) {
            visit(key_of({x, y}));
        }
    }
}

} // namespace

ChunkCoord chunk_of(TileCoord tile) {
    return {floor_div(tile.x, ChunkSize), floor_div(tile.y, ChunkSize)};
}

void FogOfWar::see_around(std::unordered_set<std::uint64_t>& seen, ChunkCoord first,
                          ChunkCoord last) const {
    for (int y = first.y - sight_chunks_; y <= last.y + sight_chunks_; ++y) {
        for (int x = first.x - sight_chunks_; x <= last.x + sight_chunks_; ++x) {
            seen.insert(key_of({x, y}));
        }
    }
}

void FogOfWar::update(const core::Registry& registry) {
    std::unordered_map<FactionId, std::unordered_set<std::uint64_t>> seen_now;
    std::unordered_map<std::uint64_t, std::vector<SeenBuilding>> buildings;

    for (const core::Entity& entity : registry.entities()) {
        const FactionId owner = owner_of(registry, entity.id);
        if (const auto* building = registry.get<Building>(entity.id)) {
            const SeenBuilding seen{entity.id, building->type, building->tile, building->size,
                                    owner, registry.has<ConstructionSite>(entity.id)};
            for_each_chunk(*building, [&](std::uint64_t key) {
                buildings[key].push_back(seen);
            });
            if (owner != NoFaction) {
                see_around(seen_now[owner], chunk_of(building->tile),
                           chunk_of({building->tile.x + building->size.width - 1,
                                     building->tile.y + building->size.height - 1}));
            }
            continue;
        }
        const auto* position = registry.get<Position>(entity.id);
        if (position == nullptr || owner == NoFaction) {
            continue;
        }
        const ChunkCoord here = chunk_of(tile_containing(position->point));
        see_around(seen_now[owner], here, here);
    }

    for (auto& [faction, chunks] : factions_) {
        const auto visible = seen_now.find(faction);
        for (auto& [key, memory] : chunks) {
            const bool still_seen = visible != seen_now.end() && visible->second.contains(key);
            if (!memory.visible || still_seen) {
                continue;
            }
            // Left behind: remember the chunk as it is now.
            memory.visible = false;
            const auto here = buildings.find(key);
            memory.buildings = here == buildings.end() ? std::vector<SeenBuilding>{} : here->second;
        }
    }
    for (const auto& [faction, keys] : seen_now) {
        Chunks& chunks = factions_[faction];
        for (const std::uint64_t key : keys) {
            ChunkMemory& memory = chunks[key];
            memory.visible = true;
            memory.buildings.clear();
        }
    }
}

ChunkVisibility FogOfWar::visibility(FactionId faction, ChunkCoord chunk) const {
    const auto chunks = factions_.find(faction);
    if (chunks == factions_.end()) {
        return ChunkVisibility::Unknown;
    }
    const auto memory = chunks->second.find(key_of(chunk));
    if (memory == chunks->second.end()) {
        return ChunkVisibility::Unknown;
    }
    return memory->second.visible ? ChunkVisibility::Visible : ChunkVisibility::Explored;
}

bool FogOfWar::sees(const core::Registry& registry, FactionId faction, core::EntityId id) const {
    if (const auto* building = registry.get<Building>(id)) {
        bool seen = false;
        for_each_chunk(*building, [&](std::uint64_t key) {
            seen = seen || visibility(faction, chunk_from_key(key)) == ChunkVisibility::Visible;
        });
        return seen;
    }
    const auto* position = registry.get<Position>(id);
    if (position == nullptr) {
        return false;
    }
    return visibility_at(faction, tile_containing(position->point)) == ChunkVisibility::Visible;
}

bool FogOfWar::knows(const core::Registry& registry, FactionId faction, core::EntityId id) const {
    if (sees(registry, faction, id)) {
        return true;
    }
    const auto* building = registry.get<Building>(id);
    if (building == nullptr) {
        return false;
    }
    bool remembered_here = false;
    for_each_chunk(*building, [&](std::uint64_t key) {
        for (const SeenBuilding& seen : remembered(faction, chunk_from_key(key))) {
            remembered_here = remembered_here || seen.id == id;
        }
    });
    return remembered_here;
}

std::optional<TileCoord> FogOfWar::nearest_unknown(FactionId faction, TileCoord from,
                                                   const std::vector<TileCoord>& skip,
                                                   int max_rings) const {
    std::unordered_set<std::uint64_t> skipped;
    for (const TileCoord tile : skip) {
        skipped.insert(key_of(chunk_of(tile)));
    }
    const ChunkCoord start = chunk_of(from);
    constexpr int Half = ChunkSize / 2;
    for (int ring = 0; ring <= max_rings; ++ring) {
        // The nearest unknown chunk of this ring, by the distance of its centre.
        std::optional<TileCoord> best;
        long long best_distance = 0;
        for (int dy = -ring; dy <= ring; ++dy) {
            for (int dx = -ring; dx <= ring; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != ring) {
                    continue;
                }
                const ChunkCoord chunk{start.x + dx, start.y + dy};
                if (skipped.contains(key_of(chunk)) ||
                    visibility(faction, chunk) != ChunkVisibility::Unknown) {
                    continue;
                }
                const TileCoord centre{chunk.x * ChunkSize + Half, chunk.y * ChunkSize + Half};
                const long long away = 1LL * (centre.x - from.x) * (centre.x - from.x) +
                                       1LL * (centre.y - from.y) * (centre.y - from.y);
                if (!best || away < best_distance) {
                    best = centre;
                    best_distance = away;
                }
            }
        }
        if (best) {
            return best;
        }
    }
    return std::nullopt;
}

const std::vector<SeenBuilding>& FogOfWar::remembered(FactionId faction, ChunkCoord chunk) const {
    static const std::vector<SeenBuilding> none;
    const auto chunks = factions_.find(faction);
    if (chunks == factions_.end()) {
        return none;
    }
    const auto memory = chunks->second.find(key_of(chunk));
    if (memory == chunks->second.end() || memory->second.visible) {
        return none;
    }
    return memory->second.buildings;
}

std::vector<FactionId> FogOfWar::factions() const {
    std::vector<FactionId> factions;
    for (const auto& [faction, chunks] : factions_) {
        factions.push_back(faction);
    }
    return factions;
}

std::vector<ChunkCoord> FogOfWar::known_chunks(FactionId faction) const {
    std::vector<ChunkCoord> known;
    const auto chunks = factions_.find(faction);
    if (chunks == factions_.end()) {
        return known;
    }
    for (const auto& [key, memory] : chunks->second) {
        known.push_back(chunk_from_key(key));
    }
    return known;
}

void FogOfWar::mark_explored(FactionId faction, ChunkCoord chunk) {
    factions_[faction].try_emplace(key_of(chunk));
}

} // namespace world
