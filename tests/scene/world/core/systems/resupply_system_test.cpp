#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/faction.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/resupply_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

// A finished barracks covering tiles (2..4, 0..2) holding 3 weapons and 300 ammo; the spawn
// clearing around the origin is dry land.
struct Fixture {
    core::Registry registry;
    event::EventBus bus;
    world::Terrain terrain{7};
    world::ResupplySystem system{registry, bus, terrain};
    core::EntityId barracks = 0;

    Fixture() {
        world::track_buildings(registry);
        barracks = add_barracks({2, 0});
        supply().add(world::items::Weapon, 3);
        supply().add(world::items::Ammo, 300);
    }

    // A finished, empty barracks on `tile`.
    core::EntityId add_barracks(world::TileCoord tile) {
        const core::EntityId id = registry.create("building");
        world::make_building(registry, id,
                             *world::find_construction(world::BuildingType::Barracks), tile);
        registry.remove<world::ConstructionSite>(id);
        return id;
    }

    const world::ResupplyOrder* order(core::EntityId id) const {
        return registry.get<world::ResupplyOrder>(id);
    }

    world::SolidInventory& supply() { return *registry.get<world::SolidInventory>(barracks); }
    world::SolidInventory& carried(core::EntityId id) { return *registry.get<world::SolidInventory>(id); }
};

} // namespace

TEST(ResupplySystem, ASoldierNextToTheSupplyTakesOneWeaponAndOneAmmoStack) {
    // Given
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {1.5f, 0.5f});

    // When
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});
    f.system.update(0.1f);

    // Then
    EXPECT_EQ(f.carried(soldier).count(world::items::Weapon), 1);
    EXPECT_EQ(f.carried(soldier).count(world::items::Ammo), 100);
    EXPECT_EQ(f.supply().count(world::items::Weapon), 2);
    EXPECT_EQ(f.supply().count(world::items::Ammo), 200);
    EXPECT_FALSE(f.registry.has<world::ResupplyOrder>(soldier));
}

TEST(ResupplySystem, ASoldierTakesNothingFromAnotherFactionsSupply) {
    // Given: a rival soldier next to the barracks
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {1.5f, 0.5f});
    world::set_owner(f.registry, soldier, world::FactionId{2});

    // When
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});
    f.system.update(0.1f);

    // Then
    EXPECT_EQ(f.carried(soldier).count(world::items::Weapon), 0);
    EXPECT_EQ(f.supply().count(world::items::Weapon), 3);
}

TEST(ResupplySystem, AnArmedSoldierKeepsItsWeaponAndOnlyTopsUpItsAmmo) {
    // Given: a soldier carrying a weapon and 40 ammo
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {1.5f, 0.5f});
    f.carried(soldier).add(world::items::Weapon, 1);
    f.carried(soldier).add(world::items::Ammo, 40);

    // When
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});
    f.system.update(0.1f);

    // Then
    EXPECT_EQ(f.carried(soldier).count(world::items::Weapon), 1);
    EXPECT_EQ(f.carried(soldier).count(world::items::Ammo), 100);
    EXPECT_EQ(f.supply().count(world::items::Weapon), 3);
    EXPECT_EQ(f.supply().count(world::items::Ammo), 240);
}

TEST(ResupplySystem, ASoldierTakesWhatIsLeftWhenTheSupplyIsShort) {
    // Given: a supply with no weapon and 30 ammo
    Fixture f;
    f.supply().remove(world::items::Weapon, 3);
    f.supply().remove(world::items::Ammo, 270);
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {1.5f, 0.5f});

    // When
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});
    f.system.update(0.1f);

    // Then
    EXPECT_EQ(f.carried(soldier).count(world::items::Weapon), 0);
    EXPECT_EQ(f.carried(soldier).count(world::items::Ammo), 30);
    EXPECT_EQ(f.supply().count(world::items::Ammo), 0);
}

