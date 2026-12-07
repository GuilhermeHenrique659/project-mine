# The AI and the fog of war

Every AI faction knows of the others only what its own fog of war shows ([gameplay-fog.md](gameplay-fog.md)). `AiSystem` and `RegistryAiWorld` take an optional `const FogOfWar*` (`WorldModel` passes its own); without one (most tests) the AI sees the whole map and has nothing to explore.

**What the fog hides from the AI** (`RegistryAiWorld`):

- `attack_target()`: only enemy buildings the faction knows of (`FogOfWar::knows()`: seen now, or remembered in the snapshot of an explored chunk) are targets (`choose_target()` / `nearest_target()` in `ai_military.hpp` take the fog).
- `ore_blocker()`: an enemy building it has never seen does not count as blocking its ore.
- The threat map (`danger_for()`, site choice): a threat cell is a fog chunk (`ThreatCellSize == ChunkSize`), and only the cells the asking faction sees add danger.

Its own buildings, workers and stocks, and the terrain (a pure function of the seed), are not hidden.

**Scouting** (`brain/explore.cpp`, first phase of each think). While the faction knows no target and has an armed soldier, its last armed soldier becomes the scout (`AiMemory::scout`) and walks (`Move`) to the centre of the unknown chunk nearest home (`AiWorld::unexplored_tile()`, `FogOfWar::nearest_unknown()`, up to `AiScoutRings` (40) rings of chunks). Once that chunk is explored (`AiWorld::explored()`) it goes on to the next. A goal still unknown after `AiScoutTimeout` (90 s) is skipped for good (out of reach). With nothing left to explore there is no scout. Once a target is known the scout is released and joins the army. `exterminate()` never calls the scout back home.
