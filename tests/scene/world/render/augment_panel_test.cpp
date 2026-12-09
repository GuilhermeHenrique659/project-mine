#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "event/event_bus.hpp"
#include "game/save_game.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/render/augment_panel.hpp"
#include "support/always_hit.hpp"
#include "support/fake_canvas.hpp"
#include "support/fake_pointer.hpp"

namespace {

constexpr ui::Size Screen{1280.0f, 720.0f};

// A soldier holding Dermal Plating beside a finished Augmentation Facility on (2, 0) whose
// stock pays every augment but the Arm Servos (no weapon), powered by a headquarters
// further away; the soldier carries what it extra holds (`soldier_extra`).
game::SaveGame facility_save(std::vector<std::pair<std::string, std::string>> soldier_extra = {}) {
    game::SaveGame save{"Alpha", 0};
    save.entities.push_back({"building", "Headquarters",
                             {{"building.type", "Headquarters"}, {"building.x", "-14"}, {"building.y", "-14"}}});
    std::vector<std::pair<std::string, std::string>> soldier{
        {"position.x", "1.5"}, {"position.y", "0.5"}, {"augments", "Dermal Plating"}};
    soldier.insert(soldier.end(), soldier_extra.begin(), soldier_extra.end());
    save.entities.push_back({"soldier", "Soldier", {soldier.begin(), soldier.end()}});
    save.entities.push_back({"building", "Augmentation Facility",
                             {{"building.type", "AugmentationFacility"},
                              {"building.x", "2"},
                              {"building.y", "0"},
                              {"inventory.0", "Steel:100"},
                              {"inventory.2", "Electronics:100"},
                              {"inventory.4", "Tool:50"}}});
    return save;
}

void install_and_wait(scene::world::WorldModel& model, scene::world::AugmentPanel& panel, FakeCanvas& canvas,
                      FakePointer& pointer, ::world::Augment augment);

class AugmentPanel : public testing::Test {
protected:
    AugmentPanel() : model(bus, facility_save(), AlwaysHit), panel(model, pointer) {
        for (const core::Entity& entity : model.registry().entities()) {
            if (model.registry().has<::world::Soldier>(entity.id)) {
                soldier = entity.id;
            }
        }
    }

    // Selects the soldier and right-clicks the facility; it arrives at once (it stands beside).
    void send_soldier() {
        const ::world::IsoProjection projection = model.camera().projection(Screen.width, Screen.height);
        const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 0.5f});
        model.select_units(projection, {at.x - 5, at.y - 5}, {at.x + 5, at.y + 5});
        model.order_units({3, 1});
        model.update(scene::world::SimulationTick);
        panel.layout(canvas, Screen);
    }

    void click(const ui::Button& button) {
        const ui::Rect& at = button.bounds();
        pointer->at = {at.x + at.width / 2.0f, at.y + at.height / 2.0f};
        pointer->release = true;
        panel.update();
        pointer->release = false;
        panel.layout(canvas, Screen);
    }

    event::EventBus bus;
    FakeCanvas canvas;
    std::shared_ptr<FakePointer> pointer = std::make_shared<FakePointer>();
    scene::world::WorldModel model;
    scene::world::AugmentPanel panel;
    core::EntityId soldier = 0;
};

} // namespace

TEST_F(AugmentPanel, OpensOnlyOnceASoldierSentThereWaitsAtTheFacility) {
    // Given
    const bool before = panel.visible();

    // When
    send_soldier();

    // Then
    EXPECT_FALSE(before);
    EXPECT_TRUE(panel.visible());
    EXPECT_EQ(panel.unit(), soldier);
}

TEST_F(AugmentPanel, ShowsTheHeldAugmentsAndOffersOnlyTheOthersTheStockPays) {
    // When
    send_soldier();

    // Then: the plating is held, the servos need a weapon the stock lacks
    EXPECT_EQ(panel.options().installed_text(), "Dermal Plating");
    EXPECT_EQ(panel.options().option(::world::Augment::DermalPlating), nullptr);
    ASSERT_NE(panel.options().option(::world::Augment::LegActuators), nullptr);
    EXPECT_TRUE(panel.options().option(::world::Augment::LegActuators)->enabled());
    ASSERT_NE(panel.options().option(::world::Augment::ArmServos), nullptr);
    EXPECT_FALSE(panel.options().option(::world::Augment::ArmServos)->enabled());
    EXPECT_FALSE(panel.install_button().enabled());
}

TEST_F(AugmentPanel, DuringTheInstallItCountsDownWithAProgressBarAndLocksTheChoice) {
    // Given
    send_soldier();
    click(*panel.options().option(::world::Augment::OcularImplant));
    const bool enabled = panel.install_button().enabled();
    click(panel.install_button());

    // When: 4.5 s into the 10 s install
    for (int i = 0; i < static_cast<int>(4.5f / scene::world::SimulationTick); ++i) {
        model.update(scene::world::SimulationTick);
    }
    panel.layout(canvas, Screen);

    // Then
    EXPECT_TRUE(enabled);
    EXPECT_TRUE(panel.visible());
    EXPECT_EQ(panel.status_text(), "Installing Ocular Implant: 6 s left");
    EXPECT_NEAR(panel.progress(), 0.45f, 0.02f);
    EXPECT_FALSE(panel.install_button().enabled());
    EXPECT_FALSE(panel.options().option(::world::Augment::LegActuators)->enabled());
}

