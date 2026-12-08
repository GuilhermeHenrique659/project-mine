# Fog of war

What each faction knows of the map. The code is described in [world-systems.md](world-systems.md) (`FogSystem`) and [world-renderers.md](world-renderers.md) (`FogRenderer`).

The map is split in chunks of 16x16 tiles, each in one of three states for every faction:

- *Unknown* (never seen) is black: no terrain, resources or buildings.
- *Visible*, any chunk within sight of a unit or a building of the faction, shows everything live. Each sees 7 chunks around its own (for a building, around every chunk of its footprint): about one camera view at the default zoom in every direction, so twice the screen across, plus one chunk of buffer, so moving into a new chunk reveals ground well past the screen edge instead of at it (`SightChunks`).
- *Explored*, a chunk seen before, is dimmed and shows its terrain and the buildings that were there when it was last seen (their footprint in their faction's colour and their name; a site fainter), but no units; seeing it again refreshes it.

Units and buildings of other factions are drawn only on visible chunks. Every faction, the AI ones included, has its own fog; the screen shows the player's. The AI plays by its fog too: it attacks only what it has seen, and while it knows no enemy it sends a soldier to scout ([ai-fog.md](ai-fog.md)).

The map (M) shows the same fog for the whole known world at once: black, dimmed with remembered buildings, or live.

A save keeps the chunks each faction has seen; after loading they are explored, without the remembered buildings until seen again.
