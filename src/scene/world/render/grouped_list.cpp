#include "scene/world/render/grouped_list.hpp"

#include "text/parse.hpp"
#include "ui/theme.hpp"

namespace scene::world::grouped_list {

std::string tile_text(::world::TileCoord tile) {
    return " (" + text::format(tile.x) + ", " + text::format(tile.y) + ")";
}

std::unique_ptr<ui::Label> text(ui::Color color) {
    return ui::label("")
        .style(ui::theme::label_style().with_font_size(FontSize).with_foreground(color))
        .build();
}

ui::BoxBuilder indented_row() {
    ui::BoxBuilder row = ui::row();
    row.style(ui::Style{}.with_padding({0.0f, 0.0f, 0.0f, Indent}).with_gap(ButtonGap));
    return row;
}

void FoldedGroups::toggle(::world::BuildingType type) {
    if (!folded_.erase(type)) {
        folded_.insert(type);
    }
}

std::string FoldedGroups::heading_text(::world::BuildingType type, const std::string& name,
                                       std::size_t count) const {
    return std::string{contains(type) ? "[+] " : "[-] "} + name + " (" + text::format(count) +
           ")";
}

std::unique_ptr<ui::Button> FoldedGroups::heading_button(::world::BuildingType type) {
    return ui::button("").on_click([this, type] { toggle(type); }).build();
}

ui::BoxBuilder list(bool empty, const std::string& empty_text) {
    ui::BoxBuilder column = ui::column();
    column.gap(RowGap);
    if (empty) {
        auto hint = text(ui::theme::Muted);
        hint->set_text(empty_text);
        column.child(indented_row().child(std::move(hint)).build());
    }
    return column;
}

std::unique_ptr<ui::Widget> page(std::unique_ptr<ui::Label> summary, ui::BoxBuilder& list) {
    return ui::column().gap(SectionGap + RowGap).child(std::move(summary)).child(list.build()).build();
}

} // namespace scene::world::grouped_list
