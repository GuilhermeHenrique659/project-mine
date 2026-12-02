#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/damage.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/save/world_serializer.hpp"

namespace {

constexpr world::TileCoord Spot{4, 4};

struct Fixture {
    world::EntityFactory factory = world::make_entity_factory();
    world::WorldSerializer serializer = world::make_world_serializer(factory);
    core::Registry saved;
    core::Registry loaded;

    core::EntityId building(world::BuildingType type) {
        const core::EntityId id = *factory.spawn(saved, world::BuildingArchetype, "Building");
        world::make_building(saved, id, *world::find_construction(type), Spot);
        return id;
    }

    // The saved records, with `drop` removed from every one.
    std::vector<game::EntityRecord> records_without(const std::string& drop) {
        auto records = serializer.snapshot(saved);
        for (auto& record : records) {
            record.fields.erase(drop);
        }
        return records;
    }

    const world::Health& only_loaded_health() {
        return *loaded.get<world::Health>(loaded.entities().front().id);
    }
};

} // namespace

TEST(HealthSave, ADamagedVehicleKeepsItsHealthAndItsOwnMaximum) {
    // Given
    Fixture f;
    const core::EntityId tank = *f.factory.spawn(f.saved, world::BattleTankArchetype, "Battle Tank");
    const int max = f.saved.get<world::Health>(tank)->max;
    world::apply_damage(f.saved, tank, 150);

    // When
    f.serializer.restore(f.loaded, f.serializer.snapshot(f.saved));

    // Then
    EXPECT_GT(max, world::MaxHealth);
    EXPECT_EQ(f.only_loaded_health().current, max - 150);
    EXPECT_EQ(f.only_loaded_health().max, max);
}

TEST(HealthSave, ADamagedBuildingKeepsItsHealth) {
    // Given
    Fixture f;
    const core::EntityId hq = f.building(world::BuildingType::Headquarters);
    f.saved.remove<world::ConstructionSite>(hq);
    f.saved.get<world::Health>(hq)->current = 1500;
    world::apply_damage(f.saved, hq, 700);

    // When
    f.serializer.restore(f.loaded, f.serializer.snapshot(f.saved));

    // Then
    EXPECT_EQ(f.only_loaded_health().current, 800);
}

TEST(HealthSave, ASavedValueIsClampedToAtLeastOneAndAtMostTheMaximum) {
    // Given
    Fixture f;
    f.building(world::BuildingType::Headquarters);
    auto records = f.serializer.snapshot(f.saved);

    // When
    records[0].fields["health.current"] = "999999";
    f.serializer.restore(f.loaded, records);
    records[0].fields["health.current"] = "-40";
    core::Registry second;
    f.serializer.restore(second, records);

    // Then
    EXPECT_EQ(f.only_loaded_health().current, 1500);
    EXPECT_EQ(second.get<world::Health>(second.entities().front().id)->current, 1);
}

TEST(HealthSave, AFinishedBuildingFromASaveWithoutHealthLoadsAtFullHealth) {
    // Given
    Fixture f;
    f.building(world::BuildingType::Headquarters);
    const auto records = f.records_without("health.current");

    // When
    f.serializer.restore(f.loaded, records);

    // Then
    EXPECT_EQ(f.only_loaded_health().current, f.only_loaded_health().max);
}

TEST(HealthSave, AnUnfinishedSiteFromASaveWithoutHealthLoadsAtTheHealthItsProgressImplies) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);
    auto* progress = f.saved.get<world::ConstructionSite>(site);
    progress->progress = progress->effort / 2.0f;
    const auto records = f.records_without("health.current");

    // When
    f.serializer.restore(f.loaded, records);

    // Then
    const world::Health& health = f.only_loaded_health();
    const int start = health.max / 10;
    EXPECT_NEAR(health.current, start + (health.max - start) / 2, 1);
}

TEST(HealthSave, AnUnfinishedSiteKeepsItsSavedHealth) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);
    f.saved.get<world::Health>(site)->current = 7;

    // When
    f.serializer.restore(f.loaded, f.serializer.snapshot(f.saved));

    // Then
    EXPECT_EQ(f.only_loaded_health().current, 7);
}
