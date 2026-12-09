#include "scene/world/render/augment_panel.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "scene/pointer_forwarding.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/systems/augment_system.hpp" // can_afford_augment
#include "scene/world/render/entity_name.hpp"
#include "text/parse.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace {

constexpr float PanelWidth = 760.0f;
constexpr float Padding = 24.0f;
constexpr float Gap = 12.0f;
constexpr float BorderWidth = 2.0f;
constexpr float Indent = 16.0f;
constexpr int TitleFontSize = 30;
constexpr int SectionFontSize = 22;
constexpr int OptionFontSize = 18;
constexpr ui::Color NoticeColor{230, 90, 80, 255};

const char* attribute_name(::world::Attribute attribute) {
    switch (attribute) {
        case ::world::Attribute::MaxHealth: return "max health";
        case ::world::Attribute::MoveSpeed: return "speed";
        case ::world::Attribute::BuildRate: return "build rate";
        case ::world::Attribute::Accuracy: return "accuracy";
        case ::world::Attribute::Damage: return "damage";
    }
    return "";
}

// "+50% max health" for a percent modifier, "+0.15 accuracy" for a flat one.
std::string effect_text(const ::world::PassiveSkill& skill) {
    std::string text;
    for (const ::world::AttributeModifier& modifier : skill.modifiers) {
        if (!text.empty()) {
            text += ", ";
        }
        text += modifier.value < 0.0f ? "" : "+";
        text += modifier.kind == ::world::ModifierKind::Percent
                    ? text::format(static_cast<int>(std::lround(modifier.value * 100.0f))) + "%"
                    : text::format(modifier.value);
        text += std::string(" ") + attribute_name(modifier.attribute);
    }
    return text;
}

std::string cost_text(const std::vector<::world::ItemStack>& cost) {
    std::string text;
    for (const ::world::ItemStack& stack : cost) {
        text += (text.empty() ? "" : ", ") + text::format(stack.count) + " " + ::world::to_string(stack.item.type);
    }
    return text;
}

std::unique_ptr<ui::Label> heading(std::string text) {
    return ui::label(std::move(text))
        .style(ui::theme::label_style().with_font_size(SectionFontSize).with_foreground(ui::theme::Accent))
        .build();
}

ui::Style option_style(bool picked) {
    const ui::Style base = picked ? ui::theme::start_button_style() : ui::theme::button_style();
    return base.with_font_size(OptionFontSize).with_padding(ui::Insets::symmetric(8.0f, 12.0f));
}

const ::world::SolidInventory* facility_stock(const core::Registry& registry, core::EntityId unit) {
    const auto* order = registry.get<::world::AugmentOrder>(unit);
    return order != nullptr ? registry.get<::world::SolidInventory>(order->facility) : nullptr;
}

} // namespace

AugmentOptions::AugmentOptions(const WorldModel& model, AugmentPick& pick)
    : ui::Composite(ui::theme::label_style()), model_(model), pick_(pick) {}

const ui::Button* AugmentOptions::option(::world::Augment augment) const {
    const auto found = options_.find(augment);
    return found == options_.end() ? nullptr : found->second;
}

std::string AugmentOptions::installed_text() const { return installed_; }

void AugmentOptions::sync(const ui::Canvas&) const {
    const core::Registry& registry = model_.registry();
    const core::EntityId unit = pick_.unit;
    const auto* skills = registry.get<::world::PassiveSkills>(unit);
    Shape shape{unit, {}};
    for (int i = 0; i <= static_cast<int>(::world::LastAugment); ++i) {
        const auto augment = static_cast<::world::Augment>(i);
        if (skills != nullptr && skills->has(::world::augment_spec(augment).skill.name)) {
            shape.held.push_back(augment);
        }
    }
    if (shape != shape_) {
        options_.clear();
        installed_.clear();
        ui::BoxBuilder column = ui::column();
        column.gap(Gap).align(ui::Align::Stretch);
        const ::world::AugmentLevel level =
            skills != nullptr ? ::world::augment_level(*skills) : ::world::AugmentLevel::Human;
        column.child(ui::label(std::string("Level: ") + ::world::to_string(level))
                         .style(ui::theme::label_style())
                         .build());
        column.child(heading("Installed"));
        for (const ::world::Augment augment : shape.held) {
            const ::world::AugmentSpec& spec = ::world::augment_spec(augment);
            installed_ += (installed_.empty() ? "" : ", ") + spec.skill.name;
            column.child(ui::row()
                             .style(ui::Style{}.with_padding({0.0f, 0.0f, 0.0f, Indent}))
                             .child(ui::label(spec.skill.name + " - " + effect_text(spec.skill))
                                        .style(ui::theme::label_style())
                                        .build())
                             .build());
        }
        if (shape.held.empty()) {
            installed_ = "None";
            column.child(ui::row()
                             .style(ui::Style{}.with_padding({0.0f, 0.0f, 0.0f, Indent}))
                             .child(ui::label("None").style(ui::theme::label_style().with_foreground(ui::theme::Muted)).build())
                             .build());
        }
        column.child(heading("Choose an augment"));
        for (int i = 0; i <= static_cast<int>(::world::LastAugment); ++i) {
            const auto augment = static_cast<::world::Augment>(i);
            if (std::find(shape.held.begin(), shape.held.end(), augment) != shape.held.end()) {
                continue;
            }
            const ::world::AugmentSpec& spec = ::world::augment_spec(augment);
            auto button = std::make_unique<ui::Button>(
                spec.skill.name + " - " + effect_text(spec.skill) + " (" + cost_text(spec.cost) + ")",
                option_style(false), true);
            AugmentPick& pick = pick_;
            button->set_on_click([&pick, augment] { pick.augment = augment; });
            options_[augment] = button.get();
            column.child(std::move(button));
        }
        if (options_.empty()) {
            column.child(ui::row()
                             .style(ui::Style{}.with_padding({0.0f, 0.0f, 0.0f, Indent}))
                             .child(ui::label("All augments installed")
                                        .style(ui::theme::label_style().with_foreground(ui::theme::Muted))
                                        .build())
                             .build());
        }
        set_tree(column.build());
        shape_ = std::move(shape);
    }
    // A pick no longer offered (just installed) is dropped.
    if (pick_.augment && !options_.contains(*pick_.augment)) {
        pick_.augment.reset();
    }
    const ::world::SolidInventory* stock = facility_stock(registry, unit);
    const auto* order = registry.get<::world::AugmentOrder>(unit);
    const std::optional<::world::Augment> installing = order != nullptr ? order->augment : std::nullopt;
    for (const auto& [augment, button] : options_) {
        const bool affordable = stock != nullptr && ::world::can_afford_augment(*stock, augment);
        if (!affordable && pick_.augment == augment && !installing) {
            pick_.augment.reset();
        }
        button->set_enabled(affordable && !installing);
        button->set_style(option_style(installing ? installing == augment : pick_.augment == augment));
    }
}

