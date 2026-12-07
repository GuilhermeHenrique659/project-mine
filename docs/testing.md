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

## Simulation tool

`build/project-mine-sim.exe` runs new games headless (no window, no input) and prints a short summary per world seed, for AI, balance and performance checks without a probe test. Its code is `src/sim/simulation.*` (tested in `tests/sim/`) and `sim/main.cpp` (arguments and printing only; it lives outside `src/` so the test executable does not get a second `main()`).

```
build/project-mine-sim.exe --seeds 1,42 --minutes 10
```

`--seeds` (default `1,42,2024`), `--minutes` (default 10) and `--war-every` (off by default), `--aggressiveness X` and `--conservativeness Y` (0..1; override the seeded traits of every AI right after the bases start) are optional; a bad argument prints a usage line to stderr and exits with 1. Game logs are discarded. Each seed prints:

- a header: `seed | minutes | ms per simulated second: worst, avg` (wall-clock time of one `update(1.0f)` call, the worst and the mean over the run);
- one line per faction that owns something (player first): `workers`, `soldiers`, `buildings` (finished), `sites` (still under construction), `power produced/demand kW`, and the `weapons` and `ammo` held in the faction's inventories (`ammo 322 (stock 256 carried 66)`: the part in buildings and the part carried by units, soldiers and haulers); an AI faction ends with `a=0.42 c=0.77` (its aggressiveness and conservativeness), followed by an indented line with its steel, electronics and tools and its finished buildings by type.
- with `--war-every M` (minutes), a war timeline every M minutes and at the end, one line per faction (`sim::WarTracker`): its soldiers split into armed (weapon and ammo), dry (weapon, no ammo) and unarmed, how many hold an attack order and their mean distance from their headquarters in tiles (how far the front is), how many walk to resupply, its vehicles, and the soldiers and buildings it has lost since the start.

## End-to-end suite (optional, slow)

`build/project-mine-e2e.exe` (sources in `e2e/`, built with the game but **not registered with ctest**, so `ctest` and the normal suite stay fast) plays whole new games headless and checks the AI at war on their war timeline (`sim::WarTracker`). It plays seeds 1 and 42 for 90 simulated minutes, sampled every 5 minutes, once and in parallel, and every test reads that shared result. One run takes about 10 minutes of wall time. Run it by hand when you change the AI, the economy or combat:

```
build/project-mine-e2e.exe --gtest_brief=1 2>&1 | grep -vE '^\[(INFO|WARN|DEBUG)\]'
```

Each test is one big situation (an army fielded in time, armies past the old cap, vehicles in battle, supplied front, a headquarters destroyed); a failure names the seed, minute and faction. These are the acceptance bar of [ai-war-plan.md](ai-war-plan.md), so the ones its open steps cover are expected to fail until those steps land.
