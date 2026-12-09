# Documentation

Reference material for project-mine. The rules every change must follow (build, tests, coding standards) stay in [AGENTS.md](../AGENTS.md); these pages describe what the code does and how it is organised. Working conventions for specific areas (where each kind of addition goes, the shared helpers to reuse, screens and widgets, the world logic, tests) are in [.claude/rules/](../.claude/rules/): plain Markdown files, which Claude Code loads automatically when it works on the matching paths.

| Page | Contents |
|---|---|
| [gameplay.md](gameplay.md) | What the game does today, from the player's point of view |
| [gameplay-military.md](gameplay-military.md) | Shooting, vehicles (driving, wheeled kinds, fuel, resupply), commanding units and augments |
| [gameplay-fog.md](gameplay-fog.md) | Fog of war: unknown, explored and visible chunks |
| [architecture.md](architecture.md) | Module map, how the layers communicate, adding a screen |
| [world-scene.md](world-scene.md) | `scene/world/`: `WorldModel`, its `WorldUi` and the controls |
| [world-renderers.md](world-renderers.md) | `scene/world/render/`: `WorldView` and every renderer of the world screen |
| [world-logic.md](world-logic.md) | `scene/world/core/` (`world::`): hub page linking the topic pages below |
| [world-factions-ai.md](world-factions-ai.md) | Factions and the AI bases |
| [ai-fog.md](ai-fog.md) | What the fog of war hides from the AI, and how it scouts |
| [ai-war-plan.md](ai-war-plan.md) | Plan in progress: an AI that wages war (steps, acceptance bar) |
| [world-systems.md](world-systems.md) | The systems and what each does on a tick |
| [world-entities.md](world-entities.md) | Entity archetypes and their spawn functions |
| [world-unit-orders.md](world-unit-orders.md) | Unit selection, move orders, paths, resupply (soldiers and vehicles) |
| [world-construction.md](world-construction.md) | Building catalog, build rules, building numbers |
| [world-components.md](world-components.md) | Components, occupancy, items, events, saving entities |
| [world-map.md](world-map.md) | Terrain, pathfinding and routes, isometric math |
| [persistence.md](persistence.md) | Settings, saves, data directory, entity serialization |
| [engine-modules.md](engine-modules.md) | `core/` ECS, `event/`, `ui/`, `input/`, `graphics/`, `logging/`, `text/` |
| [testing.md](testing.md) | Test layout and shared helpers |
| [issues.md](issues.md) | Known issues we decided to fix later, and what was decided for each |

Keep these pages up to date when the behaviour they describe changes.
