#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr int Extent = 150;

int count_tiles(const world::Terrain& terrain, world::TileType type) {
    int count = 0;
    for (int y = -Extent; y <= Extent; ++y) {
        for (int x = -Extent; x <= Extent; ++x) {
            count += terrain.tile_at({x, y}) == type ? 1 : 0;
        }
    }
    return count;
}

bool same_area(const world::Terrain& a, const world::Terrain& b) {
    for (int y = -Extent; y <= Extent; ++y) {
        for (int x = -Extent; x <= Extent; ++x) {
            if (a.tile_at({x, y}) != b.tile_at({x, y})) {
                return false;
            }
        }
    }
    return true;
}

// 0, 1, 2, 3 for iron, copper, coal, crude oil.
std::size_t ore_index(world::TileType type) {
    return static_cast<std::size_t>(type) - static_cast<std::size_t>(world::TileType::IronOre);
}

struct Node {
    world::TileType type;
    int size;
    bool touches_border;
};

// Connected groups (4-neighbour) of ore tiles of one type inside [x0, x0+w) x [y0, y0+h).
std::vector<Node> find_nodes(const world::Terrain& terrain, int x0, int y0, int w, int h) {
    std::vector<Node> nodes;
    std::vector<bool> seen(static_cast<std::size_t>(w) * h, false);
    const auto index = [&](int x, int y) { return static_cast<std::size_t>(y - y0) * w + (x - x0); };
    for (int y = y0; y < y0 + h; ++y) {
        for (int x = x0; x < x0 + w; ++x) {
            const world::TileType type = terrain.tile_at({x, y});
            if (!world::is_ore(type) || seen[index(x, y)]) {
                continue;
            }
            Node node{type, 0, false};
            std::vector<world::TileCoord> pending{{x, y}};
            seen[index(x, y)] = true;
            while (!pending.empty()) {
                const world::TileCoord tile = pending.back();
                pending.pop_back();
                ++node.size;
                if (tile.x == x0 || tile.y == y0 || tile.x == x0 + w - 1 || tile.y == y0 + h - 1) {
                    node.touches_border = true;
                }
                const world::TileCoord next[] = {
                    {tile.x + 1, tile.y}, {tile.x - 1, tile.y}, {tile.x, tile.y + 1}, {tile.x, tile.y - 1}};
                for (const world::TileCoord n : next) {
                    if (n.x < x0 || n.y < y0 || n.x >= x0 + w || n.y >= y0 + h || seen[index(n.x, n.y)] ||
                        terrain.tile_at(n) != type) {
                        continue;
                    }
                    seen[index(n.x, n.y)] = true;
                    pending.push_back(n);
                }
            }
            nodes.push_back(node);
        }
    }
    return nodes;
}

// Average size of the nodes fully inside the window (those not cut by its border).
double average_node_size(int x0, int y0, int w, int h, int seeds) {
    double total = 0.0;
    int count = 0;
    for (int seed = 0; seed < seeds; ++seed) {
        const world::Terrain terrain(static_cast<std::uint64_t>(seed));
        for (const Node& node : find_nodes(terrain, x0, y0, w, h)) {
            if (node.touches_border) {
                continue;
            }
            total += node.size;
            ++count;
        }
    }
    return count == 0 ? 0.0 : total / count;
}

} // namespace

TEST(Terrain, SameSeedRecreatesTheSameWorld) {
    // Given
    const world::Terrain created(12345);

    // When
    const world::Terrain loaded(12345);

    // Then
    EXPECT_TRUE(same_area(created, loaded));
}

TEST(Terrain, DifferentSeedsMakeDifferentWorlds) {
    // Given / When
    const world::Terrain first(1);
    const world::Terrain second(2);

    // Then
    EXPECT_FALSE(same_area(first, second));
}

TEST(Terrain, WorldHasBothGrassAndWater) {
    // Given / When
    const world::Terrain terrain(777);

    // Then
    EXPECT_GT(count_tiles(terrain, world::TileType::Grass), 0);
    EXPECT_GT(count_tiles(terrain, world::TileType::Water), 0);
}