TEST(ResupplySystem, AFarSoldierWalksNextToTheSupplyBeforeTakingAnything) {
    // Given
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-3.5f, 0.5f});

    // When
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});
    f.system.update(0.1f);

    // Then
    const auto* path = f.registry.get<world::PathFollower>(soldier);
    ASSERT_NE(path, nullptr);
    const world::TileCoord goal = path->tiles.back();
    EXPECT_LE(world::distance_to_building(f.registry, f.barracks,
                                          {goal.x + 0.5f, goal.y + 0.5f}),
              world::SupplyReach);
    EXPECT_EQ(world::building_at(f.registry, goal), 0u);
    EXPECT_TRUE(f.carried(soldier).is_empty());
    EXPECT_TRUE(f.registry.has<world::ResupplyOrder>(soldier));
}

TEST(ResupplySystem, AMoveOrderCancelsTheResupply) {
    // Given
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-3.5f, 0.5f});
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});

    // When
    f.bus.publish(world::UnitsMoveRequested{{soldier}, {-6, 0}});

    // Then
    EXPECT_FALSE(f.registry.has<world::ResupplyOrder>(soldier));
}

TEST(ResupplySystem, NothingIsTakenFromABarracksStillUnderConstruction) {
    // Given
    Fixture f;
    f.registry.add(f.barracks, world::ConstructionSite{});
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {1.5f, 0.5f});

    // When
    f.bus.publish(world::UnitsResupplyRequested{{soldier}, f.barracks});
    f.system.update(0.1f);

    // Then
    EXPECT_TRUE(f.carried(soldier).is_empty());
    EXPECT_FALSE(f.registry.has<world::ResupplyOrder>(soldier));
}

TEST(ResupplySystem, EveryFiveSecondsAnUnarmedSoldierSeeksTheNearestSupply) {
    // Given: a second stocked barracks further away, on (-10, 0)
    Fixture f;
    const core::EntityId far = f.add_barracks({-10, 0});
    f.registry.get<world::SolidInventory>(far)->add(world::items::Weapon, 1);
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 4.5f});

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    ASSERT_NE(f.order(soldier), nullptr);
    EXPECT_EQ(f.order(soldier)->supply, f.barracks);
    EXPECT_NE(f.registry.get<world::PathFollower>(soldier), nullptr);
}

TEST(ResupplySystem, AnUnarmedSoldierSeeksOnlyTheSuppliesOfItsFaction) {
    // Given: the stocked barracks belongs to nobody, the soldier to a rival
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 4.5f});
    world::set_owner(f.registry, soldier, world::FactionId{2});

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    EXPECT_EQ(f.order(soldier), nullptr);
}

TEST(ResupplySystem, NoSoldierSeeksASupplyBeforeFiveSecondsPass) {
    // Given
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 4.5f});

    // When
    f.system.update(world::AutoResupplyInterval - 0.5f);

    // Then
    EXPECT_EQ(f.order(soldier), nullptr);
}

TEST(ResupplySystem, ASoldierOutOfAmmoSeeksASupplyButAnArmedOneWithAmmoDoesNot) {
    // Given
    Fixture f;
    const core::EntityId empty = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 4.5f});
    f.carried(empty).add(world::items::Weapon, 1);
    const core::EntityId ready = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 5.5f});
    f.carried(ready).add(world::items::Weapon, 1);
    f.carried(ready).add(world::items::Ammo, 10);

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    EXPECT_NE(f.order(empty), nullptr);
    EXPECT_EQ(f.order(ready), nullptr);
}

TEST(ResupplySystem, ASupplyWithoutWhatTheSoldierLacksIsSkipped) {
    // Given: the near barracks has no ammo left, a far one on (-10, 0) has some
    Fixture f;
    f.supply().remove(world::items::Ammo, 300);
    const core::EntityId far = f.add_barracks({-10, 0});
    f.registry.get<world::SolidInventory>(far)->add(world::items::Ammo, 50);
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 4.5f});
    f.carried(soldier).add(world::items::Weapon, 1);

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    ASSERT_NE(f.order(soldier), nullptr);
    EXPECT_EQ(f.order(soldier)->supply, far);
}

TEST(ResupplySystem, ASoldierWalkingSomewhereIsNotSentToResupply) {
    // Given: an unarmed soldier on a player's move order
    Fixture f;
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {-1.5f, 4.5f});
    f.registry.add(soldier, world::PathFollower{{{-1, 4}, {-1, 8}}});

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    EXPECT_EQ(f.order(soldier), nullptr);
}

