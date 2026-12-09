#pragma once

#include <map>
#include <memory>
#include <optional>

#include "input/pointer.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/render/renderer.hpp"
#include "scene/world/world_model.hpp"
#include "ui/box.hpp"
#include "ui/button.hpp"
#include "ui/composite.hpp"
#include "ui/label.hpp"
#include "ui/progress_bar.hpp"

namespace scene::world {

// The augment the player picked in the AugmentPanel for the soldier it shows (view state).
struct AugmentPick {
    core::EntityId unit = 0;
    std::optional<::world::Augment> augment;
};

// The body of the AugmentPanel for the soldier ::world::augmenting_unit() returns: its
// augment level, the augments it holds ("Installed", or "None") with their effect, then
// one button per augment it lacks ("Choose an augment": name, effect and cost), disabled
// while the facility's stock cannot pay it or an augment is being installed, the picked (or
// installing) one green. Clicking one picks it in `pick`. Rebuilt when the soldier or the augments it holds change; otherwise only the
// buttons' states are updated. The model and `pick` must outlive it.
class AugmentOptions : public ui::Composite {
public:
    AugmentOptions(const WorldModel& model, AugmentPick& pick);

    // The button of an augment offered now; null for one held (or before the first layout).
    const ui::Button* option(::world::Augment augment) const;
    // The text of the "Installed" list: the held augments' names, comma separated, or "None".
    std::string installed_text() const;

private:
    void sync(const ui::Canvas& canvas) const override;

    // What the tree is built from: the soldier and the augments it holds.
    struct Shape {
        core::EntityId unit = 0;
        std::vector<::world::Augment> held;
        bool operator==(const Shape&) const = default;
    };

    const WorldModel& model_;
    AugmentPick& pick_;
    mutable std::optional<Shape> shape_;
    mutable std::string installed_;
    mutable std::map<::world::Augment, ui::Button*> options_; // owned by the tree
};

// The augment modal: shown while a soldier of the player stands at its Augmentation Facility
// sent there to choose (WorldModel::augmenting_unit(), see UnitsAugmentRequested's `choose`),
// waiting for a choice or having it installed, and the game is not paused. A card in the
// middle of the screen: a title naming the soldier with a red X, the AugmentOptions, then,
// during the install, "Installing <augment>: N s left" over a progress bar filling over
// AugmentSeconds; at the bottom a red notice while the facility has no power and, at the
// right, an "Install" button, enabled once an augment is picked, the facility is powered
// and nothing is being installed, that asks for it (::world::AugmentChoiceRequested). The X
// sends the soldier away without one, also mid-install, paying nothing
// (::world::AugmentCancelRequested). It closes when the augment is in; with several
// soldiers there it shows them one after another. It reads the mouse itself in update(), using
// the bounds of the last layout. The model must outlive it.
class AugmentPanel : public Renderer {
public:
    AugmentPanel(WorldModel& model, std::shared_ptr<const input::Pointer> pointer);

    bool visible() const override;
    void update() override;
    // Modal: while visible it takes the pointer everywhere.
    bool captures_pointer(ui::Point) const override { return true; }
    void draw(ui::Canvas& canvas, ui::Size screen) const override;

    // Places the panel on a screen of the given size (draw() does it before painting).
    void layout(const ui::Canvas& canvas, ui::Size screen) const;

    // The soldier shown (0 when none waits).
    core::EntityId unit() const;
    const ui::Button& install_button() const { return *install_; }
    const ui::Button& close_button() const { return *close_; }
    const AugmentOptions& options() const { return *options_; }
    // The line left of the Install button: why it cannot install now, empty otherwise.
    std::string notice_text() const { return notice_->text(); }
    // During the install: "Installing <augment>: N s left" and the share done (0 to 1);
    // empty and 0 while the soldier waits for a choice.
    std::string status_text() const { return status_->text(); }
    float progress() const { return bar_->progress(); }

private:
    AugmentPanel(const AugmentPanel&) = delete;
    AugmentPanel& operator=(const AugmentPanel&) = delete;

    WorldModel& model_;
    std::shared_ptr<const input::Pointer> pointer_;
    // Mutable: the pick follows the soldier shown, checked on each layout.
    mutable AugmentPick pick_;
    std::unique_ptr<ui::Label> title_;
    std::unique_ptr<ui::Label> notice_;
    // Shown only during the install.
    std::unique_ptr<ui::Label> status_;
    std::unique_ptr<ui::ProgressBar> bar_;
    std::unique_ptr<ui::Button> close_;
    std::unique_ptr<ui::Button> install_;
    std::unique_ptr<AugmentOptions> options_;
    std::unique_ptr<ui::Box> root_;
};

} // namespace scene::world
