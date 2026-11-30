# Testing

`tests/` mirrors the `src/` modules (`tests/ui/`, `tests/persistence/`, `tests/scene/menu/`, ...). The test executable compiles all of `src/` except `src/main.cpp`.

Shared helpers live in `tests/support/` and are included as `"support/..."`:

- `fake_canvas.hpp`: a recording `Canvas` for widget tests.
- `fake_keyboard.hpp`: a `Keyboard` whose pressed keys, held keys and typed characters the test sets.
- `fake_pointer.hpp`: a `Pointer` whose position and release the test sets.
- `fake_input.hpp`: a world-bindings `InputHandler` over a `FakeKeyboard`, for the world model and its systems.
- `fake_drive.hpp`: `FakeDrive`, a `VehicleDrive` strategy that records the controls it is stepped with, what `control_towards()` was asked and how often it was blocked, and moves/faces as the test sets; `add_fake_drive(registry, id)` attaches one in a `Drive`. For testing the vehicle systems apart from any vehicle's physics.
- `always_hit.hpp`: `AlwaysHit`, a `world::HitRoll` that always hits; pass it to a `WorldModel` (or `ShootSystem`) whose test checks what a hit does.
- `temp_dir.hpp`: a temporary directory for persistence tests.

Rules for writing tests (Given/When/Then, only meaningful tests) are in [AGENTS.md](../AGENTS.md#tests); the practical conventions (reuse these fakes, no catalog read-backs, one loop per enum) are in [.claude/rules/tests.md](../.claude/rules/tests.md).