TEST(Terrain, EveryStartAreaHasAGrassClearingAndADryCore) {
    // Given
    for (std::uint64_t seed = 0; seed < 30; ++seed) {
        const world::Terrain terrain(seed);
        for (const world::TileCoord area : terrain.start_areas()) {
            // When / Then
            for (int y = -world::SpawnClearRadius; y <= world::SpawnClearRadius; ++y) {
                for (int x = -world::SpawnClearRadius; x <= world::SpawnClearRadius; ++x) {
                    ASSERT_EQ(terrain.tile_at({area.x + x, area.y + y}), world::TileType::Grass)
                        << "seed " << seed << " area " << area.x << "," << area.y;
                }
            }
            const int core = static_cast<int>(world::StartAreaDryRadius * 0.6f);
            for (int y = -core; y <= core; ++y) {
                for (int x = -core; x <= core; ++x) {
                    if (std::hypot(x, y) > static_cast<double>(core)) {
                        continue;
                    }
                    ASSERT_NE(terrain.tile_at({area.x + x, area.y + y}), world::TileType::Water)
                        << "seed " << seed << " area " << area.x << "," << area.y;
                }
            }
        }
    }
}

TEST(Terrain, PlayerStartsAtTheOriginAndAiAreasSitOnARingFarApart) {
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        // Given / When
        const world::Terrain terrain(seed);
        const auto& areas = terrain.start_areas();

        // Then
        EXPECT_EQ(areas[0].x, 0);
        EXPECT_EQ(areas[0].y, 0);
        for (std::size_t i = 1; i < areas.size(); ++i) {
            EXPECT_NEAR(std::hypot(areas[i].x, areas[i].y), world::StartAreaDistance, 1.0);
            for (std::size_t j = i + 1; j < areas.size(); ++j) {
                EXPECT_GT(std::hypot(areas[i].x - areas[j].x, areas[i].y - areas[j].y), 200.0);
            }
        }
    }
}

TEST(Terrain, TheSameSeedGivesTheSameStartAreas) {
    // Given / When
    const world::Terrain first(99);
    const world::Terrain second(99);

    // Then
    EXPECT_EQ(first.start_areas(), second.start_areas());
}

TEST(Terrain, LandAndWaterAreasAreNeitherTinyNorHugeComparedToThePlayer) {
    // Given: the player is about one tile wide, so areas of a few tiles make it a giant,
    // while areas of hundreds of tiles make the world look empty
    constexpr int RowLength = 600;
    constexpr int Rows = 4;
    constexpr int Seeds = 40;
    constexpr double MinAverageRun = 50.0;
    constexpr double MaxAverageRun = 120.0;

    // When: walking along rows away from the spawn clearing, counting runs of land (grass or
    // ore) and of water
    const auto is_water = [](world::TileType type) { return type == world::TileType::Water; };
    int runs = 0;
    for (std::uint64_t seed = 0; seed < Seeds; ++seed) {
        const world::Terrain terrain(seed);
        for (int row = 40; row < 40 + Rows * 5; row += 5) {
            bool previous = is_water(terrain.tile_at({-RowLength / 2, row}));
            ++runs;
            for (int x = -RowLength / 2 + 1; x < RowLength / 2; ++x) {
                const bool water = is_water(terrain.tile_at({x, row}));
                runs += water != previous ? 1 : 0;
                previous = water;
            }
        }
    }

    // Then: judged over many seeds, since one seed only has a few runs
    const double average_run = static_cast<double>(Seeds) * Rows * RowLength / runs;
    EXPECT_GE(average_run, MinAverageRun);
    EXPECT_LE(average_run, MaxAverageRun);
}

TEST(Terrain, EveryStartAreaHasEachOreNearbyOutsideItsClearing) {
    // Given
    constexpr int Reach = 40;
    for (std::uint64_t seed = 0; seed < 30; ++seed) {
        const world::Terrain terrain(seed);
        for (const world::TileCoord area : terrain.start_areas()) {
            // When
            std::array<int, 4> found{};
            for (int y = -Reach; y <= Reach; ++y) {
                for (int x = -Reach; x <= Reach; ++x) {
                    const world::TileType type = terrain.tile_at({area.x + x, area.y + y});
                    if (!world::is_ore(type)) {
                        continue;
                    }
                    ASSERT_GT(std::max(std::abs(x), std::abs(y)), world::SpawnClearRadius);
                    ++found[ore_index(type)];
                }
            }

            // Then: room for a 6x6 mine on each
            for (const int tiles : found) {
                EXPECT_GE(tiles, 36) << "seed " << seed << " area " << area.x << "," << area.y;
            }
        }
    }
}

