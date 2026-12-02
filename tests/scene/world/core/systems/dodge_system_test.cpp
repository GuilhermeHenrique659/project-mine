#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/dodge.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/dodge_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr float Tick = 1.0f / 60.0f;

// The centre of a grass tile of `terrain` with grass all around and for 6 tiles towards +x.
world::WorldPoint open_ground(const world::Terrain& terrain) {
    for (int y = 0; y < 200; ++y) {
        for (int x = 0; x < 200; ++x) {
            bool open = true;
            for (int dx = -1; dx <= 6 && open; ++dx) {
                for (int dy = -1; dy <= 6 && open; ++dy) {
                    open = terrain.tile_at({x + dx, y + dy}) == world::TileType::Grass;
                }
            }
            if (open) {
                return world::centre_of({x, y});
            }
        }
    }
    return {};
}

struct Fixture {
    Fixture() {
        world::track_buildings(registry);
        dodger = registry.create("Player");
        registry.add(dodger, world::Position{start});
        registry.add(dodger, world::Mover{4.0f});
        registry.add(dodger, world::Dodger{});
    }

    void dodge(world::WorldPoint direction) {
        bus.publish(world::DodgeRequested{dodger, direction});
    }
    void run(float seconds) {
        for (float t = 0.0f; t < seconds; t += Tick) {
            system.update(Tick);
        }
    }
    world::WorldPoint at() const { return registry.get<world::Position>(dodger)->point; }

    core::Registry registry;
    event::EventBus bus;
    world::Terrain terrain{777};
    world::WorldPoint start = open_ground(terrain);
    world::DodgeSystem system{registry, bus, &terrain};
    core::EntityId dodger = 0;
};

} // namespace

TEST(DodgeSystem, ADodgeDashesItsDistanceAlongTheDirection) {
    // Given
    Fixture f;

    // When: asked with a direction of any length
    f.dodge({5.0f, 0.0f});
    f.run(world::DodgeDuration + 0.1f);

    // Then
    EXPECT_NEAR(f.at().x, f.start.x + world::DodgeDistance, 0.05f);
    EXPECT_NEAR(f.at().y, f.start.y, 0.01f);
}

TEST(DodgeSystem, TheDashIgnoresTheMovementInputWhileItLasts) {
    // Given
    Fixture f;
    f.dodge({1.0f, 0.0f});

    // When: the player steers the other way mid-dash
    f.system.update(Tick);
    f.registry.get<world::Mover>(f.dodger)->direction = {-1.0f, 0.0f};
    f.system.update(Tick);

    // Then: the walk is cancelled and the dash goes on
    EXPECT_FLOAT_EQ(f.registry.get<world::Mover>(f.dodger)->direction.x, 0.0f);
    EXPECT_GT(f.at().x, f.start.x);
}

TEST(DodgeSystem, ADodgeStopsAtABuilding) {
    // Given: a building 2 tiles ahead
    Fixture f;
    const world::TileCoord wall = world::tile_containing({f.start.x + 2.0f, f.start.y});
    const core::EntityId building = world::spawn_building(f.registry, "Training Target");
    world::make_building(f.registry, building,
                         *world::find_construction(world::BuildingType::TrainingTarget), wall);

    // When
    f.dodge({1.0f, 0.0f});
    f.run(world::DodgeDuration + 0.1f);

    // Then
    EXPECT_LT(f.at().x, static_cast<float>(wall.x));
    EXPECT_GT(f.at().x, f.start.x + 1.0f);
}

TEST(DodgeSystem, AnotherDodgeCanStartAsSoonAsTheDashEnds) {
    // Given: a dodge just finished
    Fixture f;
    f.dodge({1.0f, 0.0f});
    f.run(world::DodgeDuration + 0.05f);
    const world::WorldPoint after_first = f.at();

    // When: another one right away
    f.dodge({0.0f, 1.0f});
    f.run(world::DodgeDuration + 0.05f);

    // Then: no cooldown, it dashes its whole distance
    EXPECT_NEAR(f.at().y, after_first.y + world::DodgeDistance, 0.05f);
}

TEST(DodgeSystem, ADodgeAskedForDuringADashIsIgnored) {
    // Given: a dash along +x, halfway through
    Fixture f;
    f.dodge({1.0f, 0.0f});
    f.run(world::DodgeDuration / 2.0f);

    // When: another one along +y, then the time for both to end
    f.dodge({0.0f, 1.0f});
    f.run(2.0f * world::DodgeDuration);

    // Then: the first dash ran its whole distance, the second never started
    EXPECT_NEAR(f.at().x, f.start.x + world::DodgeDistance, 0.05f);
    EXPECT_FLOAT_EQ(f.at().y, f.start.y);
}
