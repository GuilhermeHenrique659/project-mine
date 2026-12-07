#include <gtest/gtest.h>

#include "game/save_game.hpp"
#include "scene/world/world_model.hpp"
#include "support/always_hit.hpp"
#include "support/fake_input.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/dodge.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/items/item.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/fog/fog_save.hpp"
#include "scene/world/core/ai/ai_bases.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/terrain/terrain.hpp"

#include <cmath>
#include <optional>
#include <set>
#include <string>

namespace {

::world::WorldPoint player_position(const scene::world::WorldModel& model) {
    const auto* position = model.registry().get<::world::Position>(model.player_id());
    return position == nullptr ? ::world::WorldPoint{-999.0f, -999.0f} : position->point;
}

} // namespace

TEST(WorldModel, PlayerStartsAtTheWorldOriginAndCanBeFound) {
    // Given / When
    event::EventBus bus;
    FakeInput input;
    const scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // Then
    const core::Entity* player = model.registry().find(model.player_id());
    ASSERT_NE(player, nullptr);
    EXPECT_EQ(player->label, "Player");
    EXPECT_FLOAT_EQ(player_position(model).x, 0.0f);
    EXPECT_FLOAT_EQ(player_position(model).y, 0.0f);
}

TEST(WorldModel, UpdatingWithADirectionMovesThePlayer) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    input.keyboard.down = {input::Key::S, input::Key::D}; // screen down-right = world +x

    // When
    model.update(0.5f);

    // Then
    EXPECT_GT(player_position(model).x, 0.0f);
    EXPECT_FLOAT_EQ(player_position(model).y, 0.0f);
}

TEST(WorldModel, CameraFollowsThePlayerAsItMoves) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    input.keyboard.down = {input::Key::S, input::Key::D}; // screen down-right = world +x

    // When
    model.update(0.5f);

    // Then: the camera is on where the player is after this frame's movement
    ASSERT_GT(player_position(model).x, 0.0f);
    EXPECT_FLOAT_EQ(model.camera().center.x, player_position(model).x);
    EXPECT_FLOAT_EQ(model.camera().center.y, player_position(model).y);
}

TEST(WorldModel, TogglingPauseOpensAndClosesThePause) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const bool paused_at_start = model.is_paused();

    // When
    model.toggle_pause();
    const bool paused_after_first = model.is_paused();
    model.toggle_pause();

    // Then
    EXPECT_FALSE(paused_at_start);
    EXPECT_TRUE(paused_after_first);
    EXPECT_FALSE(model.is_paused());
}

TEST(WorldModel, ThePlayerDoesNotMoveWhilePaused) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    input.keyboard.down = {input::Key::S, input::Key::D}; // screen down-right = world +x
    model.toggle_pause();

    // When
    model.update(0.5f);

    // Then
    EXPECT_FLOAT_EQ(player_position(model).x, 0.0f);
}

TEST(WorldModel, ClearingTheDirectionStopsThePlayer) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    input.keyboard.down = {input::Key::A, input::Key::S}; // screen down-left = world +y
    model.update(0.5f);
    const ::world::WorldPoint stopped_at = player_position(model);

    // When
    input.keyboard.down.clear();
    model.update(0.5f);

    // Then
    EXPECT_GT(stopped_at.y, 0.0f);
    EXPECT_FLOAT_EQ(player_position(model).x, stopped_at.x);
    EXPECT_FLOAT_EQ(player_position(model).y, stopped_at.y);
}

TEST(WorldModel, TerrainIsGeneratedFromTheSavedSeed) {
    // Given
    event::EventBus bus;
    FakeInput input;

    // When
    const scene::world::WorldModel first(bus, input.handler, game::SaveGame{"A", 0, 4242});
    const scene::world::WorldModel loaded(bus, input.handler, game::SaveGame{"A", 0, 4242});

    // Then: a loaded save recreates the same world
    EXPECT_EQ(first.terrain().seed(), 4242u);
    for (int y = -30; y <= 30; ++y) {
        for (int x = -30; x <= 30; ++x) {
            ASSERT_EQ(first.terrain().tile_at({x, y}), loaded.terrain().tile_at({x, y}));
        }
    }
}

namespace {

game::SaveGame save_with_player_at(float x, float y) {
    game::SaveGame save{"Alpha", 0, 1};
    save.entities = {{"character",
                      "Player",
                      {{"position.x", std::to_string(x)},
                       {"position.y", std::to_string(y)},
                       {"state", "Idle"},
                       {"player", "1"}}}};
    return save;
}

} // namespace

TEST(WorldModel, PlayerStartsWhereTheSaveLeftItWithTheCameraThere) {
    // Given
    event::EventBus bus;
    FakeInput input;
    const game::SaveGame save = save_with_player_at(7.0f, -3.0f);

    // When
    const scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);

    // Then
    EXPECT_FLOAT_EQ(player_position(model).x, 7.0f);
    EXPECT_FLOAT_EQ(player_position(model).y, -3.0f);
    EXPECT_FLOAT_EQ(model.camera().center.x, 7.0f);
    EXPECT_FLOAT_EQ(model.camera().center.y, -3.0f);
}

TEST(WorldModel, SaveGameHoldsThePlayerCurrentPositionAndIdle) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_player_at(1.0f, 1.0f), AlwaysHit);
    input.keyboard.down = {input::Key::S, input::Key::D}; // world +x
    model.update(0.5f);

    // When
    game::SaveGame saved = model.save_game();

    // Then: moved, yet saved as standing (the fog record beside it is not an entity)
    std::erase_if(saved.entities, [](const game::EntityRecord& record) {
        return record.archetype == world::FogArchetype;
    });
    ASSERT_EQ(saved.entities.size(), 1u);
    EXPECT_GT(std::stof(saved.entities[0].fields.at("position.x")), 1.0f);
    EXPECT_EQ(saved.entities[0].fields.at("state"), "Idle");
    EXPECT_EQ(saved.name, "Alpha");
}

TEST(WorldModel, SaveWithoutEntitiesStillSpawnsThePlayerAtTheOriginWithATank) {
    // Given
    event::EventBus bus;
    FakeInput input;
    const game::SaveGame save{"Alpha", 0, 1};

    // When
    const scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);

    // Then
    EXPECT_EQ(model.registry().find(model.player_id())->label, "Player");
    EXPECT_FLOAT_EQ(player_position(model).x, 0.0f);
    // The player, the starting Battle Tank and the commanders of the AI bases.
    const auto entities = model.save_game().entities;
    ASSERT_EQ(entities.size(), 2u + ::world::AiBaseCount);
    EXPECT_EQ(entities[1].archetype, ::world::BattleTankArchetype);
    EXPECT_EQ(entities[2].archetype, ::world::AiCommanderArchetype);
}

