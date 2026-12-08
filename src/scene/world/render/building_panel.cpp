#include "scene/world/render/building_panel.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/item_transfer_requested.hpp"
#include "scene/world/core/events/military_events.hpp"

#include <string>

#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/systems/resupply_system.hpp"
#include "ui/grid.hpp"
#include "scene/world/render/building_details.hpp"
#include "scene/world/render/entity_name.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace {
constexpr float Padding = 24.0f;
constexpr float TitleGap = 8.0f;
constexpr float SectionGap = 24.0f;
constexpr float BorderWidth = 2.0f;
constexpr int TitleFontSize = 20;
constexpr int DetailFontSize = 16;
constexpr float DetailGap = 4.0f;
// Rows of a building's inventory shown at once; a bigger one (a storage) scrolls.
constexpr std::size_t BuildingVisibleRows = 4;
// Production method buttons per row.
constexpr std::size_t MethodColumns = 2;

ui::Rect slot_or_empty(const InventoryGrid& grid, std::size_t index) {
    const auto& slots = grid.slot_bounds();
    return index < slots.size() ? slots[index] : ui::Rect{};
}
} // namespace

BuildingPanel::BuildingPanel(WorldModel& model, std::shared_ptr<const input::Pointer> pointer)
    : model_(model),
      pointer_(std::move(pointer)),
      player_grid_(std::make_unique<InventoryGrid>(model.registry(), model.player_id())),
      close_button_(std::make_unique<ui::Button>("X", ui::theme::close_button_style(), true)),
      recruit_button_(std::make_unique<ui::Button>("Recruit", ui::theme::button_style(), true)),
      resupply_button_(std::make_unique<ui::Button>("Resupply", ui::theme::button_style(), true)) {
    close_button_->set_on_click([&model] { model.ui().close_transfer(); });
    recruit_button_->set_on_click([&model] { model.enqueue(::world::SoldierRecruitRequested{model.ui().transfer_target()}); });
    resupply_button_->set_on_click(
        [&model] { model.enqueue(::world::VehicleResupplyRequested{model.ui().transfer_target()}); });
    player_grid_->set_on_slot_click([this](std::size_t slot) {
        move_stack(model_.player_id(), model_.ui().transfer_target(), slot);
    });
}

bool BuildingPanel::recruit_visible() const {
    return model_.registry().has<::world::Recruiter>(model_.ui().transfer_target());
}

bool BuildingPanel::resupply_visible() const {
    return ::world::can_resupply_vehicle(model_.registry(), model_.ui().transfer_target());
}

ui::Rect BuildingPanel::resupply_bounds() const {
    return resupply_visible() ? resupply_button_->bounds() : ui::Rect{};
}

std::size_t BuildingPanel::method_count() const {
    const auto* methods = model_.registry().get<::world::ProductionMethods>(model_.ui().transfer_target());
    return methods != nullptr ? methods->methods.size() : 0;
}

ui::Rect BuildingPanel::method_bounds(std::size_t index) const {
    if (index >= method_count() || index >= method_buttons_.size()) {
        return {};
    }
    return method_buttons_[index]->bounds();
}

const ui::Button& BuildingPanel::method_button(std::size_t index) const {
    return *method_buttons_.at(index);
}

bool BuildingPanel::visible() const { return model_.ui().transfer_target() != 0 && !model_.ui().is_paused(); }

InventoryGrid& BuildingPanel::building_grid() const {
    const core::EntityId target = model_.ui().transfer_target();
    if (!building_grid_ || building_ != target) {
        // The tree points at the old grid: drop it before the grid goes away.
        root_.reset();
        building_grid_ = std::make_unique<InventoryGrid>(model_.registry(), target);
        building_grid_->set_on_slot_click(
            [this, target](std::size_t slot) { move_stack(target, model_.player_id(), slot); });
        building_ = target;
    }
    return *building_grid_;
}

ui::Rect BuildingPanel::recruit_bounds() const {
    return recruit_visible() ? recruit_button_->bounds() : ui::Rect{};
}

ui::Rect BuildingPanel::player_slot_bounds(std::size_t index) const {
    return slot_or_empty(*player_grid_, index);
}

ui::Rect BuildingPanel::building_slot_bounds(std::size_t index) const {
    return slot_or_empty(building_grid(), index);
}

void BuildingPanel::move_stack(core::EntityId from, core::EntityId to, std::size_t slot) const {
    const auto* inventory = model_.registry().get<::world::SolidInventory>(from);
    if (inventory == nullptr || slot >= inventory->capacity() || !inventory->slots()[slot]) {
        return;
    }
    const ::world::ItemStack stack = *inventory->slots()[slot];
    model_.enqueue(::world::ItemTransferRequested{from, to, stack.item, stack.count});
}

void BuildingPanel::update() {
    if (!root_) {
        return; // not laid out yet
    }
    // Slots, Recruit and the red X all react through the tree; the building's grid is in a
    // ScrollBox, which also takes the wheel and keeps clicks off its scrolled-out rows.
    forward_pointer(*root_, *pointer_);
}

void BuildingPanel::layout(const ui::Canvas& canvas, ui::Size screen) const {
    sync_tree();
    root_->layout(ui::centered(root_->preferred_size(canvas), screen), canvas);
}

