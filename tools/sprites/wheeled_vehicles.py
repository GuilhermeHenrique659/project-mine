"""Generates the wheeled vehicle sprites in resource/sprite/units/.

Run from the project root:  python tools/sprites/wheeled_vehicles.py [output_dir]

cargo_truck, liquid_cargo_truck and mobile_artillery: each a 3D solid in its own frame
(forward / right / up, in tiles) sampled into voxels and drawn like the tank in
vehicles.py (same camera, light and outline, which this script reuses). One row per
facing, FACINGS rows splitting the turn evenly from North, clockwise (the world::Facing
angle); column 0 parked, columns 1..DRIVE_FRAMES the drive cycle (the wheels' lugs turn).
Clips idle and drive go to <name>.sprite (pixel.write_sprite).
"""
import math
import os
import sys

from pixel import blank, shade, write_sprite
from vehicles import ANCHOR, FRAME_H, FRAME_W, outlined, project, voxelize

FACINGS = 72                 # one row every 5 degrees, like the Battle Tank sheet
DRIVE_FRAMES = 4
DRIVE_FPS = 10
COLUMNS = 1 + DRIVE_FRAMES
BOUNDS = ((-0.62, 0.82), (-0.30, 0.30), (0.0, 0.56))
# The shapes are designed 1.44 tiles long and drawn SCALE times bigger: a real truck is about
# 8 m, 4 tiles (1 tile ~ 2 m, the character's scale). Frame and anchor grow with it.
SCALE = 2.8
FRAME = (round(FRAME_W * SCALE), round(FRAME_H * SCALE))
FRAME_ANCHOR = (round(ANCHOR[0] * SCALE), round(ANCHOR[1] * SCALE))

WHEEL_RADIUS = 0.09
WHEEL_Z = WHEEL_RADIUS
WHEEL_INNER, WHEEL_OUTER = 0.15, 0.25   # |r| span of the tyres
LUGS = 6                                # tread blocks round a tyre

CAB = (72, 96, 118)          # steel blue, as the industrial kit
CAB_DARK = (48, 62, 78)
CHASSIS = (46, 46, 52)
TYRE = (34, 34, 38)
TYRE_LUG = (66, 66, 72)
HUB = (150, 150, 140)
GLASS = (70, 245, 255)       # the kit's glowing cyan
CONTAINER = (196, 116, 48)
CONTAINER_RIB = (150, 86, 36)
TANK = (176, 182, 188)
TANK_BAND = (230, 180, 40)
OLIVE = (96, 110, 66)
OLIVE_DARK = (70, 80, 50)
BARREL = (60, 64, 56)


# --- shared parts ----------------------------------------------------------------------

def wheel(f, r, z, axles):
    """A tyre (or its hub) on one of the axles at forward positions `axles`."""
    ar = abs(r)
    if not WHEEL_INNER <= ar <= WHEEL_OUTER:
        return None
    for af in axles:
        d2 = (f - af) ** 2 + (z - WHEEL_Z) ** 2
        if d2 > WHEEL_RADIUS ** 2:
            continue
        if ar > WHEEL_OUTER - 0.02 and d2 <= 0.035 ** 2:
            return "hub"
        return "tyre"
    return None


def cab(f, r, z, front=0.50, back=0.22, colour="cab"):
    """The driver's cab: a block with a raked windscreen and side windows."""
    ar = abs(r)
    if not (back <= f <= front and ar <= 0.22 and 0.15 <= z <= 0.42):
        return None
    if z > 0.42 - max(0.0, f - (front - 0.08)) * 2.0:
        return None
    if z >= 0.30 and f >= front - 0.10:
        return "glass"
    if z >= 0.31 and ar >= 0.20 and back + 0.06 <= f <= front - 0.12:
        return "glass"
    if z <= 0.20:
        return "cab_dark" if colour == "cab" else "olive_dark"
    return colour


def chassis(f, r, z, rear=-0.52, front=0.52):
    if rear <= f <= front and abs(r) <= 0.19 and 0.09 <= z < 0.15:
        return "chassis"
    return None


def first(*parts):
    for part in parts:
        if part is not None:
            return part
    return None


# --- the three vehicles ----------------------------------------------------------------

def cargo_truck(f, r, z):
    container = None
    if -0.54 <= f <= 0.17 and abs(r) <= 0.23 and 0.15 <= z <= 0.44:
        container = "rib" if int((f + 0.54) / 0.06) % 3 == 0 else "container"
    return first(container, cab(f, r, z), chassis(f, r, z), wheel(f, r, z, (0.38, -0.22, -0.40)))