TEST_F(AugmentPanel, StaysOpenAfterTheInstallForTheNextChoice) {
    // Given
    send_soldier();

    // When
    install_and_wait(model, panel, canvas, *pointer, ::world::Augment::LegActuators);
    panel.layout(canvas, Screen);

    // Then: the new augment is listed, no longer offered, and another can be picked
    EXPECT_TRUE(panel.visible());
    EXPECT_EQ(panel.options().installed_text(), "Dermal Plating, Leg Actuators");
    EXPECT_EQ(panel.options().option(::world::Augment::LegActuators), nullptr);
    EXPECT_TRUE(panel.options().option(::world::Augment::OcularImplant)->enabled());
    EXPECT_EQ(panel.status_text(), "");
    EXPECT_FALSE(panel.install_button().enabled());
}

TEST_F(AugmentPanel, TheCloseButtonSendsTheSoldierAwayWithoutAnAugment) {
    // Given
    send_soldier();

    // When
    click(panel.close_button());
    model.update(scene::world::SimulationTick);

    // Then
    EXPECT_FALSE(model.registry().has<::world::AugmentOrder>(soldier));
    EXPECT_FALSE(panel.visible());
}

namespace {

// Picks an augment in the panel, presses Install and lets the world run 12 s.
void install_and_wait(scene::world::WorldModel& model, scene::world::AugmentPanel& panel, FakeCanvas& canvas,
                      FakePointer& pointer, ::world::Augment augment) {
    const auto click = [&](const ui::Button& button) {
        const ui::Rect& at = button.bounds();
        pointer.at = {at.x + at.width / 2.0f, at.y + at.height / 2.0f};
        pointer.release = true;
        panel.update();
        pointer.release = false;
        panel.layout(canvas, Screen);
    };
    click(*panel.options().option(augment));
    click(panel.install_button());
    for (int i = 0; i < static_cast<int>(12.0f / scene::world::SimulationTick); ++i) {
        model.update(scene::world::SimulationTick);
    }
}

} // namespace

TEST_F(AugmentPanel, InstallGivesTheSoldierThePickedAugmentOnAPoweredFacility) {
    // Given
    send_soldier();

    // When
    install_and_wait(model, panel, canvas, *pointer, ::world::Augment::LegActuators);

    // Then
    EXPECT_TRUE(model.registry().get<::world::PassiveSkills>(soldier)->has("Leg Actuators"));
}

namespace {

// The panel over a world loaded from `save` whose soldier was right-clicked onto the facility.
struct Flow {
    explicit Flow(game::SaveGame save) : model(bus, std::move(save), AlwaysHit), panel(model, pointer) {
        for (const core::Entity& entity : model.registry().entities()) {
            soldier = model.registry().has<::world::Soldier>(entity.id) ? entity.id : soldier;
        }
        const ::world::IsoProjection projection = model.camera().projection(Screen.width, Screen.height);
        const ::world::ScreenPoint at = projection.world_to_screen({1.5f, 0.5f});
        model.select_units(projection, {at.x - 5, at.y - 5}, {at.x + 5, at.y + 5});
        model.order_units({3, 1});
        model.update(scene::world::SimulationTick);
        panel.layout(canvas, Screen);
    }

    event::EventBus bus;
    FakeCanvas canvas;
    std::shared_ptr<FakePointer> pointer = std::make_shared<FakePointer>();
    scene::world::WorldModel model;
    scene::world::AugmentPanel panel;
    core::EntityId soldier = 0;
};

} // namespace

TEST(AugmentPanelFlow, AnUnarmedSoldierIsNotSentToResupplyWhileItIsAugmented) {
    // Given: a stocked barracks further away, where an unarmed soldier would go every 5 s
    game::SaveGame save = facility_save();
    save.entities.push_back({"building", "Barracks",
                             {{"building.type", "Barracks"},
                              {"building.x", "-16"},
                              {"building.y", "12"},
                              {"inventory.0", "Weapon:1"},
                              {"inventory.5", "Ammo:100"}}});
    Flow f(std::move(save));

    // When
    install_and_wait(f.model, f.panel, f.canvas, *f.pointer, ::world::Augment::LegActuators);

    // Then
    EXPECT_TRUE(f.model.registry().get<::world::PassiveSkills>(f.soldier)->has("Leg Actuators"));
}

TEST(AugmentPanelFlow, WithoutPowerInstallStaysDisabledAndThePanelSaysWhy) {
    // Given: no headquarters, so nothing powers the facility
    game::SaveGame save = facility_save();
    save.entities.erase(save.entities.begin());
    Flow f(std::move(save));

    // When: an augment is picked
    const ui::Rect& at = f.panel.options().option(::world::Augment::LegActuators)->bounds();
    f.pointer->at = {at.x + at.width / 2.0f, at.y + at.height / 2.0f};
    f.pointer->release = true;
    f.panel.update();
    f.panel.layout(f.canvas, Screen);

    // Then
    EXPECT_FALSE(f.panel.install_button().enabled());
    EXPECT_EQ(f.panel.notice_text(), "No power: the facility cannot install augments");
}