namespace {

// The finished headquarters of factions other than the player's, and their workers.
struct AiBases {
    int headquarters = 0;
    int workers = 0;
};

AiBases ai_bases(const scene::world::WorldModel& model) {
    AiBases found;
    const core::Registry& registry = model.registry();
    for (const core::Entity& entity : registry.entities()) {
        const ::world::FactionId faction = ::world::owner_of(registry, entity.id);
        if (faction == ::world::PlayerFaction || faction == ::world::NoFaction) {
            continue;
        }
        const auto* building = registry.get<::world::Building>(entity.id);
        if (building != nullptr && building->type == ::world::BuildingType::Headquarters &&
            ::world::find_headquarters(registry, faction) == entity.id) {
            ++found.headquarters;
        }
        found.workers += registry.has<::world::Worker>(entity.id) ? 1 : 0;
    }
    return found;
}

} // namespace

TEST(WorldModel, ANewGameFoundsTheAiBasesWithTheirWorkersFarFromThePlayer) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", 0, 1}, AlwaysHit);

    // When
    model.update(scene::world::SimulationTick);

    // Then
    const AiBases bases = ai_bases(model);
    EXPECT_EQ(bases.headquarters, ::world::AiBaseCount);
    EXPECT_EQ(bases.workers, ::world::AiBaseCount * ::world::HeadquartersWorkers);
    for (const core::Entity& entity : model.registry().entities()) {
        const auto* building = model.registry().get<::world::Building>(entity.id);
        if (building != nullptr && ::world::owner_of(model.registry(), entity.id) != ::world::PlayerFaction) {
            EXPECT_GT(std::hypot(building->tile.x, building->tile.y), ::world::StartingAreaRadius);
        }
    }
}

TEST(WorldModel, EachAiBaseBuildsAnIronMineOfItsOwnWithinAMinute) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", 0, 1}, AlwaysHit);

    // When: one minute of play
    for (int second = 0; second < 60; ++second) {
        model.update(1.0f);
    }

    // Then: a finished mine on iron ore for every AI faction
    const core::Registry& registry = model.registry();
    std::set<std::uint16_t> with_mine;
    for (const core::Entity& entity : registry.entities()) {
        const auto* building = registry.get<::world::Building>(entity.id);
        const ::world::FactionId faction = ::world::owner_of(registry, entity.id);
        if (building != nullptr && building->type == ::world::BuildingType::Mine &&
            !registry.has<::world::ConstructionSite>(entity.id) && faction != ::world::PlayerFaction &&
            model.terrain().tile_at(building->tile) == ::world::TileType::IronOre) {
            with_mine.insert(static_cast<std::uint16_t>(faction));
        }
    }
    EXPECT_EQ(with_mine.size(), static_cast<std::size_t>(::world::AiBaseCount));
}

TEST(WorldModel, ALoadedGameKeepsItsAiBasesAndFoundsNoNewOnes) {
    // Given: a new game with its bases founded, saved
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", 0, 1}, AlwaysHit);
    model.update(scene::world::SimulationTick);
    const game::SaveGame saved = model.save_game();

    // When
    event::EventBus other_bus;
    scene::world::WorldModel loaded(other_bus, input.handler, saved, AlwaysHit);
    loaded.update(scene::world::SimulationTick);

    // Then
    const AiBases bases = ai_bases(loaded);
    EXPECT_EQ(bases.headquarters, ::world::AiBaseCount);
    EXPECT_EQ(bases.workers, ::world::AiBaseCount * ::world::HeadquartersWorkers);
    int commanders = 0;
    for (const core::Entity& entity : loaded.registry().entities()) {
        commanders += loaded.registry().has<::world::AiCommander>(entity.id) ? 1 : 0;
    }
    EXPECT_EQ(commanders, ::world::AiBaseCount);
}

TEST(WorldModel, SaveWithoutAPlayerRecordGetsADefaultPlayer) {
    // Given
    game::SaveGame save{"Alpha", 0, 1};
    save.entities = {{"character", "Guard", {{"position.x", "5"}, {"position.y", "5"}}}};
    event::EventBus bus;
    FakeInput input;

    // When
    const scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);

    // Then
    EXPECT_EQ(model.registry().find(model.player_id())->label, "Player");
    EXPECT_FLOAT_EQ(player_position(model).x, 0.0f);
}

TEST(WorldModel, ZoomingChangesTheCameraZoom) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    model.zoom_camera(-2.0f);

    // Then
    EXPECT_LT(model.camera().zoom, 1.0f);
}

TEST(WorldModel, ZoomingIsIgnoredWhilePaused) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_pause();

    // When
    model.zoom_camera(2.0f);

    // Then
    EXPECT_FLOAT_EQ(model.camera().zoom, 1.0f);
}

TEST(WorldModel, ZoomingIsIgnoredWhileThePlayerMenuIsOpen) {
    // Given: the wheel scrolls the menu's pages instead
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_player_menu();

    // When
    model.zoom_camera(2.0f);

    // Then
    ASSERT_TRUE(model.is_player_menu_open());
    EXPECT_FLOAT_EQ(model.camera().zoom, 1.0f);
}

TEST(WorldModel, TogglingThePlayerMenuOpensAndClosesIt) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const bool open_at_start = model.is_player_menu_open();

    // When
    model.toggle_player_menu();
    const bool open_after_first = model.is_player_menu_open();
    model.toggle_player_menu();

    // Then
    EXPECT_FALSE(open_at_start);
    EXPECT_TRUE(open_after_first);
    EXPECT_FALSE(model.is_player_menu_open());
}

TEST(WorldModel, ThePlayerKeepsWalkingWhileThePlayerMenuIsOpen) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_player_menu();
    input.keyboard.down.insert(input::Key::D);

    // When
    model.update(0.5f);

    // Then
    const ::world::WorldPoint at = player_position(model);
    EXPECT_FALSE(at.x == 0.0f && at.y == 0.0f);
}

TEST(WorldModel, ThePlayerMenuDoesNotOpenWhilePaused) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_pause();

    // When
    model.toggle_player_menu();

    // Then
    EXPECT_FALSE(model.is_player_menu_open());
}

TEST(WorldModel, CancelClosesTheOpenPlayerMenuInsteadOfPausing) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_player_menu();

    // When
    model.cancel();

    // Then
    EXPECT_FALSE(model.is_player_menu_open());
    EXPECT_FALSE(model.is_paused());
}

