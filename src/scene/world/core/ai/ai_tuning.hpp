#pragma once

namespace world {

// How an AI plays, in numbers (see brain/ai_brain.hpp).

// Seconds between two decisions of an AI.
inline constexpr float AiThinkInterval = 1.0f;

// How far (in tiles, from its headquarters' centre) an AI looks for ore to claim: far enough
// that each kind of ore is almost always within reach (scattered nodes are sparse).
inline constexpr int AiClaimRadius = 200;

// Seconds before an AI looks again for a site for a step it found none for (searching the
// whole claim radius is costly, and the land rarely changes).
inline constexpr float AiSiteRetryInterval = 30.0f;

// How far (in tiles) around a mine's site its workers cannot walk to an AI looks no more for
// a mine: the rest of that ore node is cut off too. Other buildings only skip the tile itself
// (one bad spot near home must not block the base around it).
inline constexpr int AiUnreachableRadius = 16;

// How many sites an AI tries per decision before giving up on a step for a while.
inline constexpr int AiSiteAttempts = 4;

// How far (in tiles, from its headquarters' centre) an AI places buildings that need no ore.
inline constexpr int AiBuildRadius = 48;

// How many idle workers an AI keeps for construction when it staffs its buildings.
inline constexpr int AiBuilderReserve = 10;

// How many soldiers an AI keeps at most.
inline constexpr int AiArmySize = 12;

// How much of an ore an AI's storages may hold before it calls its miners back when other
// jobs lack workers.
inline constexpr int AiOreSurplus = 500;

// The share of its storages' slots an AI lets one good fill: at it the haulers of that ore's
// mines, or the workers of the factory making it, are called back, so every good keeps room
// (coal for the generators). They go back only once the good has fallen below
// AiStockResumeShare of its share, so they do not come and go.
inline constexpr float AiStockShare = 0.25f;
inline constexpr float AiStockResumeShare = 0.8f;

// How many haulers an AI keeps on each of its logistic routes, at least; a long route gets
// one per AiTilesPerHauler tiles of it, up to AiMaxHaulersPerRoute.
inline constexpr int AiTilesPerHauler = 12;
inline constexpr int AiMaxHaulersPerRoute = 8;
inline constexpr int AiHaulersPerRoute = 2;

// The share of its generators' power an AI keeps free: a new consumer that would leave less
// waits behind a coal generator, so a generator short of coal only dims the base.
inline constexpr float AiPowerMargin = 0.2f;

} // namespace world
