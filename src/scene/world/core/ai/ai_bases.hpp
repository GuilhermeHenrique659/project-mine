#pragma once

#include <array>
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

// How far (in tiles) from its headquarters a base wants iron, copper and coal its workers can
// walk to.
inline constexpr float AiBaseOreRadius = 150.0f;

// How many nodes of each ore a base site is checked against (the nearest ones).
inline constexpr int AiOreNodesTried = 2;

// The distances (in tiles from the spawn) and turns a base may move to from its ideal spot to
// find one supplied with ore: up to AiSiteTurns steps of AiSiteTurnStep radians either way.
inline constexpr std::array<float, 3> AiBaseRings{AiBaseDistance, AiBaseDistance - 30.0f,
                                                  AiBaseDistance + 30.0f};
inline constexpr int AiSiteTurns = 5;
inline constexpr float AiSiteTurnStep = 0.1f;

// Where `count` AI headquarters stand (their origin tiles): spread evenly around the spawn
// (the ring turned by an angle drawn from the terrain's seed), each on a spot whose footprint
// and the ring of tiles around it are all grass (the nearest such spot, within
// AiSiteSearchRadius, to a point of a ring), at least MinAiBaseGap from the bases before it.
// Around its ideal point a base tries the rings of AiBaseRings and turns of up to
// AiSiteTurns * AiSiteTurnStep, and takes the first spot from which workers can walk (around
// water) to iron, copper and coal within AiBaseOreRadius; when none can, the spot that
// reaches the most (iron counting most). The same seed always gives the same sites. A base
// with no dry spot at all is left out, so fewer may come back.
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