TEST(WorldModel, CancelTogglesThePauseWhenThePlayerMenuIsClosed) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    model.cancel();
    const bool paused_after_first = model.is_paused();
    model.cancel();

    // Then
    EXPECT_TRUE(paused_after_first);
    EXPECT_FALSE(model.is_paused());
}

TEST(WorldModel, BuildBarOpensAndClosesWhenToggled) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    model.toggle_build_bar();
    const bool open_after_first = model.is_build_bar_open();
    model.toggle_build_bar();

    // Then
    EXPECT_TRUE(open_after_first);
    EXPECT_FALSE(model.is_build_bar_open());
}

TEST(WorldModel, BuildBarCannotBeOpenedWhilePaused) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_pause();

    // When
    model.toggle_build_bar();

    // Then
    EXPECT_FALSE(model.is_build_bar_open());
}

TEST(WorldModel, ARequestedHeadquartersIsBuiltAndSurvivesASave) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const ::world::Construction& hq =
        *::world::find_construction(::world::BuildingType::Headquarters);
    const auto before = model.build_status(hq);

    // When
    model.request_build(::world::BuildingType::Headquarters, {-7, -7});
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(before, ::world::BuildResult::Ok);
    EXPECT_EQ(model.build_status(hq), ::world::BuildResult::AlreadyExists);
    event::EventBus other_bus;
    const scene::world::WorldModel loaded(other_bus, input.handler, model.save_game());
    EXPECT_TRUE(::world::has_headquarters(loaded.registry(), ::world::PlayerFaction));
}

namespace {

// The first tile a Mine can be built on (solid ore, not crude oil).
std::optional<::world::TileCoord> find_ore(const ::world::Terrain& terrain) {
    for (int x = -60; x < 60; ++x) {
        for (int y = -60; y < 60; ++y) {
            const ::world::TileType type = terrain.tile_at({x, y});
            if (::world::is_ore(type) && type != ::world::TileType::CrudeOil) {
                return ::world::TileCoord{x, y};
            }
        }
    }
    return std::nullopt;
}

// A save whose player stands next to `tile` with 100 iron ore, and a headquarters.
game::SaveGame save_next_to(::world::TileCoord tile) {
    game::SaveGame save{"Alpha", {}};
    save.entities.push_back({"character", "Player",
                             {{"position.x", std::to_string(tile.x + 1.5f)},
                              {"position.y", std::to_string(tile.y + 0.5f)},
                              {"player", "1"},
                              {"inventory.0", "IronOre:100"}}});
    save.entities.push_back(
        {"building", "Headquarters", {{"building.type", "Headquarters"}, {"building.x", "0"}, {"building.y", "0"}}});
    return save;
}

float site_progress(const scene::world::WorldModel& model, ::world::TileCoord tile) {
    for (const core::Entity& entity : model.registry().entities()) {
        const auto* building = model.registry().get<::world::Building>(entity.id);
        const auto* site = model.registry().get<::world::ConstructionSite>(entity.id);
        if (building != nullptr && site != nullptr && building->tile == tile) {
            return site->progress;
        }
    }
    return -1.0f;
}

} // namespace

TEST(WorldModel, ANewPlayerStartsWith200IronOre) {
    // Given / When
    event::EventBus bus;
    FakeInput input;
    const scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // Then
    const auto* inventory = model.registry().get<::world::SolidInventory>(model.player_id());
    ASSERT_NE(inventory, nullptr);
    EXPECT_EQ(inventory->count(::world::items::IronOre), 200);
}

TEST(WorldModel, ThePlayerBuildsTheSiteItWorksOnOnlyWhileWorking) {
    // Given
    event::EventBus bus;
    FakeInput input;
    const auto ore = find_ore(::world::Terrain(game::SaveGame{"Alpha", {}}.seed));
    ASSERT_TRUE(ore);
    scene::world::WorldModel model(bus, input.handler, save_next_to(*ore), AlwaysHit);
    model.request_build(::world::BuildingType::Mine, *ore);
    model.update(scene::world::SimulationTick);
    ASSERT_FLOAT_EQ(site_progress(model, *ore), 0.0f);

    // When
    model.work_on(*ore);
    model.update(1.0f);
    const float while_working = site_progress(model, *ore);
    model.work_on(std::nullopt);
    model.update(1.0f);

    // Then
    EXPECT_FLOAT_EQ(while_working, ::world::CharacterBuildRate);
    EXPECT_FLOAT_EQ(site_progress(model, *ore), ::world::CharacterBuildRate);
}

namespace {

// save_next_to(tile) plus a finished mine on `tile` holding 40 coal.
game::SaveGame save_with_mine(::world::TileCoord tile) {
    game::SaveGame save = save_next_to(tile);
    save.entities.push_back({"building", "Mine",
                             {{"building.type", "Mine"},
                              {"building.x", std::to_string(tile.x)},
                              {"building.y", std::to_string(tile.y)},
                              {"inventory.0", "Coal:40"}}});
    return save;
}

struct MineWorld {
    event::EventBus bus;
    FakeInput input;
    ::world::TileCoord ore = *find_ore(::world::Terrain(game::SaveGame{"Alpha", {}}.seed));
    scene::world::WorldModel model{bus, input.handler, save_with_mine(ore)};

    int coal(core::EntityId id) const {
        return model.registry().get<::world::SolidInventory>(id)->count(::world::items::Coal);
    }
};

} // namespace

TEST(WorldModel, OpeningTheTransferOnAMineInReachLetsItemsMoveToThePlayer) {
    // Given
    MineWorld w;

    // When
    w.model.open_transfer(w.ore);
    const core::EntityId mine = w.model.transfer_target();
    w.model.request_transfer(mine, w.model.player_id(), ::world::items::Coal, 40);
    w.model.update(scene::world::SimulationTick);

    // Then
    ASSERT_NE(mine, 0u);
    EXPECT_EQ(w.model.registry().get<::world::Building>(mine)->type, ::world::BuildingType::Mine);
    EXPECT_EQ(w.coal(mine), 0);
    EXPECT_EQ(w.coal(w.model.player_id()), 40);
}

TEST(WorldModel, TheTransferDoesNotOpenOnABuildingOutOfReachOrWithoutAnInventory) {
    // Given
    MineWorld w;

    // When: the headquarters on (0, 0) is far from the player and has no inventory
    w.model.open_transfer({0, 0});

    // Then
    EXPECT_EQ(w.model.transfer_target(), 0u);
}

