#include <gtest/gtest.h>

#include <memory>

#include "event/event_bus.hpp"
#include "game/save_game.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/render/dev_panel.hpp"
#include "support/always_hit.hpp"
#include "support/fake_canvas.hpp"
#include "support/fake_input.hpp"
#include "support/fake_pointer.hpp"

namespace {

constexpr ui::Size Screen{1280.0f, 720.0f};

class DevPanel : public testing::Test {
protected:
    DevPanel() : model(bus, input.handler, game::SaveGame{"Alpha", {}}, AlwaysHit), panel(model, pointer) {
        model.ui().toggle_dev_tools();
        panel.layout(canvas, Screen);
    }

    void click(const std::string& key) {
        const ui::Button* button = panel.button(key);
        ASSERT_NE(button, nullptr) << key;
        const ui::Rect& at = button->bounds();
        pointer->at = {at.x + at.width / 2.0f, at.y + at.height / 2.0f};
        pointer->release = true;
        panel.update();
        pointer->release = false;
    }

    int soldiers(bool enemy) const {
        int count = 0;
        for (const core::Entity& entity : model.registry().entities()) {
            if (model.registry().has<::world::Soldier>(entity.id) &&
                ::world::are_enemies(model.registry(), entity.id, model.player_id()) == enemy) {
                ++count;
            }
        }
        return count;
    }

    event::EventBus bus;
    FakeInput input;
    FakeCanvas canvas;
    std::shared_ptr<FakePointer> pointer = std::make_shared<FakePointer>();
    scene::world::WorldModel model;
    scene::world::DevPanel panel;
};

} // namespace

TEST_F(DevPanel, IsShownOnlyWhileTheDevToolsAreOpenAndNotPaused) {
    // Given: opened by the fixture
    const bool open = panel.visible();

    // When
    model.ui().toggle_pause();

    // Then
    EXPECT_TRUE(open);
    EXPECT_FALSE(panel.visible());
}

TEST_F(DevPanel, ItemButtonAddsAStackToThePlayersInventory) {
    // Given
    const auto& inventory = *model.registry().get<::world::SolidInventory>(model.player_id());

    // When
    click("item:Steel");
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(inventory.count(::world::items::Steel), ::world::items::Steel.max_stack);
}

TEST_F(DevPanel, EnemySpawnButtonBringsAnEnemySoldier) {
    // When
    click("enemy:Soldier");
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_EQ(soldiers(true), 1);
}

TEST_F(DevPanel, SpeedButtonSetsTheSimulationSpeed) {
    // When
    click("speed:x4");

    // Then
    EXPECT_FLOAT_EQ(model.time_scale(), 4.0f);
}

TEST_F(DevPanel, CloseButtonClosesTheDevTools) {
    // When
    click("close");

    // Then
    EXPECT_FALSE(model.ui().is_dev_tools_open());
}

TEST_F(DevPanel, AiTraitButtonRaisesThatFactionsAggressiveness) {
    // Given
    const ::world::AiTraits before = model.ai_traits().at(0);
    const std::string key = "ai:" + std::to_string(static_cast<int>(before.faction)) + ":aggressiveness+";

    // When: the row sits at the end of the scrolling body, so the button is pressed directly
    const_cast<ui::Button*>(panel.button(key))->click();
    model.update(0.1f);

    // Then
    EXPECT_NEAR(model.ai_traits().at(0).aggressiveness, std::min(1.0f, before.aggressiveness + 0.1f), 1e-5f);
    EXPECT_FLOAT_EQ(model.ai_traits().at(0).conservativeness, before.conservativeness);
}
