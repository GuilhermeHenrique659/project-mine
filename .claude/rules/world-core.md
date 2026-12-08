---
paths:
  - "src/scene/world/core/**"
  - "src/scene/world/world_model.*"
---

# World logic (`world::`)

The simulation runs without a window and gives the same result at any frame rate. These rules keep it that way.

- **Layer**: `scene/world/core/` is raylib-free and view-free. It never includes `ui/`, raylib or anything else of `scene/` (not `render/`, `WorldModel`, `WorldView`). It never reads input either (no `input/`): the controls reach it as plain values or requests (`PlayerSteering`, `*Requested` events), built outside core.
- **Namespace**: everything here is `world::`. Subfolders add no namespace, and the folder name is not the namespace; do not confuse `world::` with the generic ECS `core::`.
- **Game rules live here**, not in `WorldModel` or a renderer: if the scene model needs a decision (which vehicle is nearest, what a new player starts with), write it as a `world::` function and call it.
- **Systems** get what they depend on (registry, bus, terrain, network, factory, roll) in the constructor and only take the time step in `update()`. Their order in `WorldModel`'s constructor is behaviour (input before movement, movement before the camera and passengers); add a new system at the point its inputs are ready and say why in a comment.
- **One tick at a time**: systems always get exactly `SimulationTick`. Player commands from the scene go through `WorldModel::enqueue()`, published at the start of the next tick, so the registry changes only inside a tick. The only exceptions are player-side state the systems only read (the selection, the site the player works on); do not add more without documenting them in docs/architecture.md.
- **Randomness is injected** (`HitRoll`, the terrain seed), so tests can make it deterministic.
- **Not everything is saved**: a component that must survive a save needs a codec (see the extension-points rule); orders, paths and caches are rebuilt instead.