TEST(WorldModel, TheTransferDoesNotOpenOnAnotherFactionsBuilding) {
    // Given: the mine within reach belongs to a rival
    event::EventBus bus;
    FakeInput input;
    const ::world::TileCoord ore = *find_ore(::world::Terrain(game::SaveGame{"Alpha", {}}.seed));
    game::SaveGame save = save_with_mine(ore);
    save.entities.back().fields["owner"] = "2";
    scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);

    // When
    model.open_transfer(ore);

    // Then
    EXPECT_EQ(model.transfer_target(), 0u);
}

TEST(WorldModel, WalkingOutOfReachClosesTheTransfer) {
    // Given
    MineWorld w;
    w.model.open_transfer(w.ore);
    w.input.keyboard.down = {input::Key::S, input::Key::D}; // walk away along world +x

    // When
    for (int frame = 0; frame < 40; ++frame) {
        w.model.update(0.1f);
    }

    // Then
    EXPECT_EQ(w.model.transfer_target(), 0u);
}

TEST(WorldModel, CancelClosesTheTransferBeforePausing) {
    // Given
    MineWorld w;
    w.model.open_transfer(w.ore);

    // When
    w.model.cancel();

    // Then
    EXPECT_EQ(w.model.transfer_target(), 0u);
    EXPECT_FALSE(w.model.is_paused());
}

TEST(WorldModel, AFrameShorterThanATickDoesNotAdvanceTheSimulation) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    input.keyboard.down = {input::Key::S, input::Key::D};

    // When
    model.update(scene::world::SimulationTick / 2.0f);

    // Then
    EXPECT_FLOAT_EQ(player_position(model).x, 0.0f);
}

TEST(WorldModel, ThePlayerWalksTheSameDistanceWhateverTheFrameRate) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel fast(bus, input.handler, game::SaveGame{"Alpha", {}});
    scene::world::WorldModel slow(bus, input.handler, game::SaveGame{"Alpha", {}});
    input.keyboard.down = {input::Key::S, input::Key::D};

    // When: one second at 144 fps and at 7 fps
    for (int frame = 0; frame < 144; ++frame) {
        fast.update(1.0f / 144.0f);
    }
    for (int frame = 0; frame < 7; ++frame) {
        slow.update(1.0f / 7.0f);
    }

    // Then: both ran exactly the same ticks
    EXPECT_FLOAT_EQ(player_position(fast).x, player_position(slow).x);
}

TEST(WorldModel, ARequestedBuildIsAppliedOnTheNextTickNotWhenRequested) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const ::world::Construction& hq =
        *::world::find_construction(::world::BuildingType::Headquarters);

    // When
    model.request_build(::world::BuildingType::Headquarters, {-7, -7});
    const auto before_tick = model.build_status(hq);
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(before_tick, ::world::BuildResult::Ok);
    EXPECT_EQ(model.build_status(hq), ::world::BuildResult::AlreadyExists);
}

TEST(WorldModel, RequestsMadeWhilePausedWaitForTheSimulationToResume) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const ::world::Construction& hq =
        *::world::find_construction(::world::BuildingType::Headquarters);
    model.toggle_pause();
    model.request_build(::world::BuildingType::Headquarters, {-7, -7});

    // When
    model.update(scene::world::SimulationTick);
    const auto while_paused = model.build_status(hq);
    model.toggle_pause();
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(while_paused, ::world::BuildResult::Ok);
    EXPECT_EQ(model.build_status(hq), ::world::BuildResult::AlreadyExists);
}

TEST(WorldModel, ZoomingIsIgnoredWhileATransferIsOpen) {
    // Given: a storage next to the player, its transfer open
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"building", "Storage",
                             {{"building.type", "Storage"}, {"building.x", "1"}, {"building.y", "0"}}});
    scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);
    model.open_transfer({1, 0});
    ASSERT_NE(model.transfer_target(), 0u);

    // When
    model.zoom_camera(2.0f);

    // Then
    EXPECT_FLOAT_EQ(model.camera().zoom, 1.0f);
}

namespace {

// A new game (the player at the origin, armed) with one soldier standing on (x, y).
game::SaveGame save_with_soldier_at(const std::string& x, const std::string& y) {
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"soldier", "Soldier",
                             {{"position.x", x}, {"position.y", y}}});
    return save;
}

core::EntityId first_soldier(const scene::world::WorldModel& model) {
    for (const core::Entity& entity : model.registry().entities()) {
        if (model.registry().has<::world::Soldier>(entity.id)) {
            return entity.id;
        }
    }
    return 0;
}

int player_ammo(const scene::world::WorldModel& model) {
    return model.registry().get<::world::SolidInventory>(model.player_id())->count(::world::items::Ammo);
}

} // namespace

TEST(WorldModel, ANewPlayerStartsWithAWeaponAndAFullStackOfAmmo) {
    // Given / When
    event::EventBus bus;
    FakeInput input;
    const scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // Then
    const auto* inventory = model.registry().get<::world::SolidInventory>(model.player_id());
    EXPECT_EQ(inventory->count(::world::items::Weapon), 1);
    EXPECT_EQ(inventory->count(::world::items::Ammo), ::world::items::Ammo.max_stack);
}

TEST(WorldModel, ANewPlayerAndItsStartingTankBelongToThePlayerFaction) {
    // Given / When
    event::EventBus bus;
    FakeInput input;
    const scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // Then
    const core::EntityId tank =
        ::world::nearest_vehicle(model.registry(), ::world::StartingTankPosition, 1.0f, ::world::PlayerFaction);
    ASSERT_NE(tank, 0u);
    EXPECT_EQ(model.faction(), ::world::PlayerFaction);
    EXPECT_EQ(::world::owner_of(model.registry(), tank), ::world::PlayerFaction);
}

TEST(WorldModel, ShootingATileWithATargetInRangeHitsIt) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("2.5", "2.5"), AlwaysHit);
    const core::EntityId soldier = first_soldier(model);

    // When
    model.shoot_at({2, 2});
    model.update(scene::world::SimulationTick);

    // Then
    const int damage = ::world::weapon_stats(::world::ItemType::Weapon)->damage;
    EXPECT_EQ(model.registry().get<::world::Health>(soldier)->current, ::world::MaxHealth - damage);
    EXPECT_EQ(player_ammo(model), ::world::StartingAmmo - 1);
}

