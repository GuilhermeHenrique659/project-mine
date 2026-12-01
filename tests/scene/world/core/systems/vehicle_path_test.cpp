#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/liquid_cargo_truck.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/systems/character_move_system.hpp"
#include "scene/world/core/systems/path_follow_system.hpp"
#include "scene/world/core/systems/vehicle_drive_system.hpp"
#include "scene/world/core/systems/vehicle_move_system.hpp"

namespace {

using Spawner = std::function<core::EntityId(core::Registry&, std::string, world::WorldPoint)>;

// The vehicles on wheels: they cannot turn on the spot and back up to turn round.
const std::vector<std::pair<const char*, Spawner>> WheeledVehicles{
    {"Cargo Truck", world::spawn_cargo_truck},
    {"Liquid Cargo Truck", world::spawn_liquid_cargo_truck},
    {"Mobile Artillery", world::spawn_mobile_artillery},
};

// A crewed vehicle (a Battle Tank unless said otherwise) at the centre of tile (0, 0),
// pointing along world +x, and the systems that walk a path with it, in the game's order.
struct Fixture {
    core::Registry registry;
    event::EventBus bus;
    world::PathFollowSystem paths{registry};
    world::VehicleDriveSystem drive{registry};
    world::CharacterMoveSystem walk{registry, bus};
    world::VehicleMoveSystem roll{registry};
    core::EntityId tank = 0;

    explicit Fixture(const Spawner& spawn = world::spawn_battle_tank) {
        tank = spawn(registry, "Vehicle", {0.5f, 0.5f});
        world::board(registry, tank, world::spawn_soldier(registry, "Crew", {0.5f, 0.5f}));
    }

    // Runs at 60 ticks a second until the path is done or `seconds` pass.
    void run(float seconds) {
        for (int tick = 0; tick < static_cast<int>(seconds * 60.0f); ++tick) {
            if (!registry.has<world::PathFollower>(tank)) {
                return;
            }
            paths.update(1.0f / 60.0f);
            drive.update(1.0f / 60.0f);
            walk.update(1.0f / 60.0f);
            roll.update(1.0f / 60.0f);
        }
    }

    float distance_to(world::TileCoord tile) const {
        const world::WorldPoint at = registry.get<world::Position>(tank)->point;
        return std::hypot(at.x - (tile.x + 0.5f), at.y - (tile.y + 0.5f));
    }
};

std::vector<world::TileCoord> line(world::TileCoord from, world::TileCoord to) {
    std::vector<world::TileCoord> tiles;
    const int dx = (to.x > from.x) - (to.x < from.x);
    const int dy = (to.y > from.y) - (to.y < from.y);
    for (world::TileCoord at = from; ; at = {at.x + dx, at.y + dy}) {
        tiles.push_back(at);
        if (at == to) return tiles;
    }
}

} // namespace

TEST(VehiclePath, ACrewedTankDrivesAStraightPathToItsEnd) {
    // Given
    Fixture f;
    f.registry.add(f.tank, world::PathFollower{line({1, 0}, {8, 0})});

    // When
    f.run(20.0f);

    // Then: done, near the last tile, not orbiting it
    EXPECT_FALSE(f.registry.has<world::PathFollower>(f.tank));
    EXPECT_LT(f.distance_to({8, 0}), 1.0f);
}

TEST(VehiclePath, ACrewedTankTakesACornerAndGetsThere) {
    // Given: along +x, then a right angle to +y
    Fixture f;
    std::vector<world::TileCoord> path = line({1, 0}, {6, 0});
    for (const world::TileCoord tile : line({6, 1}, {6, 6})) path.push_back(tile);
    f.registry.add(f.tank, world::PathFollower{path});

    // When
    f.run(20.0f);

    // Then
    EXPECT_FALSE(f.registry.has<world::PathFollower>(f.tank));
    EXPECT_LT(f.distance_to({6, 6}), 1.0f);
}

TEST(VehiclePath, ACrewedTankTurnsAroundForAGoalBehindIt) {
    // Given: the goal is behind it
    Fixture f;
    f.registry.add(f.tank, world::PathFollower{line({-1, 0}, {-5, 0})});

    // When
    f.run(20.0f);

    // Then
    EXPECT_FALSE(f.registry.has<world::PathFollower>(f.tank));
    EXPECT_LT(f.distance_to({-5, 0}), 1.0f);
}

TEST(VehiclePath, ATankArrivingIsNotTeleportedOntoTheTileCentre) {
    // Given: a one-tile hop
    Fixture f;
    f.registry.add(f.tank, world::PathFollower{{{1, 0}}});

    // When: it drives until the path is done
    world::WorldPoint before = f.registry.get<world::Position>(f.tank)->point;
    float biggest_jump = 0.0f;
    for (int tick = 0; tick < 600 && f.registry.has<world::PathFollower>(f.tank); ++tick) {
        f.run(1.0f / 60.0f);
        const world::WorldPoint now = f.registry.get<world::Position>(f.tank)->point;
        biggest_jump = std::max(biggest_jump, std::hypot(now.x - before.x, now.y - before.y));
        before = now;
    }

    // Then: never more than a tick of its top speed
    EXPECT_LE(biggest_jump, world::BattleTankSpeed / 60.0f + 0.001f);
}

TEST(VehiclePath, AWheeledVehicleDrivesAStraightPathToItsEnd) {
    for (const auto& [name, spawn] : WheeledVehicles) {
        SCOPED_TRACE(name);
        // Given
        Fixture f(spawn);
        f.registry.add(f.tank, world::PathFollower{line({1, 0}, {8, 0})});

        // When
        f.run(20.0f);

        // Then
        EXPECT_FALSE(f.registry.has<world::PathFollower>(f.tank));
        EXPECT_LT(f.distance_to({8, 0}), 1.0f);
    }
}

TEST(VehiclePath, AWheeledVehicleRoundsACornerAndGetsThere) {
    for (const auto& [name, spawn] : WheeledVehicles) {
        SCOPED_TRACE(name);
        // Given: along +x, then a right angle to +y
        Fixture f(spawn);
        std::vector<world::TileCoord> path = line({1, 0}, {6, 0});
        for (const world::TileCoord tile : line({6, 1}, {6, 6})) path.push_back(tile);
        f.registry.add(f.tank, world::PathFollower{path});

        // When
        f.run(20.0f);

        // Then
        EXPECT_FALSE(f.registry.has<world::PathFollower>(f.tank));
        EXPECT_LT(f.distance_to({6, 6}), 1.0f);
    }
}

TEST(VehiclePath, AWheeledVehicleBacksUpAndTurnsForAGoalBehindIt) {
    for (const auto& [name, spawn] : WheeledVehicles) {
        SCOPED_TRACE(name);
        // Given: the goal is behind it
        Fixture f(spawn);
        f.registry.add(f.tank, world::PathFollower{line({-1, 0}, {-5, 0})});

        // When
        f.run(20.0f);

        // Then
        EXPECT_FALSE(f.registry.has<world::PathFollower>(f.tank));
        EXPECT_LT(f.distance_to({-5, 0}), 1.0f);
    }
}

