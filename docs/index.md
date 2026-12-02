# Documentation

Reference material for project-mine. The rules every change must follow (build, tests, coding standards) stay in [AGENTS.md](../AGENTS.md); these pages describe what the code does and how it is organised. Working conventions for specific areas (where each kind of addition goes, the shared helpers to reuse, screens and widgets, the world logic, tests) are in [.claude/rules/](../.claude/rules/): plain Markdown files, which Claude Code loads automatically when it works on the matching paths.

| Page | Contents |
|---|---|
| [gameplay.md](gameplay.md) | What the game does today, from the player's point of view |
| [architecture.md](architecture.md) | Module map, how the layers communicate, adding a screen |
| [world-scene.md](world-scene.md) | `scene/world/`: `WorldModel`, `WorldView` and the renderers |
| [world-logic.md](world-logic.md) | `scene/world/core/` (`world::`): components, systems, terrain, construction, isometric math |
| [persistence.md](persistence.md) | Settings, saves, data directory, entity serialization |
| [engine-modules.md](engine-modules.md) | `core/` ECS, `event/`, `ui/`, `input/`, `graphics/`, `logging/`, `text/` |
| [testing.md](testing.md) | Test layout and shared helpers |
| [issues.md](issues.md) | Known issues we decided to fix later, and what was decided for each |

Keep these pages up to date when the behaviour they describe changes.
