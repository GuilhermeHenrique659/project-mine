#include "scene/world/render/dev_panel.hpp"
#include "scene/world/core/events/dev_events.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "scene/world/core/components/position.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/liquid_cargo_truck.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/items/item.hpp"
#include "text/parse.hpp"
#include "ui/grid.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace {
// Share of the screen height the panel may take; the body scrolls past it.
constexpr float ScreenCoverage = 0.9f;
constexpr float PanelWidth = 900.0f;
constexpr float Padding = 24.0f;
constexpr float Gap = 12.0f;
constexpr float BorderWidth = 2.0f;
constexpr float SeparatorHeight = 2.0f;
constexpr float ScrollStep = 40.0f;
constexpr float AiTraitStep = 0.1f;
constexpr int TitleFontSize = 32;
constexpr int SectionFontSize = 22;
constexpr std::size_t GridColumns = 4;

struct Speed {
    const char* text;
    float scale;
};
constexpr std::array<Speed, 5> Speeds{{{"x0.25", 0.25f}, {"x0.5", 0.5f}, {"x1", 1.0f},
                                       {"x2", 2.0f}, {"x4", 4.0f}}};

struct Spawnable {
    const char* archetype;
    const char* label;
};
constexpr std::array<Spawnable, 6> Friendly{{{::world::SoldierArchetype, "Soldier"},
                                             {::world::WorkerArchetype, "Worker"},
                                             {::world::BattleTankArchetype, "Battle Tank"},
                                             {::world::CargoTruckArchetype, "Cargo Truck"},
                                             {::world::LiquidCargoTruckArchetype, "Liquid Cargo Truck"},
                                             {::world::MobileArtilleryArchetype, "Mobile Artillery"}}};
// Enemy vehicles come crewed, so they drive and fight.
constexpr std::array<Spawnable, 4> Enemies{{{::world::SoldierArchetype, "Soldier"},
                                            {::world::BattleTankArchetype, "Battle Tank"},
                                            {::world::MobileArtilleryArchetype, "Mobile Artillery"},
                                            {::world::CargoTruckArchetype, "Cargo Truck"}}};

ui::Style small_button_style() {
    return ui::theme::button_style()
        .with_font_size(18)
        .with_padding(ui::Insets::symmetric(8.0f, 10.0f));
}

ui::Style active_button_style() {
    return ui::theme::colored_button_style(ui::theme::GreenFace, ui::theme::GreenFaceHover,
                                           ui::theme::GreenShadow)
        .with_font_size(18)
        .with_padding(ui::Insets::symmetric(8.0f, 10.0f));
}

std::string ai_text(const ::world::AiTraits& traits) {
    return std::format("AI {}  aggr {:.2f}  cons {:.2f}", static_cast<int>(traits.faction),
                       traits.aggressiveness, traits.conservativeness);
}

std::unique_ptr<ui::Label> heading(std::string text) {
    return ui::label(std::move(text))
        .style(ui::theme::label_style()
                   .with_font_size(SectionFontSize)
                   .with_foreground(ui::theme::Accent))
        .build();
}

} // namespace

