#include "scene/world/core/terrain/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace world {

namespace {

// Size, in tiles, of one noise cell: the scale of the lakes.
constexpr float NoiseScale = 40.0f;
// Noise values below this are water (noise is in [0, 1)).
constexpr float WaterLevel = 0.38f;

// SplitMix64 finalizer: a well mixed hash of the seed and a lattice point.
std::uint64_t hash(std::uint64_t seed, int x, int y) {
    std::uint64_t value = seed;
    value += 0x9E3779B97F4A7C15ull * (static_cast<std::uint64_t>(static_cast<std::int64_t>(x)) + 1);
    value ^= value >> 30;
    value *= 0xBF58476D1CE4E5B9ull;
    value += 0x94D049BB133111EBull * (static_cast<std::uint64_t>(static_cast<std::int64_t>(y)) + 1);
    value ^= value >> 27;
    value *= 0x94D049BB133111EBull;
    value ^= value >> 31;
    return value;
}

float lattice_value(std::uint64_t seed, int x, int y) {
    return static_cast<float>(hash(seed, x, y) >> 40) / static_cast<float>(1u << 24);
}

float smooth(float t) { return t * t * (3.0f - 2.0f * t); }

// Value noise in [0, 1): random values on a grid, blended smoothly in between.
float noise(std::uint64_t seed, float x, float y) {
    const float floor_x = std::floor(x);
    const float floor_y = std::floor(y);
    const int x0 = static_cast<int>(floor_x);
    const int y0 = static_cast<int>(floor_y);
    const float tx = smooth(x - floor_x);
    const float ty = smooth(y - floor_y);
    const float top = lattice_value(seed, x0, y0) * (1.0f - tx) + lattice_value(seed, x0 + 1, y0) * tx;
    const float bottom =
        lattice_value(seed, x0, y0 + 1) * (1.0f - tx) + lattice_value(seed, x0 + 1, y0 + 1) * tx;
    return top * (1.0f - ty) + bottom * ty;
}

constexpr float Pi = 3.14159265358979f;

// Starting nodes: on a ring just outside the clearing, at fixed angles (plus jitter).
constexpr float StartNodeDistance = 26.0f;
constexpr float StartNodeDistanceJitter = 4.0f;
constexpr float StartNodeAngleJitter = 0.15f;
constexpr float StartNodeRadius = 6.0f;
// Scattered nodes start at this radius near the starting area.
constexpr float ScatteredBaseRadius = 7.0f;
// A tile further than this from every start-area centre cannot be in a starting node.
constexpr float StartNodeReach = StartNodeDistance + StartNodeDistanceJitter + StartNodeRadius * 1.3f + 1.0f;
// Scattered nodes: one candidate per square cell, bigger the further from the spawn.
constexpr int NodeCellSize = 64;
constexpr float NodeChance = 0.6f;
constexpr float NodeGrowthPerTile = 0.02f;
constexpr float MaxNodeRadius = 22.0f;
// A node's edge is at radius * (ShapeMin + ShapeRange * noise): irregular, not a circle.
constexpr float ShapeMin = 0.7f;
constexpr float ShapeRange = 0.6f;
constexpr float ShapeMax = ShapeMin + ShapeRange;
static_assert(ShapeMax == OreNodeShapeMax);
constexpr float ShapeScale = 6.0f;

constexpr std::uint64_t ShapeSalt = 0x51ED270B0F1A3C5Dull;
constexpr std::uint64_t StartSalt = 0x2545F4914F6CDD1Dull;
constexpr std::uint64_t NodeSalt = 0x7F4A7C15D1E3B9A7ull;

constexpr std::array<TileType, 4> OreTypes{TileType::IronOre, TileType::CopperOre, TileType::Coal,
                                           TileType::CrudeOil};

// The private nodes of an area, in ring order (a fifth of a turn apart).
constexpr std::array<TileType, StartNodesPerArea> StartNodeTypes{
    TileType::IronOre, TileType::CopperOre, TileType::IronOre, TileType::Coal, TileType::CrudeOil};

// Water noise boost near a start area: full within 60% of the dry radius, fading to none.
constexpr float DryCore = 0.6f;

float dry_boost(float distance) {
    const float t = distance / StartAreaDryRadius;
    if (t >= 1.0f) {
        return 0.0f;
    }
    if (t <= DryCore) {
        return 1.0f;
    }
    return 1.0f - smooth((t - DryCore) / (1.0f - DryCore));
}

bool is_water(std::uint64_t seed, TileCoord tile, float boost) {
    const float value = noise(seed, static_cast<float>(tile.x) / NoiseScale,
                              static_cast<float>(tile.y) / NoiseScale);
    return value + boost < WaterLevel;
}

float distance_to(TileCoord a, TileCoord b) {
    return std::hypot(static_cast<float>(a.x - b.x), static_cast<float>(a.y - b.y));
}

bool node_contains(const OreNode& node, std::uint64_t seed, TileCoord tile) {
    const float dx = static_cast<float>(tile.x) - node.x;
    const float dy = static_cast<float>(tile.y) - node.y;
    const float shape = noise(seed ^ ShapeSalt, static_cast<float>(tile.x) / ShapeScale,
                              static_cast<float>(tile.y) / ShapeScale);
    const float edge = node.radius * (ShapeMin + ShapeRange * shape);
    return dx * dx + dy * dy < edge * edge;
}

// The scattered node of the cell holding `tile`, if the cell has one.
bool scattered_node(std::uint64_t seed, const std::array<TileCoord, StartAreaCount>& areas, TileCoord tile,
                    OreNode& node) {
    const auto cell = [](int value) {
        return static_cast<int>(std::floor(static_cast<float>(value) / static_cast<float>(NodeCellSize)));
    };
    const int cx = cell(tile.x);
    const int cy = cell(tile.y);
    const float centre_x = static_cast<float>(cx * NodeCellSize + NodeCellSize / 2);
    const float centre_y = static_cast<float>(cy * NodeCellSize + NodeCellSize / 2);
    const float distance = std::hypot(centre_x, centre_y);
    const std::uint64_t bits = hash(seed ^ NodeSalt, cx, cy);
    const auto unit = [&](int shift) { return static_cast<float>((bits >> shift) & 0xFFFFu) / 65536.0f; };
    if (unit(0) >= NodeChance) {
        return false;
    }
    const float radius = std::min(MaxNodeRadius, ScatteredBaseRadius + distance * NodeGrowthPerTile);
    // Keep the whole blob inside the cell, so only the tile's own cell needs checking.
    const float margin = radius * ShapeMax + 1.0f;
    const float room = static_cast<float>(NodeCellSize) - 2.0f * margin;
    node.x = static_cast<float>(cx * NodeCellSize) + margin + unit(16) * room;
    node.y = static_cast<float>(cy * NodeCellSize) + margin + unit(32) * room;
    node.radius = radius;
    node.type = OreTypes[static_cast<std::size_t>((bits >> 48) % OreTypes.size())];
    // Nobody shares a start area's ore.
    return std::none_of(areas.begin(), areas.end(), [&](TileCoord area) {
        return std::hypot(node.x - static_cast<float>(area.x), node.y - static_cast<float>(area.y)) <
               static_cast<float>(StartingAreaRadius);
    });
}

} // namespace