TEST(WorldModel, ShootingATargetOutOfRangeDoesNothing) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("10.5", "10.5"), AlwaysHit);
    const core::EntityId soldier = first_soldier(model);

    // When
    model.shoot_at({10, 10});
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(model.registry().get<::world::Health>(soldier)->current, ::world::MaxHealth);
    EXPECT_EQ(player_ammo(model), ::world::StartingAmmo);
    EXPECT_TRUE(model.shot_traces().empty());
}

TEST(WorldModel, ShootingAnEmptyTileDoesNothing) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("2.5", "2.5"), AlwaysHit);

    // When
    model.shoot_at({1, 3});
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(player_ammo(model), ::world::StartingAmmo);
}

TEST(WorldModel, AFiredShotLeavesATraceFromShooterToTargetThatFades) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("2.5", "2.5"), AlwaysHit);
    model.shoot_at({2, 2});

    // When
    model.update(scene::world::SimulationTick);
    const std::vector<scene::world::ShotTrace> fired = model.shot_traces();
    model.update(scene::world::ShotTraceDuration);

    // Then
    ASSERT_EQ(fired.size(), 1u);
    EXPECT_FLOAT_EQ(fired[0].from.x, 0.0f);
    EXPECT_FLOAT_EQ(fired[0].to.x, 2.5f);
    EXPECT_FLOAT_EQ(fired[0].to.y, 2.5f);
    EXPECT_TRUE(model.shot_traces().empty());
}

TEST(WorldModel, OrderingSelectedSoldiersOntoATargetMakesTheArmedOnesShootIt) {
    // Given: an armed soldier on (1.5, 1.5) and another soldier on (3.5, 3.5)
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"soldier", "Shooter",
                             {{"position.x", "1.5"}, {"position.y", "1.5"},
                              {"inventory.0", "Weapon:1"}, {"inventory.1", "Ammo:10"}}});
    save.entities.push_back({"soldier", "Target", {{"position.x", "3.5"}, {"position.y", "3.5"}}});
    scene::world::WorldModel model(bus, input.handler, std::move(save), AlwaysHit);
    const core::EntityId shooter = first_soldier(model);
    const core::EntityId target = shooter + 1;
    const ::world::IsoProjection projection = model.camera().projection(1280.0f, 720.0f);
    const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 1.5f});
    model.select_units(projection, {at.x - 5, at.y - 5}, {at.x + 5, at.y + 5});

    // When
    model.order_units({3, 3});
    model.update(scene::world::SimulationTick);

    // Then
    const int damage = ::world::weapon_stats(::world::ItemType::Weapon)->damage;
    EXPECT_EQ(model.registry().get<::world::Health>(target)->current, ::world::MaxHealth - damage);
    EXPECT_EQ(model.registry().get<::world::SolidInventory>(shooter)->count(::world::items::Ammo), 9);
    EXPECT_FALSE(model.registry().has<::world::PathFollower>(shooter));
}

TEST(WorldModel, APlayerLoadedFromASaveCanShoot) {
    // Given: a saved player carrying a weapon and ammo, and a soldier next to it
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"character", "Player",
                             {{"player", "1"}, {"position.x", "0.5"}, {"position.y", "0.5"},
                              {"inventory.0", "Weapon:1"}, {"inventory.1", "Ammo:10"}}});
    save.entities.push_back({"soldier", "Soldier", {{"position.x", "2.5"}, {"position.y", "2.5"}}});
    scene::world::WorldModel model(bus, input.handler, std::move(save), AlwaysHit);

    // When
    model.shoot_at({2, 2});
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(player_ammo(model), 9);
}

TEST(WorldModel, OrderingSelectedSoldiersOntoABarracksResuppliesThem) {
    // Given: a soldier on (1.5, 0.5) next to a barracks on (2, 0) holding a weapon and ammo
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"soldier", "Soldier", {{"position.x", "1.5"}, {"position.y", "0.5"}}});
    save.entities.push_back({"building", "Barracks",
                             {{"building.type", "Barracks"},
                              {"building.x", "2"},
                              {"building.y", "0"},
                              {"inventory.0", "Weapon:1"},
                              {"inventory.5", "Ammo:100"}}});
    scene::world::WorldModel model(bus, input.handler, std::move(save), AlwaysHit);
    const core::EntityId soldier = first_soldier(model);
    const ::world::IsoProjection projection = model.camera().projection(1280.0f, 720.0f);
    const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 0.5f});
    model.select_units(projection, {at.x - 5, at.y - 5}, {at.x + 5, at.y + 5});

    // When
    model.order_units({3, 1});
    model.update(scene::world::SimulationTick);

    // Then
    const auto* carried = model.registry().get<::world::SolidInventory>(soldier);
    EXPECT_EQ(carried->count(::world::items::Weapon), 1);
    EXPECT_EQ(carried->count(::world::items::Ammo), 100);
}

namespace {

core::EntityId first_tank(const scene::world::WorldModel& model) {
    for (const core::Entity& entity : model.registry().entities()) {
        if (model.registry().has<::world::Vehicle>(entity.id)) {
            return entity.id;
        }
    }
    return 0;
}

bool is_inside(const scene::world::WorldModel& model, core::EntityId id, core::EntityId vehicle) {
    const auto* passenger = model.registry().get<::world::Passenger>(id);
    return passenger != nullptr && passenger->vehicle == vehicle;
}

} // namespace

TEST(WorldModel, TogglingTheVehicleBesideTheStartingTankGetsThePlayerIn) {
    // Given: a new game parks a tank within reach of the player
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const core::EntityId tank = first_tank(model);
    ASSERT_NE(tank, 0u);

    // When
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_TRUE(is_inside(model, model.player_id(), tank));
}

TEST(WorldModel, TogglingTheVehicleAgainGetsThePlayerOut) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);

    // When
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_FALSE(model.registry().has<::world::Passenger>(model.player_id()));
}

TEST(WorldModel, ThePlayerDrivesTheTankAndTheCameraFollows) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const core::EntityId tank = first_tank(model);
    const float start_x = model.registry().get<::world::Position>(tank)->point.x;
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);
    input.keyboard.down = {input::Key::W}; // full throttle; a new tank points along world +x

    // When
    model.update(0.5f);

    // Then
    const ::world::WorldPoint at = model.registry().get<::world::Position>(tank)->point;
    EXPECT_GT(at.x, start_x);
    EXPECT_FLOAT_EQ(player_position(model).x, at.x);
    EXPECT_FLOAT_EQ(model.camera().center.x, at.x);
}

