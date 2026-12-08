# Persistence (`persistence/`)

Saves user data to disk. Raylib-free.

## Data directory

`resolve_data_dir()`: `--data-dir <path>` > env `PROJECT_MINE_DATA_DIR` > build default (Debug: `resource/` relative to the working dir, Release: `%APPDATA%/ProjectMine`). For dev runs, `.env` in the project root (`PROJECT_MINE_DATA_DIR=resource`) is read at startup.

## Settings

- `SettingsStore` reads/writes `settings.cfg` (`key=value`, written via a temp file + rename).
- `SettingsPersistence` subscribes to `DisplaySettingsChanged` on the `EventBus` and saves.
- `Game(data_dir)` loads the saved settings at startup and opens the window with them.

## Saves

`SaveStore` reads/writes saved games as `saves/<name>.sav` (`key=value`): `name`, `created_at`, `seed` and the entities.

- Format version 2 writes each record as an `[entity]` section of `archetype=`, `label=` and `key=value` fields after the header. A record without archetype is dropped; field keys `archetype`/`label` and keys/values with line breaks are not written. Entities with `Health` save `health.current` (see `HealthCodec` in [world components](world-components.md)); a record without it loads at full health, or at the health its progress implies for an unfinished building.
- A file with a newer `version` is not loaded (so saving cannot drop its unknown data). A v1 file or a save without a seed loads with no entities / seed 0.
- Every save first moves the existing file to `<name>.sav_old` (replacing the previous backup); `load()` falls back to that backup when the current file is missing or corrupt.
- `list()` returns the loadable saves newest first.

`write_file_atomically()` (`atomic_file.hpp`) is the shared temp file + rename (+ optional backup) write.

How ECS entities become `EntityRecord`s is in [world-components.md](world-components.md#saving-entities).

## What a save holds

Name, creation time, world seed and the persistent entities: the Player (position restored; state always saved as `Idle`; inventory) and buildings (type, tile, construction progress, inventory), each with the faction it belongs to (a save from before factions loads as entirely the player's), and the AI commanders (their faction and treasury), plus the chunks each faction has seen ([gameplay-fog.md](gameplay-fog.md)).
