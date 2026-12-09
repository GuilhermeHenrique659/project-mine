#include "scene/world/world_scene.hpp"
#include "scene/world/core/events/combat_events.hpp"

#include <chrono>
#include <memory>
#include <utility>
#include <vector>

#include "game/game.hpp"
#include "game/game_events.hpp"
#include "input/input_handler.hpp"
#include "input/pointer_gate.hpp"
#include "input/raylib_keyboard.hpp"
#include "input/raylib_pointer.hpp"
#include "scene/world/held_steering.hpp"
#include "scene/world/render/augment_panel.hpp"
#include "scene/world/render/dev_panel.hpp"
#include "scene/world/render/entity_renderer.hpp"
#include "scene/world/render/fog_renderer.hpp"
#include "scene/world/render/player_aim.hpp"
#include "scene/world/render/player_hud.hpp"
#include "scene/world/render/vehicle_hud.hpp"
#include "scene/world/render/player_menu.hpp"
#include "scene/world/render/shot_renderer.hpp"
#include "scene/world/render/site_work.hpp"
#include "scene/world/render/unit_command.hpp"
#include "scene/world/render/terrain_renderer.hpp"
#include "scene/world/render/territory_renderer.hpp"
#include "scene/world/render/building_panel.hpp"
#include "scene/world/render/world_map.hpp"
#include "scene/world/render/world_menu.hpp"
#include "scene/world/world_model.hpp"
#include "scene/world/world_view.hpp"

namespace scene::world {

namespace {

// The keyboard and the action handler of the world screen, read by the controller.
struct WorldInput {
    input::RaylibKeyboard keyboard; // declared before handler, which references it
    input::InputHandler handler{keyboard, input::InputMap::world_defaults()};
};

// Translates player input into calls on the view or business events. It only knows
// actions (see input::Action), never physical keys. Each frame it hands the held movement to
// the model (held_steering(), WorldModel::steer()). The mouse is not handled here (the
// renderers read it), except the wheel, which zooms the camera.
class WorldController : public scene::Controller {
public:
    WorldController(WorldMenu& menu, WorldModel& model, std::shared_ptr<WorldInput> input,
                    std::shared_ptr<input::Pointer> pointer)
        : input_(std::move(input)), model_(model), pointer_(std::move(pointer)) {
        ui::FocusGroup& focus = menu.focus_group();
        // The menu is hidden while playing, so keyboard navigation only applies when paused.
        input_->handler.on(input::Action::NavigateUp, [&focus, &model] {
            if (model.ui().is_paused()) focus.focus_previous();
        });
        input_->handler.on(input::Action::NavigateDown, [&focus, &model] {
            if (model.ui().is_paused()) focus.focus_next();
        });
        input_->handler.on(input::Action::Confirm, [&focus, &model] {
            if (model.ui().is_paused()) focus.activate_focused();
        });
        // Esc closes the augment panel, the transfer or a menu first, otherwise opens or
        // closes the pause (WorldModel::cancel()).
        input_->handler.on(input::Action::Pause, [&model] { model.cancel(); });
        input_->handler.on(input::Action::ToggleInventory,
                           [&model] { model.ui().toggle_player_menu(); });
        input_->handler.on(input::Action::ToggleBuildMenu, [&model] { model.ui().toggle_build_bar(); });
        input_->handler.on(input::Action::ToggleVehicle, [&model] { model.toggle_vehicle(); });
        // Space dodges while playing; on the pause menu it still confirms, like Enter.
        input_->handler.on(input::Action::Dodge, [&focus, &model] {
            if (model.ui().is_paused()) {
                focus.activate_focused();
                return;
            }
            model.dodge();
        });
        input_->handler.on(input::Action::EquipShotgun,
                           [&model] { model.enqueue(::world::WeaponEquipRequested{model.player_id(), ::world::PlayerWeapon::Shotgun}); });
        input_->handler.on(input::Action::EquipHandgun,
                           [&model] { model.enqueue(::world::WeaponEquipRequested{model.player_id(), ::world::PlayerWeapon::Handgun}); });
        input_->handler.on(input::Action::ToggleDevTools, [&model] { model.ui().toggle_dev_tools(); });
        input_->handler.on(input::Action::ToggleMap, [&model] { model.ui().toggle_map(); });
    }

