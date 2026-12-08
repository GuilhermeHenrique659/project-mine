#include "scene/world/render/player_hud.hpp"
#include "scene/world/core/events/building_events.hpp"

#include <algorithm>

#include "graphics/icons.hpp"
#include "graphics/sprite.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/render/inventory_grid.hpp"
#include "text/parse.hpp"
#include "scene/world/render/cube.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace {
constexpr float TabSize = 64.0f;
constexpr float Padding = 8.0f;
constexpr float Gap = 8.0f;
constexpr float ItemHeight = 56.0f;
constexpr float ItemWidth = 240.0f;
constexpr float BorderWidth = 2.0f;
constexpr ui::Color PreviewValidFront{60, 170, 80, 140};
constexpr ui::Color PreviewValidTop{110, 220, 130, 140};
constexpr ui::Color PreviewBlockedFront{190, 50, 50, 140};
constexpr ui::Color PreviewBlockedTop{235, 100, 100, 140};
// After a refused click: opaque, saturated red.
constexpr ui::Color PreviewRejectedFront{220, 0, 0, 230};
constexpr ui::Color PreviewRejectedTop{255, 40, 40, 230};

// The selection's info above the bar: a card per cost item, the power demand on top.
constexpr float CardSize = 56.0f;
constexpr float CardIconInset = 6.0f;
constexpr float CardGap = 6.0f;
constexpr float InfoMargin = 10.0f;
constexpr int CardFontSize = 16;
constexpr int PowerFontSize = 18;
constexpr float LabelPadding = 6.0f;
constexpr ui::Color PowerColor{255, 214, 90, 255};

const std::vector<::world::ConstructionGroup>& catalog() {
    return ::world::construction_catalog();
}
} // namespace

PlayerHud::PlayerHud(WorldModel& model, std::shared_ptr<const input::Pointer> pointer)
    : model_(model), pointer_(std::move(pointer)),
      pick_([this](const ::world::Construction& construction) {
          selected_ = &construction;
          rejected_tile_.reset();
          open_tab_.reset();
      }) {
    ui::BoxBuilder bar = ui::row();
    bar.padding(Padding)
        .gap(Gap)
        .justify(ui::Justify::Center)
        .align(ui::Align::Center)
        .background(ui::theme::Panel)
        .border(ui::theme::Outline, BorderWidth);
    for (std::size_t i = 0; i < catalog().size(); ++i) {
        auto tab = std::make_unique<IconButton>(catalog()[i].icon, "", ui::Size{TabSize, TabSize});
        // Clicking a tab opens its list; clicking the open one closes it.
        tab->set_on_click([this, i] {
            if (open_tab_ == i) {
                open_tab_.reset();
            } else {
                open_tab_ = i;
            }
        });
        bar.child_ref(*tab);
        tabs_.push_back(std::move(tab));
    }
    bar_root_ = bar.build();
}

bool PlayerHud::visible() const { return model_.ui().is_build_bar_open() && !model_.ui().is_paused(); }

bool PlayerHud::captures_pointer(ui::Point position) const {
    return bar_.contains(position) || list_.contains(position);
}

std::size_t PlayerHud::tab_count() const { return tabs_.size(); }

ui::Rect PlayerHud::tab_bounds(std::size_t index) const {
    return index < tabs_.size() ? tabs_[index]->bounds() : ui::Rect{};
}

std::size_t PlayerHud::item_count() const {
    return open_tab_ ? catalog()[*open_tab_].constructions.size() : 0;
}

ui::Rect PlayerHud::item_bounds(std::size_t index) const {
    return index < items_.size() ? items_[index]->bounds() : ui::Rect{};
}

std::unique_ptr<ui::Box> PlayerHud::build_list(std::size_t tab) const {
    ui::BoxBuilder list = ui::column();
    list.padding(Padding).gap(Gap).background(ui::theme::Panel).border(ui::theme::Outline,
                                                                        BorderWidth);
    items_.clear();
    for (const ::world::Construction& construction : catalog()[tab].constructions) {
        auto item = std::make_unique<IconButton>(construction.icon, construction.name,
                                                 ui::Size{ItemWidth, ItemHeight});
        // Picking an entry selects it and closes the list (rebuilt by the next layout).
        item->set_on_click([this, &construction] { pick_(construction); });
        items_.push_back(item.get());
        list.child(std::move(item));
    }
    return list.build();
}

void PlayerHud::update() {
    const ui::Point position = pointer_point(*pointer_);
    const bool released = pointer_->released();
    // The list first (it sits above the bar), then the bar; both from the last layout.
    const bool on_hud = bar_.contains(position) || list_.contains(position);
    if (list_root_) {
        list_root_->handle_pointer(position, released);
    }
    bar_root_->handle_pointer(position, released);
    if (!released || on_hud || selected_ == nullptr) {
        return;
    }
    // A click on the world places the selected construction on the tile under the pointer;
    // a refused one keeps the selection and marks the tile rejected.
    const Preview shown = *preview();
    if (!shown.valid) {
        rejected_tile_ = shown.tile;
        return;
    }
    model_.enqueue(::world::BuildRequested{*selected_->type, shown.tile, model_.player_id()});
    selected_ = nullptr;
    rejected_tile_.reset();
}

std::optional<PlayerHud::Preview> PlayerHud::preview() const {
    const ui::Point position = pointer_point(*pointer_);
    if (selected_ == nullptr || bar_.contains(position) || list_.contains(position)) {
        return std::nullopt;
    }
    const ::world::TileCoord tile = model_.camera()
                                        .projection(screen_.width, screen_.height)
                                        .tile_at({position.x, position.y});
    return Preview{tile, model_.placement_status(*selected_, tile) == ::world::BuildResult::Ok,
                   rejected_tile_ == tile};
}