TEST(WorldModel, RightClickingTheTankSendsTheSelectedSoldiersIn) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("1.5", "1.5"), AlwaysHit);
    const core::EntityId tank = first_tank(model);
    const core::EntityId soldier = first_soldier(model);
    const ::world::IsoProjection projection = model.camera().projection(800.0f, 600.0f);
    const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 1.5f});
    model.select_units(projection, {at.x - 5.0f, at.y - 5.0f}, {at.x + 5.0f, at.y + 5.0f});
    ASSERT_EQ(model.selected_units(), std::vector<core::EntityId>{soldier});
    const ::world::TileCoord tank_tile =
        ::world::tile_containing(model.registry().get<::world::Position>(tank)->point);

    // When
    model.order_units(tank_tile);
    model.update(scene::world::SimulationTick);
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_TRUE(is_inside(model, soldier, tank));
}

TEST(WorldModel, RightClickingARivalsTankMakesTheSelectedSoldiersAttackIt) {
    // Given: a selected, armed soldier and a rival's tank on (4, 1)
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save = save_with_soldier_at("1.5", "1.5");
    save.entities.back().fields["inventory.0"] = "Weapon:1";
    save.entities.back().fields["inventory.1"] = "Ammo:100";
    save.entities.push_back({::world::BattleTankArchetype, "Battle Tank",
                             {{"position.x", "4.5"}, {"position.y", "1.5"}, {"owner", "2"}}});
    scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);
    const core::EntityId soldier = first_soldier(model);
    const core::EntityId rival_tank = ::world::vehicle_at(model.registry(), {4, 1});
    ASSERT_NE(rival_tank, 0u);
    const ::world::IsoProjection projection = model.camera().projection(800.0f, 600.0f);
    const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 1.5f});
    model.select_units(projection, {at.x - 5.0f, at.y - 5.0f}, {at.x + 5.0f, at.y + 5.0f});
    ASSERT_EQ(model.selected_units(), std::vector<core::EntityId>{soldier});

    // When
    model.order_units({4, 1});
    model.update(scene::world::SimulationTick);

    // Then
    const auto* order = model.registry().get<::world::AttackOrder>(soldier);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->target, rival_tank);
}

TEST(WorldModel, ShootingFromInsideTheTankFiresItsCannonWithItsAmmo) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("4.5", "4.5"), AlwaysHit);
    const core::EntityId tank = first_tank(model);
    const core::EntityId soldier = first_soldier(model);
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);
    model.request_transfer(model.player_id(), tank, ::world::items::Ammo, 10);
    model.update(scene::world::SimulationTick);
    ASSERT_EQ(model.registry().get<::world::SolidInventory>(tank)->count(::world::items::Ammo), 10);

    // When
    model.shoot_at({4, 4});
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(model.registry().get<::world::Health>(soldier)->current,
              ::world::MaxHealth - ::world::TankCannon.damage);
    EXPECT_EQ(model.registry().get<::world::SolidInventory>(tank)->count(::world::items::Ammo), 9);
    EXPECT_EQ(player_ammo(model), ::world::StartingAmmo - 10);
}

namespace {

// Puts the save's soldier (on (1.5, 1.5), beside the starting tank) into the tank.
void board_the_soldier(scene::world::WorldModel& model) {
    const ::world::IsoProjection projection = model.camera().projection(800.0f, 600.0f);
    const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 1.5f});
    model.select_units(projection, {at.x - 5.0f, at.y - 5.0f}, {at.x + 5.0f, at.y + 5.0f});
    model.order_units({1, 0});
    model.update(scene::world::SimulationTick);
    model.update(scene::world::SimulationTick);
}

void select_the_tank(scene::world::WorldModel& model) {
    const ::world::IsoProjection projection = model.camera().projection(800.0f, 600.0f);
    const ::world::ScreenPoint at = projection.world_to_screen(::world::StartingTankPosition);
    model.select_units(projection, {at.x - 5.0f, at.y - 5.0f}, {at.x + 5.0f, at.y + 5.0f});
}

} // namespace

TEST(WorldModel, ASelectedTankWithUnitsInsideCanBeUnloaded) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("1.5", "1.5"), AlwaysHit);
    board_the_soldier(model);
    ASSERT_TRUE(model.registry().has<::world::Passenger>(first_soldier(model)));

    // When
    select_the_tank(model);

    // Then
    EXPECT_EQ(model.unloadable_vehicles(), std::vector<core::EntityId>{first_tank(model)});
}

TEST(WorldModel, AnEmptyTankCannotBeSelectedAndHasNothingToUnload) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    select_the_tank(model);

    // Then: empty, it takes no orders
    EXPECT_TRUE(model.selected_units().empty());
    EXPECT_TRUE(model.unloadable_vehicles().empty());
}

TEST(WorldModel, TheTankThePlayerSitsInCanBeUnloadedWithoutSelectingIt) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("1.5", "1.5"), AlwaysHit);
    board_the_soldier(model);
    model.clear_selection();

    // When
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);

    // Then: the player alone would not count, the soldier does
    EXPECT_EQ(model.unloadable_vehicles(), std::vector<core::EntityId>{first_tank(model)});
}

TEST(WorldModel, UnloadingLetsTheUnitsOutAndKeepsThePlayerDriving) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("1.5", "1.5"), AlwaysHit);
    board_the_soldier(model);
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);

    // When
    model.unload_vehicles();
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_FALSE(model.registry().has<::world::Passenger>(first_soldier(model)));
    EXPECT_TRUE(is_inside(model, model.player_id(), first_tank(model)));
    EXPECT_TRUE(model.unloadable_vehicles().empty());
}

TEST(WorldModel, SoldiersBoxedTogetherWithAnEmptyTankCanBeSentIntoIt) {
    // Given: a soldier right beside the empty tank, both inside the selection box
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("1.5", "1.5"), AlwaysHit);
    const core::EntityId tank = first_tank(model);
    const core::EntityId soldier = first_soldier(model);
    const ::world::WorldPoint tank_at = model.registry().get<::world::Position>(tank)->point;
    const ::world::IsoProjection projection = model.camera().projection(800.0f, 600.0f);
    const ::world::ScreenPoint a = projection.world_to_screen({1.5f, 1.5f});
    const ::world::ScreenPoint b = projection.world_to_screen(tank_at);
    model.select_units(projection, {std::min(a.x, b.x) - 5.0f, std::min(a.y, b.y) - 5.0f},
                       {std::max(a.x, b.x) + 5.0f, std::max(a.y, b.y) + 5.0f});

    // When
    model.order_units(::world::tile_containing(tank_at));
    for (int tick = 0; tick < 600 && !is_inside(model, soldier, tank); ++tick) {
        model.update(scene::world::SimulationTick);
    }

    // Then
    EXPECT_TRUE(is_inside(model, soldier, tank));
}

