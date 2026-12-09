---
paths:
  - "src/scene/world/**"
  - "src/graphics/**"
---

# Extending the world: where each new thing goes

The world code is built so that the common additions are one new piece in one known place, with no edits to the systems that use it. Before adding a new kind of something, find its extension point below and add to it; if you find yourself adding a type check (`if (registry.has<X>(id))`) or a `switch` in a system or renderer to handle the new thing, that is the sign you missed the extension point.

| To add | Add exactly this | Docs |
|---|---|---|
| A new building (or change its numbers) | Follow the `new-building` skill | world-construction.md |
| A new building feature (power, storage, recruiting...) | A component + a `.with()` on the catalog entry; `Construction` and `make_building()` do not change | world-construction.md |
| A new production method (another vehicle at the Vehicle Factory) | Its recipe + `.method(name)` on the catalog entry (or turn a `.planned_method(name)` into one); the panel, `ProductionMethodSystem` and the save do not change | world-construction.md |
| A new placement condition | A `BuildRule` subclass (`construction/build_rule.hpp`) | world-construction.md |
| A new production building's worker type | A `WorkerType` value, `to_string()`, a case in `type_at()` (`worker_type.cpp`) | world-entities.md |
| A new saved component | One codec, listed in `make_world_serializer()` (`save/`) | world-components.md, persistence.md |
| A new route combination (who walks where) | A `RoutePlanner` subclass, added to `default_route_planner()` | world-map.md |
| A new type of vehicle | Its spawner on `spawn_vehicle()` (its `VehicleSpec::sprite` names its sheet) registered in `make_entity_factory()`, with a `Drive{std::make_unique<ItsDrive>(spec)}`: reuse `TrackedDrive` (tracks) or `WheeledDrive` (wheels), or write a new `VehicleDrive` implementation for new physics; the vehicle systems and renderers do not change | world-entities.md |
| A new kind of entity on screen | One more `EntityStyle` in `EntityStyles::standard()` (most specific first), never a type check in `EntityRenderer` | world-renderers.md |
| A new sprite | Drop `<name>.sprite` and its sheet under `resource/sprite/` with the naming convention in `GameSprites` (a vehicle: `units/<Vehicle::sprite>`) (see the `make-sprites` / `obj-to-sprite` skills) | engine-modules.md, graphics |
| A new thing on the world screen | One more `Renderer` in `make_world_scene()` (list order = draw order, bottom first) | world-renderers.md |
| A new stat passive skills can change | An `Attribute` value (`components/passive_skills.hpp`, move `LastAttribute`); the system owning the stat reads it through `attribute_of(registry, entity, attribute, base)` | world-components.md |
| A new augment | Its `Augment` value (move `LastAugment`) and its `AugmentSpec` (cost, skill) in `augments.cpp`; the `AugmentSystem`, the AI and the save do not change (the level is the count of augments held: extend `AugmentLevel` too) | world-components.md, gameplay-military.md |
| A new enum value that sizes a table | Append it and move the enum's `Last<Enum>` constant (`LastBuildingType`, `LastTileType`, `LastCharacterState`, `LastItemType`, `LastAttribute`) | the world-*.md page that lists the enum (see world-logic.md) |
| A new player command | A `*Requested` event in `world/core/events/` and its system; the view queues it with `WorldModel::enqueue()`. Add a `WorldModel` method only when the command must decide something first (what is on the tile, the selection, the fog, the aim), never one that only forwards to `enqueue()` (see world-core rule) | architecture.md |
| A new thing the AI reads or does | A query or an `AiCommand` on `AiWorld` (`ai/api/`), implemented in `RegistryAiWorld`; the decisions never touch the registry or the bus | world-factions-ai.md |

When an addition does not fit any row, say so and propose the extension point before writing the special case.