AugmentPanel::AugmentPanel(WorldModel& model, std::shared_ptr<const input::Pointer> pointer)
    : model_(model), pointer_(std::move(pointer)) {
    title_ = ui::label("").style(ui::theme::label_style().with_font_size(TitleFontSize)).build();
    notice_ = ui::label("").style(ui::theme::label_style().with_foreground(NoticeColor)).build();
    status_ = ui::label("").style(ui::theme::label_style()).build();
    bar_ = ui::progress_bar().build();
    close_ = ui::button("X")
                 .style(ui::theme::close_button_style())
                 .on_click([this] { model_.enqueue(::world::AugmentCancelRequested{pick_.unit}); })
                 .build();
    install_ = ui::button("Install")
                   .style(ui::theme::start_button_style())
                   .on_click([this] {
                       if (pick_.unit != 0 && pick_.augment) {
                           model_.enqueue(::world::AugmentChoiceRequested{pick_.unit, *pick_.augment});
                       }
                   })
                   .build();
    options_ = std::make_unique<AugmentOptions>(model, pick_);
    root_ = ui::column()
                .width(PanelWidth)
                .padding(Padding)
                .gap(Gap)
                .align(ui::Align::Stretch)
                .background(ui::theme::Panel)
                .border(ui::theme::Outline, BorderWidth)
                .child(ui::row()
                           .justify(ui::Justify::SpaceBetween)
                           .align(ui::Align::Center)
                           .child_ref(*title_)
                           .child_ref(*close_)
                           .build())
                .child_ref(*options_)
                .child_ref(*status_)
                .child_ref(*bar_)
                .child(ui::row()
                           .justify(ui::Justify::SpaceBetween)
                           .align(ui::Align::Center)
                           .child_ref(*notice_)
                           .child_ref(*install_)
                           .build())
                .build();
}

core::EntityId AugmentPanel::unit() const { return model_.augmenting_unit(); }

bool AugmentPanel::visible() const { return unit() != 0; }

void AugmentPanel::update() { forward_pointer(*root_, *pointer_); }

void AugmentPanel::layout(const ui::Canvas& canvas, ui::Size screen) const {
    const core::EntityId shown = unit();
    if (shown != pick_.unit) {
        pick_ = AugmentPick{shown, std::nullopt};
    }
    const core::Entity* entity = model_.registry().find(shown);
    title_->set_text("Augmentation - " + (entity != nullptr ? entity_name(entity->label, entity->id) : ""));
    const auto* order = model_.registry().get<::world::AugmentOrder>(shown);
    const bool installing = order != nullptr && order->augment.has_value();
    status_->set_visible(installing);
    bar_->set_visible(installing);
    status_->set_text("");
    bar_->set_progress(0.0f);
    if (installing) {
        const float left = std::max(0.0f, ::world::AugmentSeconds - order->elapsed);
        status_->set_text("Installing " + ::world::augment_spec(*order->augment).skill.name + ": " +
                          text::format(static_cast<int>(std::ceil(left))) + " s left");
        bar_->set_progress(order->elapsed / ::world::AugmentSeconds);
    }
    // Measured first: the options may drop a pick the stock can no longer pay.
    const ui::Size size = root_->preferred_size(canvas);
    const bool powered = order != nullptr && ::world::augmenter_powered(model_.registry(), order->facility);
    notice_->set_text(powered || shown == 0 ? "" : "No power: the facility cannot install augments");
    install_->set_enabled(pick_.augment.has_value() && powered && !installing);
    root_->layout(ui::centered({std::min(size.width, screen.width), std::min(size.height, screen.height)}, screen),
                  canvas);
}

void AugmentPanel::draw(ui::Canvas& canvas, ui::Size screen) const {
    layout(canvas, screen);
    root_->draw(canvas);
}

} // namespace scene::world
