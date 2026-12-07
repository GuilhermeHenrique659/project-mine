# Known issues

Problems we know about and have decided to fix later. Each entry says what goes wrong, who it hits, and what was decided. When one is fixed, remove it from here and update the pages that point to it.

- **The AI ignores the fog of war.** Every faction has a fog (`FogOfWar`), but the AI still reads the whole registry and map, so it knows where the player is without exploring. Decided: make `AiWorld` answer through the faction's fog in the explore phase of the AI work (`ai/brain/explore.hpp`).