TEST(WorldModel, AnArmedEnemySoldierNearThePlayerShootsThem) {
    // Given: an armed rival soldier 3.5 tiles from the player (the starting tank is further)
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"soldier", "Soldier",
                             {{"position.x", "-3.5"}, {"position.y", "0.5"}, {"owner", "2"},
                              {"inventory.0", "Weapon:1"}, {"inventory.1", "Ammo:100"}}});
    scene::world::WorldModel model(bus, input.handler, save, AlwaysHit);

    // When: a second of play
    model.update(1.0f);

    // Then
    EXPECT_LT(model.registry().get<::world::Health>(model.player_id())->current, ::world::MaxHealth);
}

// A save holding one rival soldier on (x, y).
game::SaveGame save_with_enemy_at(const std::string& x, const std::string& y) {
    game::SaveGame save = save_with_soldier_at(x, y);
    save.entities.back().fields["owner"] = "2";
    return save;
}

TEST(WorldModel, AimingShowsWhatTheShotWouldHit) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_enemy_at("2.5", "2.5"), AlwaysHit);
    const core::EntityId soldier = first_soldier(model);

    // When
    model.aim({2.5f, 2.5f});
    const std::vector<::world::Pellet> aimed = model.aim_preview();
    model.stop_aiming();

    // Then
    ASSERT_EQ(aimed.size(), 1u);
    EXPECT_EQ(aimed[0].target, soldier);
    EXPECT_TRUE(model.aim_preview().empty());
}

TEST(WorldModel, FiringWhileAimingHitsWhatIsAlongTheAim) {
    // Given: aiming past a rival soldier, not on its tile
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_enemy_at("2.5", "2.5"), AlwaysHit);
    const core::EntityId soldier = first_soldier(model);
    model.aim({5.0f, 5.0f});

    // When
    model.fire_aimed();
    model.update(scene::world::SimulationTick);

    // Then
    const int damage = ::world::aimed_weapon_stats(::world::PlayerWeapon::Handgun).damage;
    EXPECT_EQ(model.registry().get<::world::Health>(soldier)->current, ::world::MaxHealth - damage);
    EXPECT_EQ(player_ammo(model), ::world::StartingAmmo - 1);
    EXPECT_EQ(model.shot_traces().size(), 1u);
}

TEST(WorldModel, FiringWithoutAimingDoesNothing) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("2.5", "2.5"), AlwaysHit);

    // When
    model.fire_aimed();
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(player_ammo(model), ::world::StartingAmmo);
}

TEST(WorldModel, EquippingTheShotgunMakesTheNextShotSpreadItsPellets) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_soldier_at("2.5", "2.5"), AlwaysHit);

    // When
    model.equip(::world::PlayerWeapon::Shotgun);
    model.update(scene::world::SimulationTick);
    model.aim({2.5f, 2.5f});
    model.fire_aimed();
    model.update(scene::world::SimulationTick);

    // Then
    const auto shotgun = ::world::aimed_weapon_stats(::world::PlayerWeapon::Shotgun);
    EXPECT_EQ(model.equipped_weapon(), ::world::PlayerWeapon::Shotgun);
    EXPECT_EQ(model.aim_preview().size(), static_cast<std::size_t>(shotgun.pellets));
    EXPECT_EQ(model.shot_traces().size(), static_cast<std::size_t>(shotgun.pellets));
}

TEST(WorldModel, DodgingWhileStandingStillDashesTowardsTheAim) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const ::world::WorldPoint aim{-10.0f, 0.0f};
    const float before = ::world::distance(player_position(model), aim);
    model.aim(aim);

    // When
    model.dodge();
    model.update(::world::DodgeDuration);

    // Then
    EXPECT_LT(::world::distance(player_position(model), aim), before - 1.0f);
}

TEST(WorldModel, DodgingWhileWalkingDashesTheWayItWalks) {
    // Given: walking towards world +x while aiming the other way
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    input.keyboard.down = {input::Key::S, input::Key::D}; // screen down-right = world +x
    model.update(scene::world::SimulationTick);
    model.aim({-10.0f, 0.0f});
    const float walked = player_position(model).x;

    // When
    model.dodge();
    model.update(scene::world::SimulationTick * 3);

    // Then: further along +x than three ticks of walking would take it
    const float walk_speed = 4.0f; // well above a character's speed
    EXPECT_GT(player_position(model).x, walked + walk_speed * scene::world::SimulationTick * 3);
}

namespace {

// The player driving the starting tank, loaded with 10 shells, with a rival soldier on (x, y).
struct DrivingTank {
    DrivingTank(const std::string& x, const std::string& y)
        : model(bus, input.handler, save_with_enemy_at(x, y), AlwaysHit),
          tank(first_tank(model)),
          soldier(first_soldier(model)) {
        model.toggle_vehicle();
        model.update(scene::world::SimulationTick);
        model.request_transfer(model.player_id(), tank, ::world::items::Ammo, 10);
        model.update(scene::world::SimulationTick);
    }

    // A point `beyond` tiles past the soldier on the line from the tank through it.
    ::world::WorldPoint past_soldier(float beyond) const {
        const ::world::WorldPoint from = model.registry().get<::world::Position>(tank)->point;
        const ::world::WorldPoint to = model.registry().get<::world::Position>(soldier)->point;
        const float gap = ::world::distance(from, to);
        return {to.x + (to.x - from.x) / gap * beyond, to.y + (to.y - from.y) / gap * beyond};
    }

    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model;
    core::EntityId tank;
    core::EntityId soldier;
};

} // namespace

TEST(WorldModel, AimingFromInsideTheTankShowsTheCannonsLine) {
    // Given
    DrivingTank driving("4.5", "4.5");

    // When
    driving.model.aim(driving.past_soldier(2.0f));

    // Then
    const std::vector<::world::Pellet> aimed = driving.model.aim_preview();
    ASSERT_EQ(aimed.size(), 1u);
    EXPECT_EQ(aimed[0].target, driving.soldier);
}

TEST(WorldModel, FiringFromInsideTheTankShootsItsCannonAlongTheAim) {
    // Given: aiming past the soldier, not on its tile
    DrivingTank driving("4.5", "4.5");
    driving.model.aim(driving.past_soldier(2.0f));

    // When
    driving.model.fire_aimed();
    driving.model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(driving.model.registry().get<::world::Health>(driving.soldier)->current,
              ::world::MaxHealth - ::world::TankCannon.damage);
    EXPECT_EQ(driving.model.registry().get<::world::SolidInventory>(driving.tank)->count(::world::items::Ammo), 9);
    EXPECT_EQ(player_ammo(driving.model), ::world::StartingAmmo - 10);
}