def liquid_cargo_truck(f, r, z):
    tank = None
    if -0.54 <= f <= 0.15:
        # A cylinder along the truck, rounded at both ends.
        end = max(0.0, abs(f + 0.195) - 0.30)
        if r * r + (z - 0.29) ** 2 + end * end <= 0.15 ** 2:
            tank = "band" if abs(f + 0.195) < 0.025 or abs(f + 0.195 - 0.22) < 0.02 \
                or abs(f + 0.195 + 0.22) < 0.02 else "tank"
    cradle = None
    if -0.50 <= f <= 0.12 and abs(r) <= 0.12 and 0.15 <= z <= 0.18:
        cradle = "chassis"
    return first(tank, cab(f, r, z), cradle, chassis(f, r, z),
                 wheel(f, r, z, (0.38, -0.22, -0.40)))


def mobile_artillery(f, r, z):
    ar = abs(r)
    # The howitzer in travel position: a long barrel over the cab, a muzzle brake.
    bz = 0.47
    if -0.20 <= f <= 0.78 and r * r + (z - bz) ** 2 <= 0.026 ** 2:
        return "barrel"
    if 0.72 <= f <= 0.80 and r * r + (z - bz) ** 2 <= 0.038 ** 2:
        return "barrel"
    # Gun house on the rear deck, the barrel's cradle on top of it.
    if -0.44 <= f <= -0.04 and ar <= 0.18 and 0.18 <= z <= 0.40:
        if z > 0.40 - max(0.0, -f - 0.34) * 1.5:
            return None
        return "olive"
    if -0.24 <= f <= -0.08 and ar <= 0.06 and 0.40 <= z <= 0.47:
        return "olive_dark"
    # Spades folded up at the rear.
    if -0.60 <= f <= -0.52 and 0.08 <= ar <= 0.18 and 0.12 <= z <= 0.26:
        return "olive_dark"
    deck = None
    if -0.54 <= f <= 0.20 and ar <= 0.23 and 0.15 <= z <= 0.18:
        deck = "olive_dark"
    return first(cab(f, r, z, colour="olive"), deck, chassis(f, r, z, -0.54),
                 wheel(f, r, z, (0.38, 0.12, -0.22, -0.42)))


VEHICLES = {
    "cargo_truck": (cargo_truck, (0.38, -0.22, -0.40)),
    "liquid_cargo_truck": (liquid_cargo_truck, (0.38, -0.22, -0.40)),
    "mobile_artillery": (mobile_artillery, (0.38, 0.12, -0.22, -0.42)),
}

BASE = {
    "cab": CAB, "cab_dark": CAB_DARK, "chassis": CHASSIS, "hub": HUB, "glass": GLASS,
    "container": CONTAINER, "rib": CONTAINER_RIB, "tank": TANK, "band": TANK_BAND,
    "olive": OLIVE, "olive_dark": OLIVE_DARK, "barrel": BARREL,
}


# --- drawing ---------------------------------------------------------------------------

def colour(voxel, axles, phase):
    f, _, z, kind, _ = voxel
    if kind != "tyre":
        return BASE[kind]
    # The lugs round the tyre turn with the drive phase (rolling forward).
    axle = min(axles, key=lambda af: abs(f - af))
    angle = math.atan2(z - WHEEL_Z, f - axle) / (2 * math.pi) + phase / LUGS
    return TYRE_LUG if (angle * LUGS) % 1.0 < 0.35 else TYRE


def render(shown, voxels, axles, phase):
    image = blank(*FRAME)
    for (px, py), (index, lit) in shown.items():
        image[py][px] = (*shade(colour(voxels[index], axles, phase), lit), 255)
    return outlined(image)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join("resource", "sprite", "units")
    os.makedirs(out, exist_ok=True)
    for name, (fill, axles) in VEHICLES.items():
        voxels = voxelize(fill, BOUNDS, SCALE)
        # The windows glow like the tank's sight (project() lights "sight" brighter).
        voxels = [(f, r, z, "sight" if kind == "glass" else kind, n) for f, r, z, kind, n in voxels]
        BASE["sight"] = GLASS
        frames = []
        for row in range(FACINGS):
            shown = project(row * 360.0 / FACINGS, voxels, SCALE, FRAME, FRAME_ANCHOR)
            frames.append(render(shown, voxels, axles, 0.0))
            for frame in range(DRIVE_FRAMES):
                frames.append(render(shown, voxels, axles, frame / DRIVE_FRAMES))
        write_sprite(out, name, frames, COLUMNS, anchor=FRAME_ANCHOR,
                     clips={"idle": (0, 1, 0, True), "drive": (1, DRIVE_FRAMES, DRIVE_FPS, True)})
        print(f"wrote {name} ({len(voxels)} surface voxels, {FACINGS} facings) to {out}")


if __name__ == "__main__":
    main()