void BuildingPanel::sync_tree() const {
    const core::EntityId target = model_.ui().transfer_target();
    building_grid(); // drops the tree when the target changed
    const auto lines = building_details(model_.registry(), target);
    const std::size_t methods = method_count();
    if (!root_ || lines.size() != detail_labels_.size() || methods != method_buttons_.size()) {
        root_ = build_tree(lines.size(), methods);
    }
    const core::Entity* building = model_.registry().find(target);
    building_title_->set_text(building != nullptr ? entity_name(building->label, building->id) : "");
    for (std::size_t i = 0; i < lines.size(); ++i) {
        detail_labels_[i]->set_text(lines[i]);
    }
    details_->set_visible(!lines.empty());
    // A building without slots shows no grid (and no gap above it).
    const auto* inventory = model_.registry().get<::world::SolidInventory>(target);
    building_view_->set_visible(inventory != nullptr && inventory->capacity() > 0);
    recruit_row_->set_visible(recruit_visible());
    resupply_row_->set_visible(resupply_visible());
    methods_section_->set_visible(methods > 0);
    sync_methods();
}

void BuildingPanel::sync_methods() const {
    const auto* methods = model_.registry().get<::world::ProductionMethods>(model_.ui().transfer_target());
    if (methods == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < method_buttons_.size(); ++i) {
        const ::world::ProductionMethod& method = methods->methods[i];
        ui::Button& button = *method_buttons_[i];
        button.set_enabled(method.available());
        if (!method.available()) {
            button.set_text(method.name + " (soon)");
            button.set_style(ui::theme::disabled_tab_style());
            continue;
        }
        button.set_text(method.name);
        button.set_style(i == methods->selected ? ui::theme::active_tab_style()
                                                : ui::theme::tab_style());
    }
}

// Player section (title + X, inventory), then the building section (name, details,
// inventory), the production methods and, for a recruiter, the Recruit button.
std::unique_ptr<ui::Box> BuildingPanel::build_tree(std::size_t detail_lines,
                                                   std::size_t methods) const {
    const auto label = [](int font_size) {
        return ui::label("").style(ui::theme::label_style().with_font_size(font_size)).build();
    };

    ui::BoxBuilder details = ui::column();
    details.gap(DetailGap);
    detail_labels_.clear();
    for (std::size_t i = 0; i < detail_lines; ++i) {
        auto line = label(DetailFontSize);
        detail_labels_.push_back(line.get());
        details.child(std::move(line));
    }
    auto details_box = details.build();
    details_ = details_box.get();

    auto title = label(TitleFontSize);
    building_title_ = title.get();
    auto player_title = label(TitleFontSize);
    player_title->set_text("Player");

    auto building_view = ui::scroll_box(*building_grid_)
                             .step(InventoryGrid::RowStep)
                             .max_height(BuildingVisibleRows * InventoryGrid::RowStep -
                                         InventoryGrid::SlotGap)
                             .build();
    building_view_ = building_view.get();

    // Production: one button per method; sync_methods() sets their text and state.
    ui::GridBuilder method_grid = ui::grid(MethodColumns);
    method_grid.gap(DetailGap);
    method_buttons_.clear();
    for (std::size_t i = 0; i < methods; ++i) {
        auto button = ui::button("").style(ui::theme::tab_style()).build();
        button->set_on_click(
            [this, i] { model_.enqueue(::world::ProductionMethodRequested{model_.ui().transfer_target(), i}); });
        method_buttons_.push_back(button.get());
        method_grid.child(std::move(button));
    }
    auto methods_title = label(DetailFontSize);
    methods_title->set_text("Production");
    auto methods_section = ui::column()
                               .gap(TitleGap)
                               .child(std::move(methods_title))
                               .child(method_grid.build())
                               .build();
    methods_section_ = methods_section.get();

    // Wrapped in a row so the stretch of the panel does not widen the button.
    auto recruit_row = ui::row().child_ref(*recruit_button_).build();
    recruit_row_ = recruit_row.get();

    auto resupply_row = ui::row().child_ref(*resupply_button_).build();
    resupply_row_ = resupply_row.get();

    return ui::column()
        .padding(Padding)
        .gap(SectionGap)
        .align(ui::Align::Stretch)
        .background(ui::theme::Panel)
        .border(ui::theme::Outline, BorderWidth)
        .child(ui::column()
                   .gap(TitleGap)
                   .align(ui::Align::Stretch)
                   .child(ui::row()
                              .justify(ui::Justify::SpaceBetween)
                              .align(ui::Align::Center)
                              .child(std::move(player_title))
                              .child_ref(*close_button_)
                              .build())
                   .child_ref(*player_grid_)
                   .build())
        .child(ui::column()
                   .gap(TitleGap)
                   .child(std::move(title))
                   .child(std::move(details_box))
                   .child(std::move(building_view))
                   .build())
        .child(std::move(methods_section))
        .child(std::move(recruit_row))
        .child(std::move(resupply_row))
        .build();
}

void BuildingPanel::draw(ui::Canvas& canvas, ui::Size screen) const {
    layout(canvas, screen);
    root_->draw(canvas);
}

} // namespace scene::world