namespace {

// A battle tank at `at` crewed by a soldier (the player when `player`), its tank holding
// `diesel` and its inventory `ammo`.
core::EntityId crewed_tank(Fixture& f, world::WorldPoint at, int diesel, int ammo, bool player = false) {
    const core::EntityId tank = world::spawn_battle_tank(f.registry, "Tank", at);
    const core::EntityId crew = world::spawn_soldier(f.registry, "Crew", at);
    world::board(f.registry, tank, crew);
    if (player) {
        f.registry.add(crew, world::PlayerControlled{});
    }
    auto& fuel = f.registry.get<world::FuelTank>(tank)->tank;
    if (fuel.count(world::items::Diesel) > diesel) {
        fuel.remove(world::items::Diesel, fuel.count(world::items::Diesel) - diesel);
    }
    auto& cargo = *f.registry.get<world::SolidInventory>(tank);
    cargo.remove(world::items::Ammo, cargo.count(world::items::Ammo));
    cargo.add(world::items::Ammo, ammo);
    return tank;
}

// A finished Storage Outpost on `tile` holding `diesel` and `ammo`.
core::EntityId add_outpost(Fixture& f, world::TileCoord tile, int diesel, int ammo) {
    const core::EntityId id = f.registry.create("building");
    world::make_building(f.registry, id, *world::find_construction(world::BuildingType::StorageOutpost), tile);
    f.registry.remove<world::ConstructionSite>(id);
    f.registry.get<world::LiquidInventory>(id)->add(world::items::Diesel, diesel);
    f.registry.get<world::SolidInventory>(id)->add(world::items::Ammo, ammo);
    return id;
}

int diesel_of(Fixture& f, core::EntityId tank) { return f.registry.get<world::FuelTank>(tank)->amount(); }

} // namespace

TEST(ResupplySystem, AnOrderedCrewedTankNextToAnOutpostRefuelsAndTopsItsAmmoUp) {
    // Given: a tank beside an outpost at tiles (2..3, 0..1), low on fuel with 30 ammo
    Fixture f;
    const core::EntityId outpost = add_outpost(f, {2, 0}, 5000, 500);
    const core::EntityId tank = crewed_tank(f, {1.5f, 0.5f}, 10, 30);
    const int capacity = f.registry.get<world::FuelTank>(tank)->capacity();

    // When
    f.bus.publish(world::UnitsResupplyRequested{{tank}, outpost});
    f.system.update(0.1f);

    // Then
    EXPECT_EQ(diesel_of(f, tank), capacity);
    EXPECT_EQ(f.registry.get<world::LiquidInventory>(outpost)->count(world::items::Diesel), 5000 - (capacity - 10));
    EXPECT_EQ(f.carried(tank).count(world::items::Ammo), 100);
    EXPECT_EQ(f.registry.get<world::SolidInventory>(outpost)->count(world::items::Ammo), 430);
    EXPECT_FALSE(f.registry.has<world::ResupplyOrder>(tank));
}

TEST(ResupplySystem, AnOrderedTankAwayFromTheSupplyDrivesBesideItFirst) {
    // Given
    Fixture f;
    const core::EntityId outpost = add_outpost(f, {2, 0}, 5000, 500);
    const core::EntityId tank = crewed_tank(f, {-3.5f, 0.5f}, 10, 0);

    // When
    f.bus.publish(world::UnitsResupplyRequested{{tank}, outpost});

    // Then
    EXPECT_NE(f.order(tank), nullptr);
    EXPECT_TRUE(f.registry.has<world::PathFollower>(tank));
    EXPECT_EQ(diesel_of(f, tank), 10);
}

TEST(ResupplySystem, ATankTheOrderCannotSteerIsLeftAlone) {
    // Given: an empty tank and one the player drives
    Fixture f;
    const core::EntityId outpost = add_outpost(f, {2, 0}, 5000, 500);
    const core::EntityId empty = world::spawn_battle_tank(f.registry, "Tank", {1.5f, 0.5f});
    const core::EntityId driven = crewed_tank(f, {1.5f, 1.5f}, 10, 0, true);

    // When
    f.bus.publish(world::UnitsResupplyRequested{{empty, driven}, outpost});

    // Then
    EXPECT_EQ(f.order(empty), nullptr);
    EXPECT_EQ(f.order(driven), nullptr);
}

