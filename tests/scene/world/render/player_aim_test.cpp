#include <gtest/gtest.h>

#include <memory>
#include <utility>
#include <vector>

#include "event/event_bus.hpp"
#include "input/pointer_gate.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/render/player_aim.hpp"
#include "scene/world/render/unit_command.hpp"
#include "scene/world/world_view.hpp"
#include "support/always_hit.hpp"
#include "support/fake_canvas.hpp"
#include "support/fake_input.hpp"
#include "support/fake_pointer.hpp"

namespace {

constexpr ui::Size Screen{1280.0f, 720.0f};

// A rival soldier on (2.5, 2.5), one of the player's on (-2.5, 2.5) and an empty mobile
// artillery beside the player.
game::SaveGame save_with_soldiers() {
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back(
        {"soldier", "Rival", {{"position.x", "2.5"}, {"position.y", "2.5"}, {"owner", "2"}}});
    save.entities.push_back({"soldier", "Ours", {{"position.x", "-2.5"}, {"position.y", "2.5"}}});
    // Parked closer to the player than the starting tank, so F boards it.
    save.entities.push_back({::world::MobileArtilleryArchetype, "Artillery",
                             {{"position.x", "0.5"}, {"position.y", "-0.5"}}});
    return save;
}

// The world screen's mouse layers as stacked in make_world_scene(): UnitCommand below,
// PlayerAim on top, sharing a PointerGate.
class PlayerAim : public testing::Test {
protected:
    PlayerAim() : model(bus, input.handler, save_with_soldiers(), AlwaysHit) {
        for (const core::Entity& entity : model.registry().entities()) {
            if (!model.registry().has<::world::Soldier>(entity.id)) {
                continue;
            }
            (rival == 0 ? rival : ours) = entity.id;
        }
        std::vector<std::unique_ptr<scene::world::Renderer>> layers;
        layers.push_back(std::make_unique<scene::world::UnitCommand>(model, gate));
        auto aim_layer = std::make_unique<scene::world::PlayerAim>(model, gate);
        aim = aim_layer.get();
        layers.push_back(std::move(aim_layer));
        view = std::make_unique<scene::world::WorldView>(std::move(layers), gate);
        view->draw(canvas, Screen);
    }

    input::PointerPosition on_screen(::world::WorldPoint point) const {
        const ::world::ScreenPoint at =
            model.camera().projection(Screen.width, Screen.height).world_to_screen(point);
        return {at.x, at.y};
    }

    // One frame of the view with the buttons as given.
    void frame(input::PointerPosition at, bool right, bool left, bool right_release = false,
               bool left_release = false) {
        pointer->at = at;
        pointer->right_held = right;
        pointer->held = left;
        pointer->right_release = right_release;
        pointer->release = left_release;
        view->update();
    }
    // Aims at `at`, clicks the left button there, then lets the right button go.
    void aim_and_fire(input::PointerPosition at) {
        frame(at, true, false);
        frame(at, true, true);
        frame(at, true, false, false, true);
        frame(at, false, false, true);
    }
    void select_ours() {
        const auto projection = model.camera().projection(Screen.width, Screen.height);
        const ::world::ScreenPoint at = projection.world_to_screen({-2.5f, 2.5f});
        model.select_units(projection, {at.x - 5, at.y - 5}, {at.x + 5, at.y + 5});
    }
    int rival_health() const { return model.registry().get<::world::Health>(rival)->current; }

    event::EventBus bus;
    FakeInput input;
    FakeCanvas canvas;
    std::shared_ptr<FakePointer> pointer = std::make_shared<FakePointer>();
    std::shared_ptr<input::PointerGate> gate = std::make_shared<input::PointerGate>(pointer);
    scene::world::WorldModel model;
    scene::world::PlayerAim* aim = nullptr;
    std::unique_ptr<scene::world::WorldView> view;
    core::EntityId rival = 0;
    core::EntityId ours = 0;
};

const int HandgunDamage = ::world::aimed_weapon_stats(::world::PlayerWeapon::Handgun).damage;

} // namespace

