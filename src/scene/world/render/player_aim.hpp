#pragma once

#include <memory>

#include "input/pointer.hpp"
#include "scene/world/render/renderer.hpp"
#include "scene/world/world_model.hpp"

namespace scene::world {

// Aiming with the mouse: while the right button is held the player aims at the world point
// under the pointer (WorldModel::aim()), and each press of the left button fires
// (WorldModel::fire_aimed(); holding it does not fire again). While aiming it draws a faint
// line per pellet of the shot (WorldModel::aim_preview()) and marks what each would hit;
// driving the artillery, the circle its shell would burst in instead
// (WorldModel::blast_preview(); red when it would fire, grey when not) with a mark on
// everything inside.
// It sits above UnitCommand and SiteWork and takes the pointer from them while aiming, and
// on the frame the right button is let go after firing, so the shot neither clears the
// selection nor builds, and its release does not order the selection; a right click without
// firing still reaches UnitCommand. Hidden while paused, while the player menu is open or
// while a transfer is open. The model must outlive it.
class PlayerAim : public Renderer {
public:
    PlayerAim(WorldModel& model, std::shared_ptr<const input::Pointer> pointer);

    bool visible() const override;
    bool captures_pointer(ui::Point) const override;
    void update() override;
    // Draws the aim and records the screen size used to project; update() ignores the mouse
    // until it is known.
    void draw(ui::Canvas& canvas, ui::Size screen) const override;

private:
    WorldModel& model_;
    std::shared_ptr<const input::Pointer> pointer_;
    mutable ui::Size screen_;
    // The left button was down last frame (a shot fires on the press).
    bool trigger_held_ = false;
    // A shot was fired during the current aim.
    bool fired_ = false;
};

} // namespace scene::world
