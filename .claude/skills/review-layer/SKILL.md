---
name: review-layer
description: Quality sweep of one layer or module of this C++/raylib game (the world model and systems in scene/world/core, the world view and renderers in scene/world/render, graphics/, ui/, input/, persistence/, game/, ...) - find duplicated logic, near-copy files, hand-rolled code that an existing helper already does, dead or speculative abstractions, SOLID violations (god classes, rules in the wrong layer, singletons instead of injection, switch-on-type), fragile constants and comments or docs that no longer match the code; apply the safe behaviour-preserving fixes, propose the structural ones, update the docs and prove it with a clean build and the full test suite. Use whenever the user asks to review, check, audit, clean up, refactor or improve the code quality of a layer, module, folder or "the model / the view / the graphics", mentions duplication, over-engineering, SOLID, code smells or tech debt, or says "now check <some part>", even without the word review.
---

# Reviewing a layer

The goal is a codebase where each rule lives in one place, in the layer that owns it, so the next feature is one change instead of five. Review one layer at a time: a whole-repo sweep produces a long list nobody acts on.

## 1. Load the rules and the map

Read AGENTS.md (architecture rules, coding standards), docs/architecture.md and the docs page for the layer (docs/index.md lists them). The layer rules are the yardstick: views publish events instead of calling rules, `scene/world/core/` is raylib-free and never includes `ui/` or the rest of `scene/`, only `raylib_*.cpp` touch raylib, dependencies come in through constructors, numbers go through `text::parse` / `text::format`.

Then size the layer (`wc -l` over its files) and read its entry points first (for the world: `world_model.*`, `world_scene.cpp`, `world_view.*`, `renderer.hpp`), then the biggest files. For a large layer, read the headers and grep before reading every body.

## 2. Hunt, mostly with grep

Duplication rarely shows up file by file; it shows up when you grep for the idiom:

- **Same helper in several files**: functions with the same name in anonymous namespaces (`grep -rn '^float distance(' src`), or the same expression written out inline (`std::hypot(b.x - a.x, ...)` appeared ~15 times).
- **Near-copy files**: two classes with the same constants, the same build_tree skeleton, the same "group / fold / heading" logic (the Workers and Logistics pages). Diff them mentally; extract what is shared.
- **Hand-rolled versions of existing helpers**: before accepting any small utility, grep for one that exists. Examples at the time of writing (grep to confirm they still exist): `world::distance` / `world::length` (isometric.hpp), `IsoProjection::scale()`, `ui::centered()`, `ui::Composite` (keeps a widget tree, rebuilds on shape change), `world::centre_of(tile)`, `forward_pointer()` / `pointer_point()` (scene/pointer_forwarding.hpp), `grouped_list` (render/grouped_list.hpp), `Last<Enum>` constants for tables sized by an enum.
- **Rules in the wrong layer**: game decisions inside the scene model or a renderer (picking the nearest vehicle, setting up a new player's inventory) belong in `world::`; asset or icon names inside `world::` belong to graphics.
- **Dead and speculative abstractions**: a virtual method no caller reads (`Inventory::type()` was implemented three times, read never), an interface with one implementation and no stated plan. Grep the callers before calling it dead. One implementation is fine when it is a documented extension point with a fake in `tests/support/` (`VehicleDrive`); say so rather than flagging it.
- **SOLID smells**: a class with many unrelated jobs (WorldModel: simulation + UI state + commands + shot traces), a renderer that is both a widget and a world tool, `instance()` singletons reached from free functions (hidden dependency, tests need `reset()`), a growing list of near-identical methods per type where a lookup by name would do (as `GameSprites::vehicle(name)` replaced `battle_tank()` and `forklift()`), `mutable` piles from doing layout in `const draw()`.
- **Fragile constants**: tables sized from a hard-coded "last" enum value instead of a `Last<Enum>` constant next to the enum.
- **Stale words**: comments above the wrong declaration, docs that state a rule the code breaks (the "registry only changes inside a tick" claim had exceptions). Decide which side is right; usually document the real behaviour.

## 3. Sort what you found

A suspected bug found while reading is a hypothesis until a test reproduces it. Write the Given / When / Then test before reporting it as a bug: one reviewer reported that settings files with Windows line endings are ignored, but text-mode streams already turn `
` into `
`, so the test passed on the unchanged code. If it reproduces, it is a bug fix (the tdd skill); if not, keep the test only when it guards a real scenario and drop the claim.


- **Safe**: behaviour-preserving and local. Extract a shared helper, replace copies with it, delete dead code, move a rule into the core with the same behaviour, fix comments. Apply these.
- **Structural**: splits a class, changes ownership or a public interface many files use, removes a singleton. Propose these with the concrete shape (what the new pieces are called and own) and let the user choose. Doing them unasked makes a diff too big to review.

If the user only asked for a report, apply nothing and present both lists.

## 4. Apply the safe tier carefully

Mechanical edits across many files are where this goes wrong. Three traps that happened:

- **CRLF files**: regex/sed patterns written with `\n` silently match nothing. Use the Edit tool, or a Python script that reads with `newline=''` and keeps the file's newline style, then check `git diff --stat` shows every file you expected.
- **Name shadowing**: introducing a free function `length()` breaks `const float length = length(v);` (the local is in scope in its own initializer). Qualify the call (`world::length(v)`) or rename the local.
- **Wrong types**: a pattern that matches `hypot(a.x - b.x, ...)` also matches screen-space points. Check each replacement's types and revert the ones that are not the type the helper takes.

After extracting a helper, grep for the old idiom again across the whole of `src/`, not just the layer: every copy left behind either gets replaced or is a deliberate exception you can name (different types, a different meaning). A doc line that says "the one place for X" is only true once that grep comes back clean.

Put a shared helper where everything that needs it can include it. A helper placed next to its first user (`scene/world/render/`) cannot be reached by an earlier copy in another layer (`scene/panel_view.cpp`), so that copy survives. Check who else does the same thing before choosing the header.

A new public helper with a real rule in it (a "nearest within reach" search) gets a focused Given / When / Then test; pure extractions are covered by the existing suite. New files need no CMake change (GLOB_RECURSE).

## 5. Update the docs

Update the page that describes each thing you changed (AGENTS.md asks for it): new helpers and where they live, things that moved layer, removed APIs, corrected claims. Grep docs/ for every name you renamed, moved or removed.

## 6. Prove it

Build from the repository root in MSYS2 UCRT64 (`cmake --build build`, then `ctest --test-dir build --output-on-failure`; in PowerShell put `C:\msys64\ucrt64\bin` first on PATH). Zero warnings is part of done. If the build says "no work to do" right after your edits, you are probably in the wrong directory. Do not commit unless asked.

## 7. Report

```
## Applied
**<category>** (duplicated logic / rules moved to the right layer / dead abstraction / ...)
- <what was repeated or wrong, where, how many copies> -> <the one place it lives now>
## Docs updated
- <page>: <what changed>
## Proposed (each is a design change)
1. **<name>** (<principle>): <the problem in one or two sentences> -> <the concrete shape of the fix>
   ...
Build: clean, no warnings; tests: <n> passed. Nothing committed.
```

Close by asking which proposals to take on, or whether to commit.