TEST_F(PlayerAim, HoldingTheRightButtonAimsAtThePointerUntilItIsReleased) {
    // Given / When
    frame(on_screen({2.5f, 2.5f}), true, false);
    const std::vector<::world::Pellet> aimed = model.aim_preview();
    frame(on_screen({2.5f, 2.5f}), false, false, true);

    // Then
    ASSERT_EQ(aimed.size(), 1u);
    EXPECT_EQ(aimed[0].target, rival);
    EXPECT_FALSE(model.is_aiming());
}

TEST_F(PlayerAim, ALeftClickWhileAimingFires) {
    // Given / When
    aim_and_fire(on_screen({2.5f, 2.5f}));
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(rival_health(), ::world::MaxHealth - HandgunDamage);
}

TEST_F(PlayerAim, HoldingTheLeftButtonFiresOnlyOnce) {
    // Given
    const input::PointerPosition at = on_screen({2.5f, 2.5f});
    frame(at, true, false);

    // When: held for 2 seconds, well past the cooldown
    for (int i = 0; i < 4; ++i) {
        frame(at, true, true);
        model.update(0.5f);
    }

    // Then
    EXPECT_EQ(rival_health(), ::world::MaxHealth - HandgunDamage);
}

TEST_F(PlayerAim, FiringWhileAimingDoesNotReachTheWorldBelow) {
    // Given
    select_ours();

    // When
    aim_and_fire(on_screen({2.5f, 2.5f}));
    model.update(scene::world::SimulationTick);

    // Then: the click did not clear the selection, nor the release order it anywhere
    EXPECT_EQ(model.selected_units(), std::vector<core::EntityId>{ours});
    EXPECT_FALSE(model.registry().has<::world::PathFollower>(ours));
}

TEST_F(PlayerAim, ARightClickWithoutFiringStillOrdersTheSelection) {
    // Given
    select_ours();
    const input::PointerPosition goal = on_screen({-2.5f, 6.5f});

    // When
    frame(goal, true, false);
    frame(goal, false, false, true);
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_TRUE(model.registry().has<::world::PathFollower>(ours));
}

TEST_F(PlayerAim, ThePelletLinesAreDrawnOnlyWhileAiming) {
    // Given
    const input::PointerPosition at = on_screen({2.5f, 2.5f});

    // When
    aim->draw(canvas, Screen);
    const std::size_t before = canvas.triangles.size();
    frame(at, true, false);
    aim->draw(canvas, Screen);
    const std::size_t aiming = canvas.triangles.size();

    // Then
    EXPECT_EQ(before, 0u);
    EXPECT_GT(aiming, before);
}

TEST_F(PlayerAim, AimingTheArtilleryDrawsWhereItsShellWouldLand) {
    // Given: the player in the artillery
    model.toggle_vehicle();
    model.update(scene::world::SimulationTick);
    ASSERT_TRUE(model.registry().has<::world::Passenger>(model.player_id()));

    // When
    frame(on_screen({2.5f, 2.5f}), true, false);
    aim->draw(canvas, Screen);

    // Then: no pellet line, but the blast area and the soldier it would catch
    EXPECT_TRUE(model.aim_preview().empty());
    EXPECT_GT(canvas.triangles.size(), 0u);
}

TEST_F(PlayerAim, NothingIsAimedOrFiredBeforeTheFirstDrawKnowsTheScreen) {
    // Given: a PlayerAim never drawn, so it cannot tell which world point is under the pointer
    scene::world::PlayerAim undrawn(model, pointer);
    pointer->at = on_screen({2.5f, 2.5f});
    pointer->right_held = true;
    pointer->held = true;

    // When
    undrawn.update();
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_FALSE(model.is_aiming());
    EXPECT_EQ(rival_health(), ::world::MaxHealth);
}
