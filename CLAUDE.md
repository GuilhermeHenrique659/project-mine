# CLAUDE.md

Project rules (overview, build, architecture rules, tests, coding standards) live in AGENTS.md and must be followed:

@AGENTS.md

Reference docs (current gameplay, module details): [docs/index.md](docs/index.md). Read the relevant page before working on a module.

Area conventions live in `.claude/rules/` and load automatically for the paths they cover: `extension-points.md` (where each kind of addition goes), `shared-helpers.md` (helpers to reuse instead of rewriting), `ui-screens.md`, `world-core.md`, `tests.md`. Keep them current when an extension point or shared helper changes, as with the docs.

## Commands

Run from an MSYS2 UCRT64 environment (commands in AGENTS.md). Extras:

```
build/project-mine-tests.exe --gtest_filter=Suite.Case   # single test (wildcards allowed: Suite.*)
build/project-mine-sim.exe --seeds 1,42,2024 --minutes 10  # headless new games, one summary per seed (docs/testing.md)
python tools/check_docs.py                               # broken doc links and docs pages past the size limit
python tools/session_report.py --since YYYY-MM-DD        # time, tokens and estimated cost of recent Claude sessions
```

For AI, balance or performance checks, run `project-mine-sim` instead of writing throwaway probe tests.

## Keeping output small (token budget)

Everything a command prints stays in the context for the rest of the session and is re-read on every later step. Keep tool output short:

- **Tests:** run the test binary in brief mode with the game's log lines filtered out. A passing run then prints 3 lines; failures still print in full:
  ```
  build/project-mine-tests.exe --gtest_brief=1 2>&1 | grep -vE '^\[(INFO|WARN|DEBUG)\]'
  ```
  While iterating, add `--gtest_filter=Suite.*` for the suites you are changing. Run the full suite once before reporting the work as done.
- **Build:** `cmake --build build 2>&1 | grep -E 'error|warning' | head -40`. Run the build unfiltered only when that output isn't enough to find the cause.
- **Simulations and probes:** throwaway programs that run the world headless, such as AI or performance checks, print one summary line per run (seed, result, worst tick), never per-tick logs. Write long output to a file in the scratchpad and read only the part you need.
- **Reading code:** grep for the symbol and read the lines around it with an offset and limit. Read a whole file only when you are going to edit most of it, and don't re-read a file you already have in context.
- **Fewer steps:** every step re-reads the whole context, so group independent work into one step: read several files, run several greps, or check git and the build together in parallel tool calls, or in one shell command. Go one call per step only when the next call depends on the result of the previous one.
- **Docs pages stay small:** read only the docs page for the topic at hand (the world logic reference is split into `docs/world-*.md` pages; start from `docs/world-logic.md`). When a docs page grows past about 20k characters, split it by topic the same way.
- **Delegate implementation:** the user asks for this standing delegation. Once a step's behaviours, files and decisions are settled, hand the test-first implementation to the `implementer` subagent (`.claude/agents/implementer.md`, runs on Sonnet). Give it the behaviour list, the files involved and the decisions made. Keep with the main agent: design and clarifying questions, open-ended debugging, performance work, simulate-and-fix rounds, and steps small enough that writing the brief would cost more than doing them. After it reports, read its diff, check it against the plan and the project rules, and run the full suite before telling the user the step is done.
- **Local workflow, no pull requests:** the project has a single developer. Finish each feature, enhancement or fix with the `finish-feature` skill: build and full suite, commit on a local `feature/*` branch, local review with `review-changes`, `git merge --no-ff` into `master`, delete the branch. Do not open PRs, and push to GitHub only when the user asks.
- **Long work:** after each committed step of a multi-step feature, suggest that the user runs `/clear` before the next step. The commit, the docs and `docs/issues.md` carry the state. If something isn't written down anywhere, write a short handoff note first.

## Build layout (CMakeLists.txt)

- Sources are picked up by `GLOB_RECURSE ... CONFIGURE_DEPENDS` over `src/*.cpp` and `tests/*.cpp`: new files need no CMake edits.
- The test executable compiles **all of `src/` except `src/main.cpp`** together with `tests/`. Keep only `main()` in `src/main.cpp`.
- enet and tmxlite are bundled but **not linked yet**. To use them, add `tmxlite` / `enet ws2_32` to `setup_target()` (and copy `lib/libenet-7.dll` next to the exe for enet).
