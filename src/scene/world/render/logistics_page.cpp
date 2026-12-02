#include "scene/world/render/logistics_page.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "scene/world/core/logistics_report.hpp"
#include "scene/world/render/entity_name.hpp"
#include "text/parse.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace gl = grouped_list;

namespace {

constexpr const char* EmptyText = "No logistic routes: build a storage";

::world::BuildingType type_of(const ::world::LogisticEntry& entry) { return entry.to_type; }

// "Storage #3 (0, 0)".
std::string end_text(const ::world::LogisticEnd& end, core::EntityId id) {
    return entity_name(end.name, id) + gl::tile_text(end.tile);
}

std::string row_text(const ::world::LogisticEntry& entry) {
    const std::string length =
        entry.length > 0 ? text::format(entry.length) + " tiles" : std::string{"unreachable"};
    // Workers cannot carry liquids: a liquid row counts trucks only.
    const std::string workers =
        entry.cargo == ::world::RouteCargo::Solid ? text::format(entry.haulers) + " workers, " : "";
    return end_text(entry.from, entry.key.from) + " -> " + end_text(entry.to, entry.key.to) +
           " - " + length + " - " + workers + text::format(entry.trucks) + " trucks";
}

std::string count_text(std::size_t count) { return "Logistic routes: " + text::format(count); }

std::pair<core::EntityId, core::EntityId> key_of(::world::RouteKey route) {
    return {route.from, route.to};
}

} // namespace

LogisticsPage::LogisticsPage(const core::Registry& registry, const ::world::RouteNetwork& network,
                             ::world::FactionId faction, AssignHandler on_assign, ModeHandler on_mode,
                             TruckHandler on_trucks)
    : ui::Composite(ui::theme::label_style()), registry_(registry), network_(network),
      faction_(faction), on_assign_(std::move(on_assign)), on_mode_(std::move(on_mode)),
      on_trucks_(std::move(on_trucks)) {}

::world::HaulMode LogisticsPage::chosen_mode(::world::RouteKey route) const {
    const auto chosen = modes_.find(key_of(route));
    if (chosen != modes_.end()) {
        return chosen->second;
    }
    for (const auto& entry : ::world::logistics_report(registry_, network_, faction_)) {
        if (entry.key == route && entry.mode) {
            return *entry.mode;
        }
    }
    return ::world::HaulMode::Take;
}

void LogisticsPage::change_mode(::world::RouteKey route, bool take, bool put) const {
    // A route always carries one way at least: unchecking the last checked box is refused
    // (the next sync shows the box checked again).
    const auto next = ::world::haul_mode(take, put);
    if (!next) {
        return;
    }
    modes_[key_of(route)] = *next;
    on_mode_(route, *next);
}

// The route count, then the list: a heading row per group, an indented row per shown route
// with its text, the Take / Put checkboxes and the - / + buttons (or the storage hint).
void LogisticsPage::build_tree(const std::vector<Line>& lines) const {
    headings_.clear();
    rows_.clear();

    ui::BoxBuilder list = gl::list(lines.empty(), EmptyText);
    for (const Line& line : lines) {
        if (line.heading) {
            auto heading = folded_.heading_button(line.type);
            headings_.push_back(heading.get());
            list.child(ui::row().child(std::move(heading)).build());
            continue;
        }
        const ::world::RouteKey route = line.route;
        // Each box asks for the mode with its own direction switched, read at click time.
        auto take = ui::checkbox("Take")
                        .on_change([this, route](bool on) {
                            change_mode(route, on, ::world::puts(chosen_mode(route)));
                        })
                        .build();
        auto put = ui::checkbox("Put")
                       .on_change([this, route](bool on) {
                           change_mode(route, ::world::takes(chosen_mode(route)), on);
                       })
                       .build();
        auto remove = ui::button("-")
                          .on_click([this, route] { on_assign_(route, chosen_mode(route), -1); })
                          .build();
        auto add = ui::button("+")
                       .on_click([this, route] { on_assign_(route, chosen_mode(route), 1); })
                       .build();
        auto truck_remove = ui::button("-")
                                .on_click([this, route] { on_trucks_(route, chosen_mode(route), -1); })
                                .build();
        auto truck_add = ui::button("+")
                             .on_click([this, route] { on_trucks_(route, chosen_mode(route), 1); })
                             .build();
        // Workers cannot carry liquids.
        const bool workers = line.cargo == ::world::RouteCargo::Solid;
        remove->set_visible(workers);
        add->set_visible(workers);
        auto label = gl::text(ui::theme::Text);
        rows_.push_back({label.get(), take.get(), put.get(), remove.get(), add.get(),
                         truck_remove.get(), truck_add.get()});
        list.child(gl::indented_row()
                       .child(std::move(label))
                       .child(std::move(take))
                       .child(std::move(put))
                       .child(std::move(remove))
                       .child(std::move(add))
                       .child(std::move(truck_remove))
                       .child(std::move(truck_add))
                       .build());
    }

    auto count = gl::text(ui::theme::Text);
    count_ = count.get();
    set_tree(gl::page(std::move(count), list));
}

void LogisticsPage::sync(const ui::Canvas& canvas) const {
    const auto report = ::world::logistics_report(registry_, network_, faction_);
    // Every line top to bottom: a group's heading, then its rows unless the group is folded.
    std::vector<Line> lines;
    for (std::size_t i = 0; i < report.size(); ++i) {
        if (gl::starts_group(report, i, type_of)) {
            lines.push_back({true, report[i].to_type, {}, {}});
        }
        if (!folded_.contains(report[i].to_type)) {
            lines.push_back({false, report[i].to_type, report[i].key, report[i].cargo});
        }
    }
    if (!built_ || lines != lines_) {
        build_tree(lines);
        lines_ = lines;
        built_ = true;
    }

    count_->set_text(count_text(report.size()));
    // The controls sit right of the widest row text, so they line up in columns.
    float text_width = 0.0f;
    for (const auto& entry : report) {
        text_width = std::max(text_width, canvas.measure_text(row_text(entry), gl::FontSize).width);
    }
    std::size_t heading = 0;
    std::size_t row = 0;
    for (std::size_t i = 0; i < report.size(); ++i) {
        if (gl::starts_group(report, i, type_of)) {
            headings_[heading++]->set_text(folded_.heading_text(
                report[i].to_type, report[i].to.name, gl::group_size(report, i, type_of)));
        }
        if (folded_.contains(report[i].to_type)) {
            continue;
        }
        const ::world::HaulMode mode = chosen_mode(report[i].key);
        Row& shown = rows_[row++];
        shown.text->set_text(row_text(report[i]));
        shown.text->set_width(text_width);
        shown.take->set_checked(::world::takes(mode));
        shown.put->set_checked(::world::puts(mode));
    }
}

} // namespace scene::world
