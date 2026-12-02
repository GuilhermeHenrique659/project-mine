---
name: obj-to-sprite
description: Turn a pre-made 3D model (Wavefront .obj with .mtl or .dds/.png textures, e.g. exported from Blender, 3ds Max or a downloaded asset) into an isometric sprite sheet for this game with tools/sprites/obj_to_sprite.py - pick the parts, axes, scale, facings and clips, render, preview and hook it in. Use whenever the user has a 3D model / .obj / .fbx / mesh in resource/model/ and wants a sprite, sheet or facings from it, wants to re-render or tweak a model-based sprite (the Battle Tank / T-90), or asks to "convert 3D to 2D", even if they never say "obj".
---

# 3D model -> sprite sheet

Pipeline: **3D model (pre-made, in `resource/model/`) -> `tools/sprites/obj_to_sprite.py` -> `resource/sprite/<category>/<name>_sheet.png` + `<name>.sprite`**. The game finds the sprite by its path, so no code change is needed unless the sprite is new to the graphics layer (then follow the `make-sprites` skill, "hook it in").

Python 3 from MSYS2, stdlib only. Run from the project root. `resource/` is outside git: **the command line is the source of truth**; record it below (Known models) when you make or change a model sprite.

## Files

- `tools/sprites/obj_to_sprite.py`: the renderer. Full option list in its docstring (`python tools/sprites/obj_to_sprite.py -h`).
- `tools/sprites/dds.py`: DDS texture reader (DXT1, DXT3, DXT5, uncompressed). Other formats (BC7, DX10 header) are not supported: convert them or add support there.
- `tools/sprites/pixel.py` (`write_sprite`, PNG I/O) and `preview.py`, shared with the other generators.

## What it does

- Each `.obj` passed is **one animation column**; the model is turned to `--facings N` angles (**1 to 359**), one **row** each: row i faces `i * 360 / N` degrees clockwise from North (screen up). That is the `world::Facing` angle for vehicles (`GameSprites::battle_tank` picks the nearest row, any row count); use `--facings 8` for units drawn by `world::Direction`.
- Same camera as the game: a tile is a 64x32 diamond, one tile of height = 38.4 px; depth buffer; Lambert light from the top left (as `vehicles.py`); 2x supersampling with hard (majority) edges; 1 px dark outline.
- Colours: vertex colours > texture (UVs, nearest texel, alpha < 128 cut out) > `Kd`. Materials with `Ke` are unlit. Textures come from `map_Kd` or, with `--texture-dir`, from a file named after the material (`8430f8ee_dds` -> `8430f8ee.dds`).
- Placement: footprint centre (or the `--center-on` groups' footprint) -> anchor; lowest point -> ground. `--fit T` scales the longest ground extent to T tiles. Frame size/anchor fitted over every facing unless `--frame WxH`.
- Clips: `idle` (column 0), `anim` when several columns, plus any `--clip NAME=first,count,fps`. **Check which clips the game asks for** (`src/graphics/game_sprites.cpp`): a missing clip draws the fallback box.

## Steps for a new model

1. **Inspect the .obj** before rendering: groups (`g`/`o`), materials (`usemtl`), bounds per group. Ripped/game assets often hold several copies, LODs, shadow or effect meshes: pick the groups to keep with `--groups`. A quick script printing `(material, group) -> bbox, face count` settles it.
2. **Axes**: up = the axis whose range starts at ~0 (ground) and is short; forward = the long ground axis, sign towards the barrel/nose (it sticks out of the hull's bbox). Blender exports default to `--up y --forward=-z`; 3ds Max to `--up z`.
3. **Textures**: no `.mtl`? find the files the material names point to and pass `--texture-dir`. Decode one to PNG and look at it if unsure (white/cloud textures are usually effects: drop those groups).
4. **Trial run** to the scratchpad with `--facings 8`, then `python tools/sprites/preview.py strip <out.png> <sheet.png>` and look: row 0 must point North, row N/4 East. Fix axes/scale/groups.
5. **Final run** into `resource/sprite/<category>/` with the real facing count and clips. Preview a few rows. Too dark? `--brightness 1.2`.
6. Record the command under Known models; update `docs/` if the sprite's layout (rows/clips) changed what the game reads.

## Known models

- **Battle Tank = T-90** (`resource/model/t90/t-90a(Elements_of_war).obj`, 3ds Max rip with three copies of the tank; the middle one is groups 1244/1245/1251/1252, the `0588ffb4` groups are a white effect). 72 facings, 78x42 frame; the model has no drive animation, so `drive` reuses the parked frame. **Do not run `vehicles.py` for the tank: it would overwrite this sheet.**

  ```
  python tools/sprites/obj_to_sprite.py battle_tank "resource/model/t90/t-90a(Elements_of_war).obj" --facings 72 --up z --forward=-y --fit 4.5 --groups DrawCall_1244,DrawCall_1245,DrawCall_1251,DrawCall_1252 --center-on DrawCall_1245 --texture-dir "resource/model/t90/t-90a(bp_sp)/Users/123/Documents/3DReaperDX/Textures" --clip drive=0,1,0
  ```

- **Forklift** (`resource/model/Forklift/Forklift_Obj/Forklift.obj`, Cinema 4D export, untextured: `Kd` colours only). Drawn for workers hauling (`Hauler`). 72 facings, 42x40 frame, no drive animation.

  ```
  python tools/sprites/obj_to_sprite.py forklift resource/model/Forklift/Forklift_Obj/Forklift.obj --facings 72 --up y --forward=-z --fit 1.5 --clip drive=0,1,0
  ```