DevPanel::DevPanel(WorldModel& model, std::shared_ptr<const input::Pointer> pointer)
    : model_(model), pointer_(std::move(pointer)) {
    add_button("close", "X", [&model] { model.ui().close_dev_tools(); })
        .set_style(ui::theme::close_button_style());
    info_ = ui::label("").style(ui::theme::label_style().with_foreground(ui::theme::Muted)).build();
    god_mode_ = ui::checkbox("God mode")
                    .style(ui::theme::checkbox_style())
                    .on_change([&model](bool checked) { model.set_god_mode(checked); })
                    .build();

    ui::BoxBuilder speeds = ui::row();
    speeds.gap(Gap).child(ui::label("Speed").style(ui::theme::label_style()).build());
    for (const Speed& speed : Speeds) {
        const float scale = speed.scale;
        speeds.child_ref(add_button(std::string("speed:") + speed.text, speed.text,
                                    [&model, scale] { model.set_time_scale(scale); }));
    }
    ui::BoxBuilder cheats = ui::row();
    cheats.gap(Gap)
        .align(ui::Align::Center)
        .child_ref(*god_mode_)
        .child_ref(add_button("heal", "Heal", [&model] { model.enqueue(::world::DevHealRequested{model.player_id()}); }))
        .child_ref(add_button("finish", "Finish construction",
                              [&model] { model.enqueue(::world::DevFinishConstructionRequested{model.faction()}); }));

    ui::GridBuilder items = ui::grid(GridColumns);
    items.gap(Gap);
    for (int i = 0; i <= static_cast<int>(::world::LastItemType); ++i) {
        const auto type = static_cast<::world::ItemType>(i);
        const ::world::Item item = ::world::item_of(type);
        // The player's inventory holds solids only.
        if (item.category != ::world::ItemCategory::Solid) {
            continue;
        }
        const int count = item.max_stack;
        items.child_ref(add_button(std::string("item:") + ::world::to_string(type),
                                   "+" + text::format(count) + " " + ::world::to_string(type),
                                   [&model, type, count] { model.enqueue(::world::DevItemsRequested{model.player_id(), type, count}); }));
    }

    ui::BoxBuilder personalities = ui::column();
    personalities.gap(Gap);
    for (const ::world::AiTraits& traits : model.ai_traits()) {
        const ::world::FactionId faction = traits.faction;
        ai_labels_[faction] = ui::label("").style(ui::theme::label_style()).build();
        ui::BoxBuilder row = ui::row();
        row.gap(Gap).align(ui::Align::Center).child_ref(*ai_labels_[faction]);
        for (const char* trait : {"aggressiveness", "conservativeness"}) {
            const bool aggressive = std::string(trait) == "aggressiveness";
            for (const float step : {-AiTraitStep, AiTraitStep}) {
                const std::string key = "ai:" + text::format(static_cast<int>(faction)) + ":" + trait +
                                        (step < 0.0f ? "-" : "+");
                row.child_ref(add_button(key, step < 0.0f ? "-" : "+",
                                         [&model, faction, aggressive, step] {
                                             for (const ::world::AiTraits& now : model.ai_traits()) {
                                                 if (now.faction != faction) {
                                                     continue;
                                                 }
                                                 model.enqueue(::world::DevAiPersonalityRequested{
                                                     faction, now.aggressiveness + (aggressive ? step : 0.0f),
                                                     now.conservativeness + (aggressive ? 0.0f : step)});
                                             }
                                         }));
            }
        }
        personalities.child(row.build());
    }

    ui::GridBuilder friendly = ui::grid(GridColumns);
    friendly.gap(Gap);
    for (const Spawnable& spawnable : Friendly) {
        const std::string archetype = spawnable.archetype;
        const std::string label = spawnable.label;
        friendly.child_ref(add_button("friend:" + label, label, [&model, archetype, label] {
            model.dev_spawn(archetype, label, false, false);
        }));
    }
    ui::GridBuilder enemies = ui::grid(GridColumns);
    enemies.gap(Gap);
    for (const Spawnable& spawnable : Enemies) {
        const std::string archetype = spawnable.archetype;
        const std::string label = spawnable.label;
        enemies.child_ref(add_button("enemy:" + label, label, [&model, archetype, label] {
            model.dev_spawn(archetype, label, true, true);
        }));
    }

    body_ = ui::column()
                .gap(Gap)
                .align(ui::Align::Stretch)
                .child(heading("Game"))
                .child(speeds.build())
                .child(cheats.build())
                .child(heading("Add to inventory"))
                .child(items.build())
                .child(heading("Spawn friendly (beside you)"))
                .child(friendly.build())
                .child(heading("Spawn enemy (beside you, crewed)"))
                .child(enemies.build())
                .child(heading("AI personality (aggressiveness / conservativeness)"))
                .child(personalities.build())
                .build();
    body_view_ = ui::scroll_box(*body_).step(ScrollStep).build();
}

