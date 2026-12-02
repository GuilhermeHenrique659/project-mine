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

// Radius (in tiles) around world (0, 0) that is always grass, so the player never spawns
// in the water or on ore.
inline constexpr int SpawnClearRadius = 12;

// Radius (in tiles) around world (0, 0) with no scattered ore nodes: only the four
// starting nodes (iron, copper, coal, crude oil) are there.
inline constexpr int StartingAreaRadius = 64;

// How far an ore node's tiles reach from its centre, times its radius (its edge is
// irregular, between 0.7 and 1.3 radius).
inline constexpr float OreNodeShapeMax = 1.3f;

// An ore node: a blob of tiles of one type around a centre.
struct OreNode {
    float x = 0.0f;
    float y = 0.0f;
    float radius = 0.0f;
    TileType type = TileType::IronOre;
};

// A flat world of grass, water and ore nodes (iron, copper, coal, crude oil), generated from a
// seed. Four medium starting nodes (one per type) lie on dry land just outside the spawn
// clearing; further away scattered nodes get bigger with the distance from the spawn. Ore is
// never placed on water. Every tile is a pure function of the seed, so the same seed recreates the same
// world (a loaded save) and the world has no limits. Raylib-free.
class Terrain {
public:
    explicit Terrain(std::uint64_t seed);

    std::uint64_t seed() const { return seed_; }
    TileType tile_at(TileCoord tile) const;

    // The ore nodes (starting and scattered) whose centre lies within `radius` tiles of
    // `centre`, nearest first. Every ore tile belongs to one; its tiles lie within
    // radius * OreNodeShapeMax of the centre (part of a node may be under water).
    std::vector<OreNode> nodes_near(TileCoord centre, float radius) const;

private:
    std::uint64_t seed_;
    std::array<OreNode, 4> starting_nodes_;
};

} // namespace world