Terrain::Terrain(std::uint64_t seed) : seed_(seed) {
    const auto unit = [&](int a, int b) {
        return static_cast<float>(hash(seed ^ StartSalt, a, b) & 0xFFFFFFu) / 16777216.0f;
    };
    start_areas_[0] = {0, 0};
    const float ring_rotation = unit(0, 0) * 2.0f * Pi;
    for (int i = 1; i < StartAreaCount; ++i) {
        const float angle = ring_rotation + 2.0f * Pi * static_cast<float>(i - 1) / (StartAreaCount - 1);
        start_areas_[static_cast<std::size_t>(i)] = {static_cast<int>(std::round(std::cos(angle) * StartAreaDistance)),
                                                     static_cast<int>(std::round(std::sin(angle) * StartAreaDistance))};
    }
    for (int area = 0; area < StartAreaCount; ++area) {
        const float rotation = unit(100 + area, 0) * 2.0f * Pi;
        for (int n = 0; n < StartNodesPerArea; ++n) {
            const float angle = rotation + 2.0f * Pi * static_cast<float>(n) / StartNodesPerArea +
                                (unit(100 + area, 1 + n) - 0.5f) * 2.0f * StartNodeAngleJitter;
            const float distance = StartNodeDistance + unit(100 + area, 20 + n) * StartNodeDistanceJitter;
            const TileCoord centre = start_areas_[static_cast<std::size_t>(area)];
            start_nodes_[static_cast<std::size_t>(area * StartNodesPerArea + n)] = {
                static_cast<float>(centre.x) + std::cos(angle) * distance,
                static_cast<float>(centre.y) + std::sin(angle) * distance, StartNodeRadius,
                StartNodeTypes[static_cast<std::size_t>(n)]};
        }
    }
}