ui::Button& DevPanel::add_button(const std::string& key, std::string text,
                                 std::function<void()> on_click) {
    auto button = std::make_unique<ui::Button>(std::move(text), small_button_style(), true);
    button->set_on_click(std::move(on_click));
    ui::Button& ref = *button;
    buttons_[key] = std::move(button);
    return ref;
}

std::string DevPanel::ai_row_text(::world::FactionId faction) const {
    for (const ::world::AiTraits& traits : model_.ai_traits()) {
        if (traits.faction == faction) {
            return ai_text(traits);
        }
    }
    return {};
}

const ui::Button* DevPanel::button(const std::string& key) const {
    const auto found = buttons_.find(key);
    return found == buttons_.end() ? nullptr : found->second.get();
}

bool DevPanel::visible() const { return model_.ui().is_dev_tools_open() && !model_.ui().is_paused(); }

void DevPanel::update() {
    if (!root_) {
        return; // not laid out yet
    }
    forward_pointer(*root_, *pointer_);
}

std::unique_ptr<ui::Box> DevPanel::build_tree(ui::Size panel) const {
    return ui::column()
        .width(panel.width)
        .max_height(panel.height)
        .padding(Padding)
        .gap(Gap)
        .align(ui::Align::Stretch)
        .background(ui::theme::Panel)
        .border(ui::theme::Outline, BorderWidth)
        .child(ui::row()
                   .justify(ui::Justify::SpaceBetween)
                   .align(ui::Align::Center)
                   .child(ui::label("Dev Tools (F3)")
                              .style(ui::theme::label_style().with_font_size(TitleFontSize))
                              .build())
                   .child_ref(*buttons_.at("close"))
                   .build())
        .child_ref(*info_)
        .child(ui::row().height(SeparatorHeight).background(ui::theme::Accent).build())
        .child_ref(*body_view_, {1.0f, 1.0f})
        .build();
}

void DevPanel::refresh() const {
    std::string info = "Entities: " + text::format(model_.registry().entities().size());
    if (const auto* at = model_.registry().get<::world::Position>(model_.player_id())) {
        const ::world::TileCoord tile = ::world::tile_containing(at->point);
        info = "Player tile (" + text::format(tile.x) + ", " + text::format(tile.y) + ") - " + info;
    }
    info += " - Speed x" + text::format(model_.time_scale());
    info += std::string(" - God mode ") + (model_.god_mode() ? "on" : "off");
    info_->set_text(std::move(info));
    for (const Speed& speed : Speeds) {
        buttons_.at(std::string("speed:") + speed.text)
            ->set_style(model_.time_scale() == speed.scale ? active_button_style()
                                                           : small_button_style());
    }
    god_mode_->set_checked(model_.god_mode());
    for (const ::world::AiTraits& traits : model_.ai_traits()) {
        const auto label = ai_labels_.find(traits.faction);
        if (label != ai_labels_.end()) {
            label->second->set_text(ai_text(traits));
        }
    }
}

void DevPanel::layout(const ui::Canvas& canvas, ui::Size screen) const {
    const ui::Size panel{std::min(PanelWidth, screen.width), screen.height * ScreenCoverage};
    if (!root_ || screen.width != screen_.width || screen.height != screen_.height) {
        root_ = build_tree(panel);
        screen_ = screen;
    }
    refresh();
    const ui::Size size = root_->preferred_size(canvas);
    root_->layout(ui::centered({panel.width, std::min(size.height, panel.height)}, screen), canvas);
}

void DevPanel::draw(ui::Canvas& canvas, ui::Size screen) const {
    layout(canvas, screen);
    root_->draw(canvas);
}

} // namespace scene::world
