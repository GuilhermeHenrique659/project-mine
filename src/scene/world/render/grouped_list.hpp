#pragma once

#include <cstddef>
#include <memory>
#include <set>
#include <string>

#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/isometric.hpp"
#include "ui/box.hpp"
#include "ui/button.hpp"
#include "ui/label.hpp"

// The parts shared by the player-menu pages that list entries grouped by building type
// under collapsible headings ("[-] Mine (2)", see WorkersPage and LogisticsPage): their
// spacing, their labels, the folded groups and the page's shape.
namespace scene::world::grouped_list {

inline constexpr int FontSize = 20;
inline constexpr float RowGap = 12.0f;
inline constexpr float SectionGap = 16.0f;
inline constexpr float ButtonGap = 8.0f;
inline constexpr float Indent = 24.0f;

// " (x, y)": where an entry stands, after its name.
std::string tile_text(::world::TileCoord tile);

// An empty label of the list's font in `color`.
std::unique_ptr<ui::Label> text(ui::Color color);

// A row indented under its heading, its children ButtonGap apart.
ui::BoxBuilder indented_row();

// The groups the player folded by clicking their heading.
class FoldedGroups {
public:
    void toggle(::world::BuildingType type);
    bool contains(::world::BuildingType type) const { return folded_.contains(type); }

    // "[-] Mine (2)" ("[+]" while folded): the group's name and its entry count.
    std::string heading_text(::world::BuildingType type, const std::string& name,
                             std::size_t count) const;

    // A heading button that folds or unfolds `type` (its text is set by the page).
    std::unique_ptr<ui::Button> heading_button(::world::BuildingType type);

private:
    std::set<::world::BuildingType> folded_;
};

// Whether entries[i] starts a new group: the entries are sorted so a group's entries are
// consecutive, and `type_of(entry)` is the building type they are grouped by.
template <typename Entries, typename TypeOf>
bool starts_group(const Entries& entries, std::size_t i, TypeOf type_of) {
    return i == 0 || type_of(entries[i]) != type_of(entries[i - 1]);
}

// How many entries the group starting at `first` has.
template <typename Entries, typename TypeOf>
std::size_t group_size(const Entries& entries, std::size_t first, TypeOf type_of) {
    std::size_t count = 0;
    while (first + count < entries.size() &&
           type_of(entries[first + count]) == type_of(entries[first])) {
        ++count;
    }
    return count;
}

// Starts the list of a page: a column RowGap apart holding, when the list is empty, one
// indented row with `empty_text` in muted grey.
ui::BoxBuilder list(bool empty, const std::string& empty_text);

// The page: `summary` (a count line) above `list`.
std::unique_ptr<ui::Widget> page(std::unique_ptr<ui::Label> summary, ui::BoxBuilder& list);

} // namespace scene::world::grouped_list