TileType Terrain::tile_at(TileCoord tile) const {
    // The nearest start area decides the clearing, the dry boost and the starting nodes.
    std::size_t nearest = 0;
    float nearest_distance = distance_to(tile, start_areas_[0]);
    for (std::size_t i = 1; i < start_areas_.size(); ++i) {
        const float d = distance_to(tile, start_areas_[i]);
        if (d < nearest_distance) {
            nearest = i;
            nearest_distance = d;
        }
    }
    const TileCoord area = start_areas_[nearest];
    if (std::abs(tile.x - area.x) <= SpawnClearRadius && std::abs(tile.y - area.y) <= SpawnClearRadius) {
        return TileType::Grass;
    }
    // Ore never replaces water: water first, then the nodes on what is left.
    if (is_water(seed_, tile, dry_boost(nearest_distance))) {
        return TileType::Water;
    }
    if (nearest_distance <= StartNodeReach) {
        for (int n = 0; n < StartNodesPerArea; ++n) {
            const OreNode& node = start_nodes_[nearest * StartNodesPerArea + static_cast<std::size_t>(n)];
            if (node_contains(node, seed_, tile)) {
                return node.type;
            }
        }
    }
    OreNode node;
    if (scattered_node(seed_, start_areas_, tile, node) && node_contains(node, seed_, tile)) {
        return node.type;
    }
    return TileType::Grass;
}

std::vector<OreNode> Terrain::nodes_near(TileCoord centre, float radius) const {
    const float cx = static_cast<float>(centre.x);
    const float cy = static_cast<float>(centre.y);
    const auto distance = [&](const OreNode& node) { return std::hypot(node.x - cx, node.y - cy); };
    std::vector<OreNode> nodes;
    for (const OreNode& node : start_nodes_) {
        if (distance(node) <= radius) {
            nodes.push_back(node);
        }
    }
    // One possible scattered node per cell: ask each cell the circle touches.
    const auto cell = [](float value) {
        return static_cast<int>(std::floor(value / static_cast<float>(NodeCellSize)));
    };
    for (int y = cell(cy - radius); y <= cell(cy + radius); ++y) {
        for (int x = cell(cx - radius); x <= cell(cx + radius); ++x) {
            OreNode node;
            if (scattered_node(seed_, start_areas_, {x * NodeCellSize, y * NodeCellSize}, node) &&
                distance(node) <= radius) {
                nodes.push_back(node);
            }
        }
    }
    std::sort(nodes.begin(), nodes.end(),
              [&](const OreNode& a, const OreNode& b) { return distance(a) < distance(b); });
    return nodes;
}

} // namespace world
