#pragma once

#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Where `count` AI headquarters stand (their origin tiles): centred on the terrain's AI start
// areas (start_areas()[1..]), at most StartAreaCount - 1 of them. The start area is all grass,
// so a headquarters there stands on dry land.
std::vector<TileCoord> ai_base_sites(const Terrain& terrain, int count);

// How many AI bases a new game has.
inline constexpr int AiBaseCount = StartAreaCount - 1;

// The faction of the first AI base; the next ones take the following numbers.
inline constexpr FactionId FirstAiFaction{2};

// The character of one AI faction (see AiCommander), 0..1.
struct AiTraits {
    FactionId faction = NoFaction;
    float aggressiveness = 0.5f;
    float conservativeness = 0.5f;
};

// The traits of every AI commander, by faction.
std::vector<AiTraits> ai_traits(const core::Registry& registry);

// Founds the AI bases of a new game: for each of ai_base_sites(terrain, count), an AI
// commander (through the factory, so it is saved) of its own faction (FirstAiFaction, then
// the next numbers) holding StartingIronOre, like a new player, and traits drawn from the terrain seed and the faction. Returns the requests for their
// headquarters, one per commander and paid by it, for the caller to publish: the base is
// then built like the player's (the BuildSystem places it, the WorkerSystem brings its
// workers).
std::vector<BuildRequested> start_ai_bases(core::Registry& registry, const EntityFactory& factory,
                                           const Terrain& terrain, int count);

} // namespace world
