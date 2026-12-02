#include <gtest/gtest.h>

#include <utility>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/items/item.hpp"
#include "scene/world/core/systems/aimed_fire_system.hpp"

namespace {

constexpr world::FactionId Us{1};
constexpr world::FactionId Them{2};
constexpr world::WorldPoint East{1.0f, 0.0f};

const world::AimedWeaponStats Handgun = world::aimed_weapon_stats(world::PlayerWeapon::Handgun);
const world::AimedWeaponStats Shotgun = world::aimed_weapon_stats(world::PlayerWeapon::Shotgun);

struct Fixture {
    Fixture() {
        shooter = registry.create("Player");
        registry.add(shooter, world::Position{{0.0f, 0.0f}});
        registry.add(shooter, world::Loadout{});
        registry.add(shooter, world::SolidInventory{2});
        world::set_owner(registry, shooter, Us);
    }

    core::EntityId enemy(world::WorldPoint at) {
        const core::EntityId id = registry.create("Enemy");
        registry.add(id, world::Position{at});
        registry.add(id, world::Health{});
        world::set_owner(registry, id, Them);
        return id;
    }

    void give_ammo(int count) {
        registry.get<world::SolidInventory>(shooter)->add(world::items::Ammo, count);
    }
    int ammo() const {
        return registry.get<world::SolidInventory>(shooter)->count(world::items::Ammo);
    }
    int health(core::EntityId id) const { return registry.get<world::Health>(id)->current; }

    void fire(world::WorldPoint direction = East) {
        bus.publish(world::AimedShotRequested{shooter, direction});
    }
    void equip(world::PlayerWeapon weapon) {
        bus.publish(world::WeaponEquipRequested{shooter, weapon});
    }

    core::Registry registry;
    event::EventBus bus;
    world::AimedFireSystem system{registry, bus};
    core::EntityId shooter = 0;
};

} // namespace

TEST(AimedFireSystem, AShotSpendsOneAmmoAndDamagesWhatItHits) {
    // Given
    Fixture f;
    f.give_ammo(5);
    const core::EntityId target = f.enemy({3.0f, 0.0f});
    int traced = 0;
    auto counter = event::subscribe_scoped<world::AimedShotFired>(
        f.bus, [&](const world::AimedShotFired& shot) { traced += static_cast<int>(shot.ends.size()); });

    // When
    f.fire();

    // Then
    EXPECT_EQ(f.ammo(), 4);
    EXPECT_EQ(f.health(target), world::MaxHealth - Handgun.damage);
    EXPECT_EQ(traced, 1);
}

TEST(AimedFireSystem, EveryShotgunPelletThatHitsDealsItsDamage) {
    // Given: an enemy right in front, where every pellet of the cone reaches it
    Fixture f;
    f.give_ammo(5);
    // (tough enough to survive the whole blast)
    const core::EntityId target = f.enemy({0.5f, 0.0f});
    constexpr int Tough = 1000;
    f.registry.get<world::Health>(target)->current = Tough;
    f.equip(world::PlayerWeapon::Shotgun);

    // When
    f.fire();

    // Then
    EXPECT_EQ(f.ammo(), 4);
    EXPECT_EQ(f.health(target), Tough - Shotgun.pellets * Shotgun.damage);
}

TEST(AimedFireSystem, WithoutAmmoNothingIsFired) {
    // Given
    Fixture f;
    const core::EntityId target = f.enemy({3.0f, 0.0f});

    // When
    f.fire();

    // Then
    EXPECT_EQ(f.health(target), world::MaxHealth);
}

TEST(AimedFireSystem, TheNextShotWaitsForTheCooldown) {
    // Given
    Fixture f;
    f.give_ammo(5);
    const core::EntityId target = f.enemy({3.0f, 0.0f});
    f.fire();

    // When: once right away, once after the cooldown
    f.fire();
    const int after_early_shot = f.health(target);
    f.system.update(Handgun.cooldown);
    f.fire();

    // Then
    EXPECT_EQ(after_early_shot, world::MaxHealth - Handgun.damage);
    EXPECT_EQ(f.health(target), world::MaxHealth - 2 * Handgun.damage);
    EXPECT_EQ(f.ammo(), 3);
}