    // The mouse is not handled here: the menu renderer reads it itself.
    void handle_input() override {
        input_->handler.update();
        model_.steer(held_steering(input_->handler));
        model_.zoom_camera(pointer_->scroll());
    }

private:
    std::shared_ptr<WorldInput> input_;
    WorldModel& model_;
    std::shared_ptr<input::Pointer> pointer_;
};

} // namespace

std::unique_ptr<scene::Scene> make_world_scene(game::Game& game, game::SaveGame save) {
    auto input = std::make_shared<WorldInput>();
    auto model = std::make_unique<WorldModel>(game.event_bus(), std::move(save));
    std::shared_ptr<input::Pointer> mouse = std::make_shared<input::RaylibPointer>();
    // The renderers read the mouse through the gate, so a panel on top keeps clicks from
    // reaching the ones below it (the world, the build bar).
    auto pointer = std::make_shared<input::PointerGate>(mouse);

    // Bottom to top. Adding something to the screen is one more entry here.
    auto menu = std::make_unique<WorldMenu>(game.event_bus(), *model, pointer);
    WorldMenu& menu_ref = *menu; // owned by the view, which outlives the controller
    std::vector<std::unique_ptr<Renderer>> renderers;
    // Animation time (water, the headquarters antenna): seconds since the scene started.
    const auto animation_clock = [start = std::chrono::steady_clock::now()] {
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
    };
    renderers.push_back(
        std::make_unique<TerrainRenderer>(model->terrain(), model->camera(), game.sprites(),
                                          animation_clock));
    renderers.push_back(std::make_unique<TerritoryRenderer>(model->registry(), model->camera(),
                                                            model->faction()));
    // Above the ground and the borders, below the entities (which it filters too).
    renderers.push_back(
        std::make_unique<FogRenderer>(model->fog(), model->camera(), model->faction()));
    auto entities = std::make_unique<EntityRenderer>(model->registry(), model->camera(),
                                                     game.sprites(), animation_clock);
    entities->set_viewer(model->faction());
    entities->set_fog(model->fog());
    renderers.push_back(std::move(entities));
    renderers.push_back(std::make_unique<ShotRenderer>(*model));
    renderers.push_back(std::make_unique<SiteWork>(*model, pointer));
    renderers.push_back(std::make_unique<UnitCommand>(*model, pointer));
    // Above UnitCommand: while aiming it takes the clicks from it and SiteWork.
    renderers.push_back(std::make_unique<PlayerAim>(*model, pointer));
    renderers.push_back(std::make_unique<PlayerHud>(*model, pointer));
    renderers.push_back(std::make_unique<VehicleHud>(*model, pointer));
    renderers.push_back(std::make_unique<BuildingPanel>(*model, pointer));
    renderers.push_back(std::make_unique<PlayerMenu>(*model, pointer));
    // The augment choice of a soldier waiting at the Augmentation Facility, over the panels.
    renderers.push_back(std::make_unique<AugmentPanel>(*model, pointer));
    // The developer tools (F3), over every panel but the pause menu.
    renderers.push_back(std::make_unique<DevPanel>(*model, pointer));
    // The world map (M) covers the screen, below the pause menu only.
    const WorldModel& map_model = *model;
    renderers.push_back(std::make_unique<WorldMap>(
        model->registry(), model->terrain(), model->fog(), model->faction(),
        [&map_model] { return map_model.ui().is_map_open(); },
        [&map_model] { return map_model.player_id(); }));
    renderers.push_back(std::move(menu));

    auto view = std::make_unique<WorldView>(std::move(renderers), pointer);
    auto controller = std::make_unique<WorldController>(menu_ref, *model, std::move(input), mouse);
    return std::make_unique<scene::Scene>(std::move(model), std::move(view),
                                          std::move(controller));
}

} // namespace scene::world
