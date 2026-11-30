#pragma once

#include "input/pointer.hpp"
#include "ui/geometry.hpp"

namespace scene {

// Where the pointer is, as a ui::Point.
inline ui::Point pointer_point(const input::Pointer& pointer) {
    const input::PointerPosition at = pointer.position();
    return {at.x, at.y};
}

// Sends this frame's click and wheel, at the pointer's position, to anything that takes
// them: a widget tree laid out by the last draw (the world renderers) or a PanelView (the
// menu screens).
template <typename Target>
void forward_pointer(Target& target, const input::Pointer& pointer) {
    const ui::Point at = pointer_point(pointer);
    target.handle_pointer(at, pointer.released());
    target.handle_scroll(at, pointer.scroll());
}

} // namespace scene