void PlayerHud::draw_preview(ui::Canvas& canvas) const {
    const auto shown = preview();
    if (!shown) {
        return;
    }
    const ::world::IsoProjection projection =
        model_.camera().projection(screen_.width, screen_.height);
    // The preview covers the selection's whole footprint, from the tile under the pointer.
    const ::world::TileSize footprint = selected_->size;
    const ::world::ScreenPoint center =
        projection.world_to_screen(::world::footprint_centre(shown->tile, footprint));
    const float tile = BuildingCubeSize * projection.scale();
    // Translucent green where it can be built, red where it cannot.
    const Cube cube =
        shown->valid      ? Cube::footprint(tile, footprint, PreviewValidFront, PreviewValidTop)
        : shown->rejected ? Cube::footprint(tile, footprint, PreviewRejectedFront, PreviewRejectedTop)
                          : Cube::footprint(tile, footprint, PreviewBlockedFront, PreviewBlockedTop);
    cube.draw(canvas, center);
}

void PlayerHud::draw_selection_info(ui::Canvas& canvas) const {
    if (selected_ == nullptr) {
        return;
    }
    const float middle = bar_.x + bar_.width / 2.0f;
    // Right above the bar: one card per item it costs, its icon and the count needed.
    const auto& cost = selected_->cost;
    const float count = static_cast<float>(cost.size());
    float x = middle - (count * CardSize + std::max(count - 1.0f, 0.0f) * CardGap) / 2.0f;
    const float cards_y = bar_.y - InfoMargin - CardSize;
    for (const ::world::ItemStack& stack : cost) {
        const ui::Rect card{x, cards_y, CardSize, CardSize};
        canvas.fill_rect(card, ui::theme::Outline);
        canvas.fill_rect({card.x + BorderWidth, card.y + BorderWidth, card.width - 2.0f * BorderWidth,
                          card.height - 2.0f * BorderWidth},
                         ui::theme::Panel);
        const ui::Rect icon{card.x + CardIconInset, card.y + CardIconInset,
                            card.width - 2.0f * CardIconInset, card.height - 2.0f * CardIconInset};
        // The item's icon, or its colour while there is none.
        if (!graphics::draw_loaded_sprite(canvas, {graphics::item_icon_name(stack.item.type),
                                                   std::nullopt},
                                          icon)) {
            canvas.fill_rect(icon, item_color(stack.item.type));
        }
        const std::string amount = "x" + text::format(stack.count);
        const ui::Size text = canvas.measure_text(amount, CardFontSize);
        canvas.draw_text(amount,
                         {card.x + card.width - text.width - 3.0f,
                          card.y + card.height - text.height - 2.0f},
                         CardFontSize, ui::theme::Text);
        x += CardSize + CardGap;
    }
    // On top of the cards: the power the building needs once built.
    const auto* consumer = selected_->blueprint.find<::world::PowerConsumer>();
    if (consumer == nullptr) {
        return;
    }
    const float top = cost.empty() ? bar_.y : cards_y;
    const std::string power = text::format(consumer->demand_kw) + " kW";
    const ui::Size text = canvas.measure_text(power, PowerFontSize);
    const ui::Rect label{middle - text.width / 2.0f - LabelPadding,
                         top - InfoMargin - text.height - 2.0f * LabelPadding,
                         text.width + 2.0f * LabelPadding, text.height + 2.0f * LabelPadding};
    canvas.fill_rect(label, ui::theme::Panel);
    canvas.draw_text(power, {label.x + LabelPadding, label.y + LabelPadding}, PowerFontSize,
                     PowerColor);
}

bool PlayerHud::is_disabled(const ::world::Construction& construction) const {
    return model_.build_status(construction) != ::world::BuildResult::Ok;
}

void PlayerHud::layout(const ui::Canvas& canvas, ui::Size screen) const {
    screen_ = screen;
    // Flush with the bottom edge of the screen, at least BarWidthCoverage wide; the tabs
    // are centred inside it.
    const ui::Size wanted = bar_root_->preferred_size(canvas);
    const float width = std::max(screen.width * BarWidthCoverage, wanted.width);
    bar_root_->layout({(screen.width - width) / 2.0f, screen.height - wanted.height, width,
                       wanted.height},
                      canvas);
    bar_ = bar_root_->bounds();
    for (std::size_t i = 0; i < tabs_.size(); ++i) {
        tabs_[i]->set_active(open_tab_ == i);
    }

    if (list_tab_ != open_tab_) {
        list_root_ = open_tab_ ? build_list(*open_tab_) : nullptr;
        if (!open_tab_) {
            items_.clear();
        }
        list_tab_ = open_tab_;
    }
    list_ = {};
    if (!list_root_) {
        return;
    }
    // Constructions the model refuses now are disabled.
    const auto& constructions = catalog()[*open_tab_].constructions;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        items_[i]->set_enabled(!is_disabled(constructions[i]));
    }
    // The drop-up grows upwards from the top of the bar, aligned with the left of its tab.
    const ui::Size size = list_root_->preferred_size(canvas);
    const ui::Rect& tab = tabs_[*open_tab_]->bounds();
    list_root_->layout({tab.x - Padding, bar_.y - size.height, size.width, size.height}, canvas);
    list_ = list_root_->bounds();
}

void PlayerHud::draw(ui::Canvas& canvas, ui::Size screen) const {
    layout(canvas, screen);
    draw_preview(canvas);
    bar_root_->draw(canvas);
    draw_selection_info(canvas);
    if (list_root_) {
        list_root_->draw(canvas);
    }
}

} // namespace scene::world
