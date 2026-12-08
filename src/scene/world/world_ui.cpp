#include "scene/world/world_ui.hpp"

#include <utility>

namespace scene::world {

WorldUi::WorldUi(std::function<void()> stop_work) : stop_work_(std::move(stop_work)) {}

void WorldUi::toggle_pause() {
    // The hand that held the mouse button is no longer building.
    if (stop_work_) {
        stop_work_();
    }
    paused_ = !paused_;
}

void WorldUi::toggle_player_menu() {
    if (paused_) {
        return;
    }
    if (stop_work_) {
        stop_work_();
    }
    player_menu_open_ = !player_menu_open_;
}

void WorldUi::toggle_build_bar() {
    if (paused_) {
        return;
    }
    build_bar_open_ = !build_bar_open_;
}

void WorldUi::toggle_dev_tools() {
    if (paused_) {
        return;
    }
    dev_tools_open_ = !dev_tools_open_;
}

void WorldUi::toggle_map() {
    if (paused_) {
        return;
    }
    map_open_ = !map_open_;
}

void WorldUi::cancel() {
    if (transfer_target_ != 0) {
        close_transfer();
        return;
    }
    if (player_menu_open_) {
        close_player_menu();
        return;
    }
    if (map_open_) {
        map_open_ = false;
        return;
    }
    if (dev_tools_open_) {
        close_dev_tools();
        return;
    }
    toggle_pause();
}

bool WorldUi::wheel_reaches_world() const { return pointer_reaches_world() && !dev_tools_open_ && !map_open_; }

bool WorldUi::pointer_reaches_world() const {
    return !paused_ && !player_menu_open_ && transfer_target_ == 0;
}

} // namespace scene::world
