#pragma once

#include <functional>

#include "core/entity.hpp"

namespace scene::world {

// What the world screen has open over the game: the pause, the player menu, the build bar,
// the developer tools, the world map and the item transfer with a building, and the rules between them
// (nothing opens while paused, Esc closes the topmost first, what an open panel takes from
// the world). Only screen state: WorldModel owns it, reads the pause to stop the clock and
// decides which building a transfer may open with.
class WorldUi {
public:
    // `stop_work` is called when the player's hands go elsewhere (pausing, opening the
    // player menu): the model stops the work on a construction site.
    explicit WorldUi(std::function<void()> stop_work = {});

    // Opens or closes the pause. While paused the simulation does not run.
    void toggle_pause();
    bool is_paused() const { return paused_; }

    // Opens or closes the player menu (inventory). Ignored while paused; the simulation
    // keeps running while it is open.
    void toggle_player_menu();
    bool is_player_menu_open() const { return player_menu_open_; }
    void close_player_menu() { player_menu_open_ = false; }

    // Opens or closes the build bar of the HUD (B). Ignored while paused.
    void toggle_build_bar();
    bool is_build_bar_open() const { return build_bar_open_; }

    // Developer tools (F3), a modal panel. Ignored while paused; the simulation keeps
    // running while it is open.
    void toggle_dev_tools();
    bool is_dev_tools_open() const { return dev_tools_open_; }
    void close_dev_tools() { dev_tools_open_ = false; }

    // The world map (M), over the world while playing. Ignored while paused.
    void toggle_map();
    bool is_map_open() const { return map_open_; }

    // The building (or vehicle) the item transfer is open with, 0 when closed. Which one may
    // open is WorldModel::open_transfer()'s decision.
    void open_transfer(core::EntityId target) { transfer_target_ = target; }
    core::EntityId transfer_target() const { return transfer_target_; }
    void close_transfer() { transfer_target_ = 0; }

    // The "back" action (Esc): closes the transfer, the player menu, the map or the dev tools
    // when one is open (in that order), otherwise opens or closes the pause.
    void cancel();

    // Whether the mouse wheel zooms the world: not while paused, nor while a transfer, the
    // player menu, the map or the dev tools are open (their panels scroll or are modal).
    bool wheel_reaches_world() const;
    // Whether clicks reach the world (building, aiming, unit orders): not while paused, the
    // player menu is open or a transfer is open.
    bool pointer_reaches_world() const;

private:
    std::function<void()> stop_work_;
    bool paused_ = false;
    bool player_menu_open_ = false;
    bool build_bar_open_ = false;
    bool dev_tools_open_ = false;
    bool map_open_ = false;
    core::EntityId transfer_target_ = 0;
};

} // namespace scene::world
