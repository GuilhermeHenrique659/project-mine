#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "scene/world/core/components/owner.hpp"
#include "ui/geometry.hpp"
#include "ui/theme.hpp"

namespace scene::world {

// The colours of the other factions on screen, picked by faction number (cycling).
inline constexpr std::array<ui::Color, 4> RivalColors{{
    {220, 70, 60, 255},   // red
    {235, 150, 40, 255},  // orange
    {170, 90, 210, 255},  // purple
    {60, 190, 200, 255},  // cyan
}};

// How `faction` is shown to `viewer` (the local player's faction): its own things, and those
// of no faction, in the usual muted colour; any other faction in its own colour.
inline ui::Color faction_color(::world::FactionId faction, ::world::FactionId viewer) {
    if (faction == viewer || faction == ::world::NoFaction) {
        return ui::theme::Muted;
    }
    const auto number = static_cast<std::size_t>(static_cast<std::uint16_t>(faction));
    return RivalColors[number % RivalColors.size()];
}

} // namespace scene::world