TEST(WorldModel, AimingFromInsideTheArtilleryShowsWhereTheShellLands) {
    // Given: the player in a mobile artillery parked closer to it than the starting tank, a
    // rival soldier 10 tiles away
    event::EventBus bus;
    FakeInput input;
    game::SaveGame save = save_with_enemy_at("10.5", "0.5");
    save.entities.push_back({::world::MobileArtilleryArchetype, "Artillery",
                             {{"position.x", "0.5"}, {"position.y", "-0.5"}}});
    scene::world::WorldModel model(bus, input.handler, std::move(save), AlwaysHit);
    const core::EntityId soldier = first_soldier(model);
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);
    ASSERT_TRUE(model.registry().has<::world::Passenger>(model.player_id()));

    // When
    model.aim({10.5f, 0.5f});

    // Then: a landing area, not a line
    const auto blast = model.blast_preview();
    ASSERT_TRUE(blast.has_value());
    EXPECT_TRUE(blast->fires);
    EXPECT_EQ(blast->caught, std::vector<core::EntityId>{soldier});
    EXPECT_TRUE(model.aim_preview().empty());
}

TEST(WorldModel, OnFootThereIsNoBlastPreview) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, save_with_enemy_at("2.5", "2.5"), AlwaysHit);

    // When
    model.aim({2.5f, 2.5f});

    // Then
    EXPECT_FALSE(model.blast_preview().has_value());
}

TEST(WorldModel, DevToolsToggleOpenAndClosed) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_dev_tools();
    const bool opened = model.is_dev_tools_open();

    // When
    model.toggle_dev_tools();

    // Then
    EXPECT_TRUE(opened);
    EXPECT_FALSE(model.is_dev_tools_open());
}

TEST(WorldModel, DevToolsDoNotOpenWhilePaused) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_pause();

    // When
    model.toggle_dev_tools();

    // Then
    EXPECT_FALSE(model.is_dev_tools_open());
}

TEST(WorldModel, CancelClosesTheDevToolsBeforePausing) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_dev_tools();

    // When
    model.cancel();

    // Then
    EXPECT_FALSE(model.is_dev_tools_open());
    EXPECT_FALSE(model.is_paused());
}

TEST(WorldModel, ToggleMapOpensThenClosesTheMap) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_map();
    const bool opened = model.is_map_open();

    // When
    model.toggle_map();

    // Then
    EXPECT_TRUE(opened);
    EXPECT_FALSE(model.is_map_open());
}

TEST(WorldModel, TheMapDoesNotOpenWhilePaused) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_pause();

    // When
    model.toggle_map();

    // Then
    EXPECT_FALSE(model.is_map_open());
}

TEST(WorldModel, CancelClosesTheMapBeforePausing) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_map();

    // When
    model.cancel();

    // Then
    EXPECT_FALSE(model.is_map_open());
    EXPECT_FALSE(model.is_paused());
}

TEST(WorldModel, DoubleTimeScaleMovesThePlayerTwiceAsFar) {
    // Given
    event::EventBus bus;
    FakeInput normal_input;
    FakeInput fast_input;
    scene::world::WorldModel normal(bus, normal_input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    scene::world::WorldModel fast(bus, fast_input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    normal_input.keyboard.down = {input::Key::S, input::Key::D}; // world +x
    fast_input.keyboard.down = {input::Key::S, input::Key::D};
    fast.set_time_scale(2.0f);

    // When
    normal.update(0.25f);
    fast.update(0.25f);

    // Then
    EXPECT_NEAR(player_position(fast).x, 2.0f * player_position(normal).x, 0.01f);
}

TEST(WorldModel, DevItemsReachThePlayersInventoryOnTheNextTick) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    const auto& inventory = *model.registry().get<::world::SolidInventory>(model.player_id());

    // When
    model.dev_add_items(::world::ItemType::Electronics, 50);
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(inventory.count(::world::items::Electronics), 50);
}

TEST(WorldModel, DevSpawnedEnemyIsAnEnemyOfThePlayerAndAFriendIsNot) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    model.dev_spawn(::world::SoldierArchetype, "Soldier", true, false);
    model.dev_spawn(::world::SoldierArchetype, "Soldier", false, false);
    model.update(scene::world::SimulationTick);

    // Then
    int enemies = 0;
    int friends = 0;
    for (const core::Entity& entity : model.registry().entities()) {
        if (!model.registry().has<::world::Soldier>(entity.id)) {
            continue;
        }
        if (::world::are_enemies(model.registry(), entity.id, model.player_id())) {
            ++enemies;
        } else if (::world::same_faction(model.registry(), entity.id, model.player_id())) {
            ++friends;
        }
    }
    EXPECT_EQ(enemies, 1);
    EXPECT_EQ(friends, 1);
}

TEST(WorldModel, GodModeMakesThePlayerInvulnerableOnTheNextTick) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    model.set_god_mode(true);
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_TRUE(model.registry().has<::world::Invulnerable>(model.player_id()));
}

TEST(WorldModel, GodModeReadsAsRequestedBeforeTheTickAppliesIt) {
    // Given
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);

    // When
    model.set_god_mode(true);

    // Then
    EXPECT_TRUE(model.god_mode());
    EXPECT_FALSE(model.registry().has<::world::Invulnerable>(model.player_id()));
}

TEST(WorldModel, ZoomingIsIgnoredWhileTheDevToolsAreOpen) {
    // Given: the panel is modal, the wheel must not zoom the world under it
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.toggle_dev_tools();

    // When
    model.zoom_camera(2.0f);

    // Then
    EXPECT_FLOAT_EQ(model.camera().zoom, 1.0f);
}

TEST(WorldModel, TheChunksThePlayerHasSeenAreExploredAfterLoading) {
    // Given: a tick has run, so the player sees the chunk it stands on
    event::EventBus bus;
    FakeInput input;
    scene::world::WorldModel model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit);
    model.update(scene::world::SimulationTick);

    // When
    const scene::world::WorldModel loaded(bus, input.handler, model.save_game(), AlwaysHit);

    // Then: explored before its first tick, and the record did not become an entity
    EXPECT_EQ(loaded.fog().visibility_at(loaded.faction(), {0, 0}),
              world::ChunkVisibility::Explored);
    EXPECT_EQ(loaded.fog().visibility_at(loaded.faction(), {200, 0}),
              world::ChunkVisibility::Unknown);
}
