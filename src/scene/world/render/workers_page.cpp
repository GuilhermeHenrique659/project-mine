#include "scene/world/render/workers_page.hpp"

#include <algorithm>
#include <string>

#include "scene/world/render/entity_name.hpp"
#include "text/parse.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace gl = grouped_list;

namespace {

constexpr const char* EmptyText = "No building needs workers";

::world::BuildingType type_of(const ::world::WorkplaceEntry& entry) { return entry.type; }

std::string row_text(const ::world::WorkplaceEntry& entry) {
    return entity_name(entry.name, entry.id) + gl::tile_text(entry.tile) + " - " +
           text::format(entry.assigned) + "/" + text::format(entry.needed) + " workers";
}

std::string idle_text(const ::world::WorkerReport& report) {
    return "Idle workers: " + text::format(report.idle);
}

} // namespace

WorkersPage::WorkersPage(const core::Registry& registry, ::world::FactionId faction,
                         AssignHandler on_assign)
    : ui::Composite(ui::theme::label_style()),
      registry_(registry),
      faction_(faction),
      on_assign_(std::move(on_assign)) {}

::world::WorkerReport WorkersPage::grouped_report() const {
    ::world::WorkerReport report = ::world::worker_report(registry_, faction_);
    std::stable_sort(report.workplaces.begin(), report.workplaces.end(),
                     [](const ::world::WorkplaceEntry& a, const ::world::WorkplaceEntry& b) {
                         return a.type < b.type;
                     });
    return report;
}

// The idle count, then the list: a heading row per group, an indented row per shown
// workplace with its text and the - / + buttons (or the "no building" hint).
void WorkersPage::build_tree(const std::vector<Line>& lines) const {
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
        const core::EntityId id = line.id;
        auto label = gl::text(ui::theme::Text);
        auto remove = ui::button("-").on_click([this, id] { on_assign_(id, -1); }).build();
        auto add = ui::button("+").on_click([this, id] { on_assign_(id, 1); }).build();
        rows_.push_back({label.get(), remove.get(), add.get()});
        list.child(gl::indented_row()
                       .child(std::move(label))
                       .child(std::move(remove))
                       .child(std::move(add))
                       .build());
    }

    auto idle = gl::text(ui::theme::Text);
    idle_ = idle.get();
    set_tree(gl::page(std::move(idle), list));
}

void WorkersPage::sync(const ui::Canvas& canvas) const {
    const ::world::WorkerReport report = grouped_report();
    const auto& workplaces = report.workplaces;
    // Every line top to bottom: a group's heading, then its rows unless the group is folded.
    std::vector<Line> lines;
    for (std::size_t i = 0; i < workplaces.size(); ++i) {
        if (gl::starts_group(workplaces, i, type_of)) {
            lines.push_back({true, workplaces[i].type, 0});
        }
        if (!folded_.contains(workplaces[i].type)) {
            lines.push_back({false, workplaces[i].type, workplaces[i].id});
        }
    }
    if (!built_ || lines != lines_) {
        build_tree(lines);
        lines_ = lines;
        built_ = true;
    }

    idle_->set_text(idle_text(report));
    // Buttons sit right of the widest row text, so they line up in two columns.
    float text_width = 0.0f;
    for (const auto& entry : workplaces) {
        text_width = std::max(text_width, canvas.measure_text(row_text(entry), gl::FontSize).width);
    }
    std::size_t heading = 0;
    std::size_t row = 0;
    for (std::size_t i = 0; i < workplaces.size(); ++i) {
        const ::world::BuildingType type = workplaces[i].type;
        if (gl::starts_group(workplaces, i, type_of)) {
            headings_[heading++]->set_text(folded_.heading_text(
                type, workplaces[i].name, gl::group_size(workplaces, i, type_of)));
        }
        if (folded_.contains(type)) {
            continue;
        }
        rows_[row].text->set_text(row_text(workplaces[i]));
        rows_[row].text->set_width(text_width);
        ++row;
    }
}

} // namespace scene::world
