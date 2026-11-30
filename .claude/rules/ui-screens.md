---
paths:
  - "src/scene/**"
  - "src/ui/**"
---

# Screens and widgets

The UI is a raylib-free widget toolkit measured and drawn through `ui::Canvas`, so every screen can be laid out and clicked in tests with a `FakeCanvas`. That only holds if screens describe structure and let the toolkit do the geometry.

- **Never position or draw UI by hand.** Build the tree with the `ui::` builders: `ui::card()`, `ui::column()` / `ui::row()` boxes (padding, gap, align, justify, flex), `ui::button("...").on_click(...)`, `ui::scroll_box()`, `ui::grid()`. Centre with `ui::centered()`. Hand-computed rectangles drift from what the hit-testing uses.
- **Changing game data goes in a `ui::Composite`**: it keeps its tree between frames and rebuilds it only when the shape changes (rows added or removed), otherwise it updates texts and states in place, so hover and focus survive.
- **`.child()` owns a widget, `.child_ref()` borrows one** that the caller owns; a borrowed widget must outlive the box. Pointers into a tree (labels kept to update) die when the tree is rebuilt.
- **Layout before draw, hit-test from the last layout.** `layout()` runs before `draw()`; pointer handling uses the bounds of the last layout.
- **Click handlers announce, they do not decide**: publish a business event or call the model's request method; the rule lives in the model or a subscriber (AGENTS.md).
- **Inside `scene::`**, write the top-level namespaces as `::world` and `::core` when a name could be ambiguous (`scene::world` shadows `::world`).

## Adding a screen

1. A `View` (a `scene::PanelView` for a menu screen) builds the widget tree; click handlers publish business events.
2. A `Controller` turns input into calls on the view through an `input::InputHandler`, one handler per `input::Action`. A menu screen uses `scene::PanelController`, given a `RaylibKeyboard` and `RaylibPointer` in the factory and fakes in tests.
3. The rules go in a `Model` or an event subscriber, tested without a window (fake `Keyboard`, `FakeCanvas`, a real `EventBus`).
4. A `make_<name>_scene(game::Game&)` factory composes them into a `scene::Scene`.

For the world screen, a new element is a `Renderer` (see the extension-points rule); it reads the pointer through the injected `PointerGate` and returns `captures_pointer()` for the area it covers.
