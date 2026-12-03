#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "scene/world/core/isometric.hpp"

namespace world {

enum class TileType { Grass, Water, IronOre, CopperOre, Coal, CrudeOil };

// The last TileType value: tables indexed by type are sized from it. Move it when a new
// type is appended to the enum.
inline constexpr TileType LastTileType = TileType::CrudeOil;

inline constexpr bool is_ore(TileType type) {
    return type == TileType::IronOre || type == TileType::CopperOre || type == TileType::Coal ||
           type == TileType::CrudeOil;
}

// Start areas: one per faction (index 0 is the player at world (0, 0), the others are the AI
// bases on a ring StartAreaDistance tiles around it, a third of a turn apart).
inline constexpr int StartAreaCount = 4;
inline constexpr float StartAreaDistance = 160.0f;

// Half-size (in tiles, a square) around each start-area centre that is always grass, so a
// headquarters fits there and the faction never spawns in water or on ore.
inline constexpr int SpawnClearRadius = 12;

// Around each start-area centre water is suppressed: none within 60% of this radius, fading
// out to natural shorelines at the radius.
inline constexpr float StartAreaDryRadius = 60.0f;

// Radius (in tiles) around each start-area centre with no scattered ore nodes: only that
// area's private starting nodes (2 iron, copper, coal, crude oil) are there.
inline constexpr int StartingAreaRadius = 64;

// How far an ore node's tiles reach from its centre, times its radius (its edge is
// irregular, between 0.7 and 1.3 radius).
inline constexpr float OreNodeShapeMax = 1.3f;

// How many private nodes each start area holds.
inline constexpr int StartNodesPerArea = 5;

// An ore node: a blob of tiles of one type around a centre.
struct OreNode {
    float x = 0.0f;
    float y = 0.0f;
    float radius = 0.0f;
    TileType type = TileType::IronOre;
};

// A flat world of grass, water and ore nodes (iron, copper, coal, crude oil), generated from a
// seed. Each start area has its own small nodes (2 iron, copper, coal, crude oil) on dry land
// just outside its clearing; elsewhere scattered nodes get bigger with the distance from
// (0, 0). Ore is never placed on water. Every tile is a pure function of the seed, so the same seed recreates the same
// world (a loaded save) and the world has no limits. Raylib-free.
class Terrain {
public:
    explicit Terrain(std::uint64_t seed);

    std::uint64_t seed() const { return seed_; }
    TileType tile_at(TileCoord tile) const;

    // The centres of the start areas: [0] is (0, 0), the player's; the rest are the AI bases'.
    const std::array<TileCoord, StartAreaCount>& start_areas() const { return start_areas_; }

    // The ore nodes (starting and scattered) whose centre lies within `radius` tiles of
    // `centre`, nearest first. Every ore tile belongs to one; its tiles lie within
    // radius * OreNodeShapeMax of the centre (part of a node may be under water).
    std::vector<OreNode> nodes_near(TileCoord centre, float radius) const;

private:
    std::uint64_t seed_;
    std::array<TileCoord, StartAreaCount> start_areas_;
    std::array<OreNode, StartAreaCount * StartNodesPerArea> start_nodes_;
};

} // namespace world
