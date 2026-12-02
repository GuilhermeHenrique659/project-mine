---
name: review-changes
description: Code review of the pending changes in this C++/raylib game (the working tree, the current branch against main, or given commits) against this project's own rules - layer boundaries and events, raylib only in raylib_*.cpp, dependency injection, smart pointers, early return, naming, Given/When/Then and meaningful tests, docs kept in sync, the new-building checklist - plus quality issues the change introduces (duplicating a helper that already exists, a rule placed in the wrong layer, a speculative abstraction, a fragile constant). Use whenever the user asks to review, check or look over "my changes", "this branch", "the diff", "what I did", "before I commit/push/open a PR", or asks whether a change follows the project's conventions or architecture. For hunting runtime bugs in a diff the built-in code-review skill exists; this one checks conventions and design, and can be used alongside it.
---

# Reviewing the changes

A review here protects two things the compiler cannot: the architecture rules in AGENTS.md, and the habit of keeping one rule in one place. Review only what changed, but judge it against the code around it, because most problems are "this already exists elsewhere" or "this belongs in another layer".

## 1. Get the change

- Uncommitted work: `git status`, `git diff`, `git diff --staged`; new files in full.
- A branch: `git diff main...HEAD --stat`, then the diff per file, plus the uncommitted part.
- Given commits: `git show <sha>`.

Read AGENTS.md and the docs pages for the touched modules (docs/index.md). For each changed function, open enough of the surrounding file to know what is already there.

## 2. Check the project rules

For each, quote the line that breaks it:

- **Events, not calls, for business rules**: a view or widget that decides a game rule instead of publishing what the player asked for; a subscriber that can die before the bus holding a bare `subscribe` id instead of a `ScopedSubscription`.
- **Input**: controllers bind `input::Action`, never physical keys.
- **Layer boundaries**: raylib only in `raylib_*.cpp`; `ui/`, `core/`, `persistence/`, `logging/`, `text/`, `scene/world/core/` raylib-free; `scene/world/core/` (namespace `world`) includes no `ui/` and nothing else of `scene/`. Check the new `#include` lines.
- **Injection**: dependencies (registry, bus, input, pointer, roll, clock) through constructors; a new singleton or a global reached from inside a function is a finding.
- **Numbers in files** read and written with `text::parse<T>()` / `text::format()`.
- **Ownership**: `std::unique_ptr` by default, `shared_ptr` only for real sharing, no `new` / `delete`, no owning raw pointers.
- **Early return** instead of nested if/else.
- **Naming**: PascalCase types and constants/enumerators, snake_case functions/variables/files, trailing `_` on private members, `enum class`.
- **Tests**: new or changed behaviour has a test written Given / When / Then; no test that only reads a constant or catalog value back (see the review-tests skill for the patterns); test names PascalCase and stating the behaviour.
- **Docs**: the page describing the changed behaviour is updated in the same change (grep docs/ for the names touched); when docs or rules changed, run `python tools/check_docs.py` (broken links, pages past the size limit).
- **A new building**: walk the new-building skill's checklist (enum + `Last<Enum>`, save key, catalog, worker type, items, docs).

## 3. Check the design of what was added

- **Already exists?** For every new helper, constant or small class, grep for an existing one (`world::distance`, `world::centre_of`, `IsoProjection::scale()`, `ui::centered`, `ui::Composite`, `forward_pointer` in scene/pointer_forwarding.hpp, `grouped_list`, ... grep to confirm what exists today). A second copy is the most common finding.
- **Right layer?** Game decisions belong in `world::`; the scene model translates input into queued requests; renderers draw and forward input.
- **Speculative abstraction?** A new interface with one implementation and no stated extension plan, a new parameter nobody passes.
- **Fragile?** Tables sized from a hard-coded last enum value, magic numbers that duplicate a catalog value, a new `mutable` added to work around `const draw()`.

A suspected runtime bug is only a finding once a test (or a run) shows it; otherwise say what you would test. Do not flag style the codebase does not follow anywhere, and do not restate what the change does; every finding should be something the author would want to change.

## 4. Build and test

Build from the repository root in MSYS2 UCRT64 and run the full suite (commands in AGENTS.md; in PowerShell put `C:\msys64\ucrt64\bin` first on PATH). A new compiler warning is a finding. If the build cannot run, say so instead of guessing.

## 5. Report

Most important first; say plainly when there is nothing to report in a category.

```
## Must fix (breaks a project rule)
- `path:line` <rule>: <what the code does> -> <what it should do>
## Should fix (design / duplication)
- `path:line` <what already exists or where it belongs> -> <suggested change>
## Nits
- ...
## Checked and fine
- <rules checked with nothing to report, in one line>
Build: <clean / warnings>; tests: <n> passed / <failures>.
```

Offer to apply the fixes. Apply them only when asked; then rebuild, rerun the suite and report again. Do not commit unless asked.