TEST(AimedFireSystem, EquippingSwitchesTheWeaponFired) {
    // Given: an enemy within the handgun's range but beyond the shotgun's
    Fixture f;
    f.give_ammo(5);
    const core::EntityId target = f.enemy({Shotgun.range + 1.0f, 0.0f});

    // When
    f.equip(world::PlayerWeapon::Shotgun);
    f.fire();
    const int with_shotgun = f.health(target);
    f.system.update(Shotgun.cooldown);
    f.equip(world::PlayerWeapon::Handgun);
    f.fire();

    // Then
    EXPECT_EQ(with_shotgun, world::MaxHealth);
    EXPECT_EQ(f.health(target), world::MaxHealth - Handgun.damage);
}

TEST(AimedFireSystem, AKilledTargetIsDestroyed) {
    // Given
    Fixture f;
    f.give_ammo(5);
    const core::EntityId target = f.enemy({3.0f, 0.0f});
    f.registry.get<world::Health>(target)->current = Handgun.damage;

    // When
    f.fire();

    // Then
    EXPECT_FALSE(f.registry.is_alive(target));
}

namespace {

// A tank of ours on the origin with the Battle Tank's cannon and `ammo` shells, crewed or
// empty.
core::EntityId tank(Fixture& f, int ammo, bool crewed) {
    const core::EntityId id = f.registry.create("Tank");
    f.registry.add(id, world::Position{{0.0f, 0.0f}});
    f.registry.add(id, world::Shooter{});
    f.registry.add(id, world::MountedWeapon{world::TankCannon});
    f.registry.add(id, world::SolidInventory{2}).add(world::items::Ammo, ammo);
    world::Vehicle vehicle{6, {}, "tank"};
    if (crewed) {
        vehicle.passengers.push_back(f.shooter);
        f.registry.add(f.shooter, world::Passenger{id});
    }
    f.registry.add(id, std::move(vehicle));
    world::set_owner(f.registry, id, Us);
    return id;
}

} // namespace

TEST(AimedFireSystem, ACrewedTankFiresItsCannonAlongTheAimWithItsOwnAmmo) {
    // Given: an enemy behind another, in line
    Fixture f;
    const core::EntityId cannon = tank(f, 5, true);
    const core::EntityId near = f.enemy({3.0f, 0.0f});
    const core::EntityId far = f.enemy({5.0f, 0.0f});

    // When
    f.bus.publish(world::AimedShotRequested{cannon, East});

    // Then
    EXPECT_EQ(f.health(near), world::MaxHealth - world::TankCannon.damage);
    EXPECT_EQ(f.health(far), world::MaxHealth);
    EXPECT_EQ(f.registry.get<world::SolidInventory>(cannon)->count(world::items::Ammo), 4);
}

TEST(AimedFireSystem, TheCannonWaitsForItsCooldown) {
    // Given
    Fixture f;
    const core::EntityId cannon = tank(f, 5, true);
    const core::EntityId target = f.enemy({3.0f, 0.0f});
    f.bus.publish(world::AimedShotRequested{cannon, East});

    // When
    f.bus.publish(world::AimedShotRequested{cannon, East});

    // Then
    EXPECT_EQ(f.health(target), world::MaxHealth - world::TankCannon.damage);
    EXPECT_EQ(f.registry.get<world::SolidInventory>(cannon)->count(world::items::Ammo), 4);
}

TEST(AimedFireSystem, AnEmptyTankDoesNotFire) {
    // Given
    Fixture f;
    const core::EntityId cannon = tank(f, 5, false);
    const core::EntityId target = f.enemy({3.0f, 0.0f});

    // When
    f.bus.publish(world::AimedShotRequested{cannon, East});

    // Then
    EXPECT_EQ(f.health(target), world::MaxHealth);
}
