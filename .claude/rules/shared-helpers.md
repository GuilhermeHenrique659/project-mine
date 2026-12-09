---
paths:
  - "src/**"
---

# Use the shared helpers

Most quality fixes in this codebase so far were the same small helper written again in another file. Before writing a small utility (a distance, a centring rectangle, a pointer conversion, a label style), check this list and grep for an existing one. If you do write a new shared helper, put it where every layer that needs it can include it (not next to its first user), replace the copies it supersedes everywhere in `src/`, and add it here.

| Need | Use | Where |
|---|---|---|
| Length of a world vector, distance between world points | `world::length(v)`, `world::distance(a, b)` | `scene/world/core/isometric.hpp` |
| The world point at a tile's centre | `world::centre_of(tile)` | `scene/world/core/isometric.hpp` |
| Zoom factor for things sized in default-zoom pixels | `IsoProjection::scale()` | `scene/world/core/isometric.hpp` |
| Size a table by an enum | `Last<Enum>` constant next to the enum (`LastBuildingType`, `LastTileType`, `LastCharacterState`, `LastItemType`, `LastAugment`), never a hard-coded last value | the enum's header |
| A rect of a given size centred in an area | `ui::centered(size, area)` | `ui/box.hpp` |
| A widget showing changing game data | derive from `ui::Composite` (keeps its tree, rebuilds only when the shape changes) instead of hand-rolled `mutable` tree state | `ui/composite.hpp` |
| Pointer position as a `ui::Point`; send the frame's click and wheel to a widget tree or a `PanelView` | `scene::pointer_point()`, `scene::forward_pointer()` | `scene/pointer_forwarding.hpp` |
| A player-menu page listing entries grouped under foldable headings | `scene::world::grouped_list` | `scene/world/render/grouped_list.hpp` |
| The colour a faction is shown in to the local player | `scene::world::faction_color(faction, viewer)` | `scene/world/render/faction_color.hpp` |
| How panels name an entity ("Mine #3") | `entity_name(name, id)` | `scene/world/render/entity_name.hpp` |
| An entity's faction, whether two are allies, giving a spawned unit its building's faction, a faction's headquarters | `world::owner_of()`, `world::same_faction()`, `world::are_enemies()`, `world::inherit_owner()`, `world::find_headquarters()` | `scene/world/core/faction.hpp` |
| The nearest vehicle within reach, the player entity | `world::nearest_vehicle()`, `world::find_player()` | `scene/world/core/entities/` |
| Finishing a construction site (remove the site, free its builders, `BuildingCompleted`) | `world::complete_construction()` | `scene/world/core/systems/build_system.hpp` |
| Filling a vehicle's fuel tank from an inventory (a Storage Outpost's Fuel) | `world::refuel(registry, vehicle, from_inventory)` | `scene/world/core/components/fuel_tank.hpp` |
| Moving goods between a logistic route's ends (a hauler or a truck: what a building wants, loading, unloading, sending a worker home) | `wants()`, `load()`, `load_all()`, `unload()`, `load_liquid()`, `unload_liquid()`, `send_worker_home()` | `scene/world/core/hauling.hpp` |
| A character's stat after its passive skills | `world::attribute_of(registry, entity, attribute, base)` / `world::modified(skills, attribute, base)` | `scene/world/core/components/passive_skills.hpp` |
| Damage a shot deals (health, destruction, training target, dodge) | `world::apply_damage()` | `scene/world/core/damage.hpp` |
| How much damage a shooter's hit deals after its skills (Arm Servos) | `world::shot_damage(registry, shooter, base)` | `scene/world/core/damage.hpp` |
| How fast a walker moves now (running, skills) | `world::walk_speed(registry, id, mover)` | `scene/world/core/components/mover.hpp` |
| A path for a unit to walk up beside a building (resupply, augments) | `world::path_beside(registry, terrain, from, building)` | `scene/world/core/approach.hpp` |
| Giving a unit an augment (skill + its Health max) | `world::install_augment()`, `world::refresh_max_health()` | `scene/world/core/augments.hpp` |
| Where an aimed shot's pellets go and what they hit (firing and the aim preview) | `world::trace_pellets()` | `scene/world/core/aiming.hpp` |
| What a blast at a point damages (the artillery's hit and its aim preview) | `world::in_blast()` | `scene/world/core/aiming.hpp` |
| Whether a world-screen click or the wheel reaches the world (no pause, menu, transfer or modal panel over it) | `model.ui().pointer_reaches_world()`, `model.ui().wheel_reaches_world()` | `scene/world/world_ui.hpp` |
| The first and last tile that can be on screen | `scene::world::visible_tiles(projection, screen)` | `scene/world/render/visible_tiles.hpp` |
| Which faction claims a tile | `world::claimant_at(registry, tile)` | `scene/world/core/territory.hpp` |
| A bar filling as something progresses (a countdown, a load) | `ui::ProgressBar` / `ui::progress_bar()` | `ui/progress_bar.hpp` |
| A thick line on screen | `ui::Canvas::fill_line()` | `ui/canvas.hpp` |
| Numbers read from or written to a file | `text::parse<T>()` / `text::format()`, never `std::sto*` / `std::to_string` | `text/parse.hpp` |
| Draw a texture in a loop | by `TextureId` / `SpriteFrame` (`graphics::draw_frame`), never by name | `graphics/sprite.hpp` |

`std::hypot` stays only for screen points, integer tile deltas and terrain generation, which are not world points.
