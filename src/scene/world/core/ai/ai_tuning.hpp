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

// How many levels of producers the planner follows when the building it wants costs a good the
// faction lacks (a weapon factory wants steel: a steelworks; that wants iron ore: a mine).
inline constexpr int AiProducerDepth = 3;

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

// The workers a mine gets before any factory is staffed (a full mine needs 10): enough to
// keep ore coming in while the idle workers are few.
inline constexpr int AiMineMinimumCrew = 3;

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

// The personality traits (AiPersonality, 0..1) are neutral at AiNeutralTrait; the swings below are
// how far a trait moves a number of brain/priorities.hpp across the whole 0..1 range.
inline constexpr float AiNeutralTrait = 0.5f;
// Armed soldiers needed to attack: fewer by AiAttackArmySwing * aggressiveness.
inline constexpr float AiAttackArmySwing = 8.0f;
// The home guard: bigger by this per point of conservativeness, smaller per point of aggressiveness.
inline constexpr float AiHomeGuardCautionSwing = 4.0f;
inline constexpr float AiHomeGuardAggressionSwing = 2.0f;
// The soldiers kept per barracks, as a share of AiArmySize: one at the neutral personality, more
// by this per point of aggressiveness (so 0.75 to 1.25 over the range).
inline constexpr float AiArmyAggressionSwing = 0.5f;
inline constexpr float AiPowerMarginCautionSwing = 0.2f;
// The danger aversion of a site choice at the neutral personality (AiPersonality's default).
inline constexpr float AiNeutralDangerAversion = 1.0f;

// A mine's worth of reach: its site search's distance_scale grows by 1/AiMinesPerReach per mine.
inline constexpr int AiMinesPerReach = 10;

// The dynamic build planner's needs (brain/needs.hpp): the base score of each need, before the
// personality weights (x 0.5..1.5). Housing is the highest of all, and half of it still beats
// the largest weighted workplace need (1.5 x 35), so a house always comes before a new workplace.
inline constexpr float AiHousingWeight = 100.0f;
// Power outranks the workplaces even at the lowest personality weight (0.5 x 80 > 35), so
// they are not built on a dim grid.
inline constexpr float AiPowerWeight = 80.0f;
// A faction whose consumers already draw more than its generators give: it outranks housing at
// any personality (0.5 x 400 > 1.5 x 100), since unpowered workplaces produce nothing and houses
// only draw more.
inline constexpr float AiPowerDeficitWeight = 400.0f;
// A mine or intermediate factory whose good runs low.
inline constexpr float AiInputWeight = 35.0f;
// The next link of a production chain: above an input, as ore stock runs low all the time
// and more mines would otherwise always come first.
inline constexpr float AiChainLinkWeight = 40.0f;
// A barracks to raise the army cap.
inline constexpr float AiMilitaryWeight = 30.0f;
// A supply outpost near the front, once there is an army: above Input and ChainLink, whose
// needs never end, or the outpost would never come (sims 2026-12-04).
inline constexpr float AiSupplyWeight = 45.0f;
// A storage when the storages fill up.
inline constexpr float AiStorageWeight = 20.0f;

// A good below this much in the storages counts as running low (a stack holds 100).
inline constexpr int AiLowStock = 200;
// From this share of its slots taken, the storages are full enough to ask for another.
inline constexpr float AiStorageFullShare = 0.8f;
// Tiles from the attack target to the nearest own supply point beyond which an outpost is needed.
inline constexpr int AiOutpostDistance = 40;
// Tiles around the front searched for ground to put an outpost on: far enough to reach own
// territory from an enemy base (a headquarters claims 50), bounded because the search scans every tile.
inline constexpr int AiOutpostSearchRadius = 80;
// Tiles an outpost must bring the supply closer to the front, so the AI does not pile them up.
inline constexpr int AiOutpostMinGain = AiOutpostDistance / 2;

// Seconds a scout gets to reveal the chunk it was sent to; past it the chunk is taken as out of
// reach (water, a wall of buildings) and the scout goes for the next one.
inline constexpr float AiScoutTimeout = 90.0f;
// How far (in rings of chunks around home) a scout looks for unknown ground.
inline constexpr int AiScoutRings = 40;

} // namespace world