TEST(ResupplySystem, ACrewedTankBelowAQuarterOfFuelSeeksAnOutpostWithDiesel) {
    // Given: a tank with ammo and low fuel, a full one, an outpost with Diesel and a Barracks
    Fixture f;
    const core::EntityId outpost = add_outpost(f, {-10, 0}, 5000, 0);
    const core::EntityId low = crewed_tank(f, {-1.5f, 4.5f}, 10, 50);
    const core::EntityId full = crewed_tank(f, {-1.5f, 6.5f}, 5000, 50);

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    ASSERT_NE(f.order(low), nullptr);
    EXPECT_EQ(f.order(low)->supply, outpost);
    EXPECT_EQ(f.order(full), nullptr);
}

TEST(ResupplySystem, ACrewedTankOutOfAmmoSeeksASupplyHoldingAmmoButIgnoresOneWithoutIt) {
    // Given: a full tank with no ammo; a near outpost with Diesel only, a far barracks with ammo
    Fixture f;
    add_outpost(f, {-3, 0}, 5000, 0);
    const core::EntityId barracks = f.add_barracks({-12, 0});
    f.registry.get<world::SolidInventory>(barracks)->add(world::items::Ammo, 50);
    f.supply().remove(world::items::Ammo, 300);
    const core::EntityId tank = crewed_tank(f, {-1.5f, 4.5f}, 5000, 0);

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    ASSERT_NE(f.order(tank), nullptr);
    EXPECT_EQ(f.order(tank)->supply, barracks);
}

TEST(ResupplySystem, TheTankThePlayerDrivesNeverGoesOnATrip) {
    // Given: a player's tank out of fuel and ammo, an outpost with both
    Fixture f;
    add_outpost(f, {-10, 0}, 5000, 500);
    const core::EntityId tank = crewed_tank(f, {-1.5f, 4.5f}, 0, 0, true);

    // When
    f.system.update(world::AutoResupplyInterval);

    // Then
    EXPECT_EQ(f.order(tank), nullptr);
}

TEST(ResupplySystem, ThePlayersTankIsResuppliedOnRequestWhenASupplyIsInReach) {
    // Given
    Fixture f;
    const core::EntityId outpost = add_outpost(f, {2, 0}, 5000, 500);
    const core::EntityId tank = crewed_tank(f, {1.5f, 0.5f}, 10, 0, true);
    const int capacity = f.registry.get<world::FuelTank>(tank)->capacity();

    // When
    f.bus.publish(world::VehicleResupplyRequested{tank});

    // Then
    EXPECT_TRUE(world::can_resupply_vehicle(f.registry, tank));
    EXPECT_EQ(diesel_of(f, tank), capacity);
    EXPECT_EQ(f.carried(tank).count(world::items::Ammo), 100);
    EXPECT_EQ(f.registry.get<world::SolidInventory>(outpost)->count(world::items::Ammo), 400);
}

TEST(ResupplySystem, ThePlayersTankOutOfReachOfEverySupplyGetsNothing) {
    // Given
    Fixture f;
    add_outpost(f, {2, 0}, 5000, 500);
    const core::EntityId tank = crewed_tank(f, {-6.5f, 0.5f}, 10, 0, true);

    // When
    f.bus.publish(world::VehicleResupplyRequested{tank});

    // Then
    EXPECT_FALSE(world::can_resupply_vehicle(f.registry, tank));
    EXPECT_EQ(diesel_of(f, tank), 10);
    EXPECT_EQ(f.carried(tank).count(world::items::Ammo), 0);
}

TEST(ResupplySystem, AVehicleTheUnitsDriveIsNotResuppliedByThePlayersRequest) {
    // Given: a unit-crewed tank next to an outpost
    Fixture f;
    add_outpost(f, {2, 0}, 5000, 500);
    const core::EntityId tank = crewed_tank(f, {1.5f, 0.5f}, 10, 0);

    // When
    f.bus.publish(world::VehicleResupplyRequested{tank});

    // Then
    EXPECT_EQ(diesel_of(f, tank), 10);
}
