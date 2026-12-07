#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/ai/threat_map.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"

namespace {

constexpr world::FactionId Rival{2};

core::EntityId soldier(core::Registry& registry, world::WorldPoint at, world::FactionId faction) {
    const core::EntityId id = world::spawn_soldier(registry, "Soldier", at);
    world::set_owner(registry, id, faction);
    return id;
}

} // namespace

TEST(ThreatMap, DangerIsTheStrengthOfOtherFactionsArmedUnitsNearby) {
    // Given: two player soldiers near (5, 5), one far away, a rival's own soldier and a
    // player worker (unarmed) on the spot
    core::Registry registry;
    soldier(registry, {5.5f, 5.5f}, world::PlayerFaction);
    soldier(registry, {9.5f, 3.5f}, world::PlayerFaction);
    soldier(registry, {200.5f, 5.5f}, world::PlayerFaction);
    soldier(registry, {5.5f, 5.5f}, Rival);
    world::set_owner(registry, world::spawn_worker(registry, "Worker", {5.5f, 5.5f}), world::PlayerFaction);
    world::ThreatMap map;

    // When
    map.rebuild(registry);

    // Then
    EXPECT_FLOAT_EQ(map.danger_for(Rival, {5, 5}, 24), 2.0f);
    EXPECT_FLOAT_EQ(map.danger_for(world::PlayerFaction, {5, 5}, 24), 1.0f);
    EXPECT_FLOAT_EQ(map.danger_for(Rival, {100, 100}, 24), 0.0f);
}

TEST(ThreatMap, AUnitCountsByItsHealthAndPassengersCountThroughTheirVehicle) {
    // Given: a full-health tank carrying a soldier, and a soldier at half health
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {5.5f, 5.5f});
    world::set_owner(registry, tank, world::PlayerFaction);
    const core::EntityId crew = soldier(registry, {5.5f, 5.5f}, world::PlayerFaction);
    world::board(registry, tank, crew);
    const core::EntityId hurt = soldier(registry, {6.5f, 5.5f}, world::PlayerFaction);
    registry.get<world::Health>(hurt)->current = world::MaxHealth / 2;
    world::ThreatMap map;

    // When
    map.rebuild(registry);

    // Then: the tank's 400 health = 4, the hurt soldier 0.5, the passenger nothing more
    EXPECT_FLOAT_EQ(map.danger_for(Rival, {5, 5}, 24), 4.5f);
}

TEST(ThreatMap, UnitsTheAskingFactionDoesNotSeeAddNoDanger) {
    // Given: a rival soldier at the origin sees its own chunk; the player soldiers there and
    // in a chunk it does not see
    core::Registry registry;
    soldier(registry, {5.5f, 5.5f}, Rival);
    soldier(registry, {6.5f, 5.5f}, world::PlayerFaction);
    soldier(registry, {-5.5f, 5.5f}, world::PlayerFaction);
    world::FogOfWar fog{0};
    fog.update(registry);
    world::ThreatMap map;

    // When
    map.rebuild(registry, &fog);

    // Then: only the soldier on its chunk counts
    EXPECT_FLOAT_EQ(map.danger_for(Rival, {0, 5}, 24), 1.0f);
}
