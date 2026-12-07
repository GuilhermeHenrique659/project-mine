#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Side of a fog chunk, in tiles: the map is split in ChunkSize x ChunkSize squares and each
// faction sees, remembers or ignores a whole chunk at once.
inline constexpr int ChunkSize = 16;

struct ChunkCoord {
    int x = 0;
    int y = 0;

    bool operator==(const ChunkCoord&) const = default;
};

// The chunk holding `tile` (floor division, so tile -1 is in chunk -1).
ChunkCoord chunk_of(TileCoord tile);

// What a faction knows of a chunk.
enum class ChunkVisibility {
    Unknown,  // never seen: no terrain, resources or buildings
    Explored, // seen before: the terrain and the buildings as they were when last seen
    Visible,  // the faction has a unit or a building there: everything, live
};

// A building as a faction last saw it in an explored chunk.
struct SeenBuilding {
    core::EntityId id = 0;
    BuildingType type = BuildingType::Headquarters;
    TileCoord tile{};
    TileSize size{};
    FactionId owner = NoFaction;
    bool site = false; // still a construction site then
};

// The fog of war of every faction. update() recomputes from the registry which chunks each
// faction sees now; a chunk it stops seeing becomes Explored and keeps a snapshot of the
// buildings on it at that moment. Raylib-free.
class FogOfWar {
public:
    void update(const core::Registry& registry);

    ChunkVisibility visibility(FactionId faction, ChunkCoord chunk) const;
    ChunkVisibility visibility_at(FactionId faction, TileCoord tile) const {
        return visibility(faction, chunk_of(tile));
    }

    // Whether `faction` sees entity `id` now: it stands on a visible chunk, or for a
    // building, any chunk of its footprint is visible. False for an entity with no place.
    bool sees(const core::Registry& registry, FactionId faction, core::EntityId id) const;

    // Whether `faction` knows of entity `id`: sees() it, or remembers it (a building in the
    // snapshot of an explored chunk it covers).
    bool knows(const core::Registry& registry, FactionId faction, core::EntityId id) const;

    // The centre tile of the unknown chunk nearest `from` (by rings of chunks, up to
    // `max_rings` away), leaving out the chunks holding a tile of `skip`; none when every
    // chunk in reach is known.
    std::optional<TileCoord> nearest_unknown(FactionId faction, TileCoord from,
                                             const std::vector<TileCoord>& skip,
                                             int max_rings) const;

    // The buildings `faction` remembers on an explored chunk (empty otherwise). A building
    // over several chunks is listed in each of them.
    const std::vector<SeenBuilding>& remembered(FactionId faction, ChunkCoord chunk) const;

    // The factions that have seen at least one chunk.
    std::vector<FactionId> factions() const;
    // Every chunk `faction` has seen (explored or visible), for the save.
    std::vector<ChunkCoord> known_chunks(FactionId faction) const;
    // Marks a chunk explored with nothing remembered on it (a loaded save).
    void mark_explored(FactionId faction, ChunkCoord chunk);

private:
    struct ChunkMemory {
        bool visible = false;
        std::vector<SeenBuilding> buildings;
    };
    using Chunks = std::unordered_map<std::uint64_t, ChunkMemory>;

    std::unordered_map<FactionId, Chunks> factions_;
};

} // namespace world
