#pragma once

#include <map>
#include <memory>
#include <string>

#include "input/pointer.hpp"
#include "scene/world/render/renderer.hpp"
#include "scene/world/world_model.hpp"
#include "ui/box.hpp"
#include "ui/button.hpp"
#include "ui/checkbox.hpp"
#include "ui/label.hpp"
#include "ui/scroll_box.hpp"

namespace scene::world {

// The developer tools (F3): a modal panel of cheats over the world, visible while
// WorldModel::ui().is_dev_tools_open() and not paused. A line of debug info (player tile, entity
// count, speed, god mode), then the sections:
// - Game: the simulation speed (x0.25 to x4, the active one green), God mode, Heal and
//   Finish construction;
// - Add to inventory: one button per solid item, adding one stack to the player;
// - Spawn friendly / Spawn enemy: soldiers, workers and the vehicles, beside the player
//   (enemy vehicles come crewed).
// - AI personality (last): one row per AI faction with its aggressiveness and conservativeness and
//   -/+ buttons (0.1 steps) for each.
// Every button only calls the model (WorldModel::dev_*), which queues the request. The body
// scrolls when it is taller than the screen. It reads the mouse itself in update() through
// the injected pointer. The model must outlive it.
class DevPanel : public Renderer {
public:
    DevPanel(WorldModel& model, std::shared_ptr<const input::Pointer> pointer);

    bool visible() const override;
    void update() override;
    // Modal: while visible it takes the pointer everywhere.
    bool captures_pointer(ui::Point) const override { return true; }
    void draw(ui::Canvas& canvas, ui::Size screen) const override;

    // Places the panel on a screen of the given size (draw() does it before painting).
    void layout(const ui::Canvas& canvas, ui::Size screen) const;

    // A button by key, for tests: "close", "heal", "finish", "speed:x2", "item:<item name>",
    // "friend:<label>", "enemy:<label>", "ai:<faction>:aggressiveness-" / "+" and
    // "ai:<faction>:conservativeness-" / "+"; null when there is none.
    const ui::Button* button(const std::string& key) const;
    const ui::Checkbox& god_mode_checkbox() const { return *god_mode_; }
    const ui::Label& info_label() const { return *info_; }
    // The text of an AI faction's row (tests); empty when there is none.
    std::string ai_row_text(::world::FactionId faction) const;

private:
    DevPanel(const DevPanel&) = delete;
    DevPanel& operator=(const DevPanel&) = delete;

    ui::Button& add_button(const std::string& key, std::string text, std::function<void()> on_click);
    std::unique_ptr<ui::Box> build_tree(ui::Size panel) const;
    // Updates the info line, the speed buttons and the god mode box from the model.
    void refresh() const;

    WorldModel& model_;
    std::shared_ptr<const input::Pointer> pointer_;
    // Every button, owned here (the trees only borrow them), by key.
    std::map<std::string, std::unique_ptr<ui::Button>> buttons_;
    std::unique_ptr<ui::Checkbox> god_mode_;
    std::unique_ptr<ui::Label> info_;
    // One label per AI faction, showing its traits.
    std::map<::world::FactionId, std::unique_ptr<ui::Label>> ai_labels_;
    std::unique_ptr<ui::Box> body_;
    std::unique_ptr<ui::ScrollBox> body_view_;
    // Rebuilt when the screen size changes (its size follows the screen).
    mutable std::unique_ptr<ui::Box> root_;
    mutable ui::Size screen_{};
};

} // namespace scene::world