TEST(Terrain, OreNodesGrowWithDistanceFromTheSpawn) {
    // Given / When
    const double near_average = average_node_size(70, -100, 200, 200, 12);
    const double far_average = average_node_size(500, -150, 400, 300, 12);

    // Then
    EXPECT_GT(near_average, 0.0);
    EXPECT_GT(far_average, near_average * 1.5);
}

TEST(Terrain, FarAwayWorldHasEveryOreType) {
    // Given
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        const world::Terrain terrain(seed);

        // When: looking outside the starting area
        std::array<bool, 4> found{};
        for (int y = 70; y < 500; ++y) {
            for (int x = 70; x < 500; ++x) {
                const world::TileType type = terrain.tile_at({x, y});
                if (world::is_ore(type)) {
                    found[ore_index(type)] = true;
                }
            }
        }

        // Then
        EXPECT_TRUE(found[0] && found[1] && found[2] && found[3]) << "seed " << seed;
    }
}

TEST(Terrain, StartAreasDoNotShareOreWithOneAnother) {
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        // Given
        const world::Terrain terrain(seed);
        const auto& areas = terrain.start_areas();
        for (std::size_t i = 0; i < areas.size(); ++i) {
            // When
            const auto nodes = terrain.nodes_near(areas[i], 2.0f * world::StartingAreaRadius);

            // Then: the nodes within StartingAreaRadius are the area's own private ones, and
            // no other area's nodes are that close
            int own = 0;
            for (const world::OreNode& node : nodes) {
                const float d = std::hypot(node.x - static_cast<float>(areas[i].x),
                                           node.y - static_cast<float>(areas[i].y));
                own += d < world::StartingAreaRadius ? 1 : 0;
                for (std::size_t j = 0; j < areas.size(); ++j) {
                    const float other = std::hypot(node.x - static_cast<float>(areas[j].x),
                                                   node.y - static_cast<float>(areas[j].y));
                    if (j != i && other < world::StartingAreaRadius) {
                        EXPECT_GE(d, world::StartingAreaRadius) << "seed " << seed;
                    }
                }
            }
            EXPECT_EQ(own, world::StartNodesPerArea) << "seed " << seed << " area " << i;
        }
    }
}

TEST(Terrain, NodesNearListEveryOreNodeAroundAPointNearestFirst) {
    // Given
    const world::Terrain terrain(7);
    const world::TileCoord centre{90, 0};
    constexpr float Radius = 120.0f;

    // When
    const std::vector<world::OreNode> nodes = terrain.nodes_near(centre, Radius);

    // Then: every ore tile around the centre lies within a listed node of its type
    const auto distance = [&](const world::OreNode& node) {
        return std::hypot(node.x - static_cast<float>(centre.x), node.y - static_cast<float>(centre.y));
    };
    ASSERT_FALSE(nodes.empty());
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        EXPECT_LE(distance(nodes[i]), Radius);
        if (i > 0) {
            EXPECT_LE(distance(nodes[i - 1]), distance(nodes[i]));
        }
    }
    for (int y = centre.y - 60; y <= centre.y + 60; ++y) {
        for (int x = centre.x - 60; x <= centre.x + 60; ++x) {
            const world::TileType type = terrain.tile_at({x, y});
            if (!world::is_ore(type)) {
                continue;
            }
            const bool covered = std::any_of(nodes.begin(), nodes.end(), [&](const world::OreNode& node) {
                return node.type == type &&
                       std::hypot(node.x - static_cast<float>(x), node.y - static_cast<float>(y)) <=
                           node.radius * world::OreNodeShapeMax + 1.0f;
            });
            EXPECT_TRUE(covered) << "ore at (" << x << ", " << y << ")";
        }
    }
}
