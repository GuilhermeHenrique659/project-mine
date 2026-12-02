# World logic (`scene/world/core/`, namespace `world`)

The ECS content of the world, built on the generic `core/` ECS. It lives under `scene/world/` but is raylib-free and view-free. The rules for working here (layer, namespace, systems, ticks) are in [.claude/rules/world-core.md](../.claude/rules/world-core.md); where each kind of addition goes (a building feature, a placement rule, a saved component, a route planner, a vehicle type, a worker type) is in [.claude/rules/extension-points.md](../.claude/rules/extension-points.md).

The reference is split by topic so you can read only the page you need:

| Page | Covers |
|---|---|
| [world-factions-ai.md](world-factions-ai.md) | Factions (who owns what) and the AI bases that play rival factions. |
| [world-systems.md](world-systems.md) | The systems (`systems/`) and what each one does on a tick. |
| [world-entities.md](world-entities.md) | Every entity archetype (character, player, units, workers, soldiers, vehicles...) and its spawn function. |
| [world-unit-orders.md](world-unit-orders.md) | Unit selection, move orders, paths, resupply (soldiers and vehicles) |
| [world-construction.md](world-construction.md) | The building catalog, build rules and how a site becomes a building. Building numbers (cost, effort, staffing, power, recipes) live here. |
| [world-components.md](world-components.md) | Components, occupancy, items, events, and how entities are saved. |
| [world-map.md](world-map.md) | Terrain, pathfinding and routes, and the camera and isometric math. |
