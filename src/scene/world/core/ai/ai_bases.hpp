#pragma once

#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// How far (in tiles) from the spawn each AI base is founded: well beyond the player's
// starting area (StartingAreaRadius), so the big scattered ore nodes in between are what the
// bases compete for.
inline constexpr float AiBaseDistance = 160.0f;

// How far (in tiles) around its ideal spot a base may move to find dry land.
inline constexpr float AiSiteSearchRadius = 40.0f;

// The least distance (in tiles) between two AI bases.
inline constexpr float MinAiBaseGap = 100.0f;

// Where `count` AI headquarters stand (their origin tiles): spread evenly around the spawn at
// AiBaseDistance, the ring turned by an angle drawn from the terrain's seed, each moved to the
// nearest spot within AiSiteSearchRadius whose footprint and the ring of tiles around it are
// all grass (no water, no ore). The same seed always gives the same sites. A spot with no
// such site nearby is left out, so fewer may come back.
std::vector<TileCoord> ai_base_sites(const Terrain& terrain, int count);

// How many AI bases a new game has.
inline constexpr int AiBaseCount = 3;

// The faction of the first AI base; the next ones take the following numbers.
inline constexpr FactionId FirstAiFaction{2};

// Founds the AI bases of a new game: for each of ai_base_sites(terrain, count), an AI
// commander (through the factory, so it is saved) of its own faction (FirstAiFaction, then
// the next numbers) holding StartingIronOre, like a new player. Returns the requests for their
// headquarters, one per commander and paid by it, for the caller to publish: the base is
// then built like the player's (the BuildSystem places it, the WorkerSystem brings its
// workers).
std::vector<BuildRequested> start_ai_bases(core::Registry& registry, const EntityFactory& factory,
                                           const Terrain& terrain, int count);

} // namespace world
