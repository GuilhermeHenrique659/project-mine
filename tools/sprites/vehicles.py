"""Generates the vehicle sprites in resource/sprite/units/.

Run from the project root:  python tools/sprites/vehicles.py [output_dir]

battle_tank.png: one row per facing angle, FACINGS rows splitting the turn evenly from
North (screen up), clockwise: row i faces i * 360 / FACINGS degrees (10 degrees apart), the
angle of world::Facing. Column 0 is parked, columns 1..DRIVE_FRAMES the drive cycle (the
tread links roll). Frame size, anchor and clips (idle, drive) go to battle_tank.sprite
(pixel.write_sprite).

The tank is a 3D solid in its own frame (forward / right / up, all in tiles), described as
shapes (rounded tracks, road wheels, a hull with sloped plates, a rounded turret, the
barrel...) and sampled into small voxels. Each surface voxel gets a normal from its empty
neighbours, so curved and sloped faces shade smoothly. For each facing the model is turned
in world space, projected like the game camera (a tile is a 64x32 diamond, one tile of
height is 38.4 px, like the game's cubes) and drawn with a depth buffer, so every angle is
consistent.
"""
import math
import os
import sys

from pixel import blank, shade, write_sprite

FRAME_W, FRAME_H = 96, 72
ANCHOR = (48, 46)            # the tank's centre on the ground point
FACINGS = 36                 # one row every 10 degrees
DRIVE_FRAMES = 4
DRIVE_FPS = 8
COLUMNS = 1 + DRIVE_FRAMES
TILE_W, TILE_H = 64, 32
RISE = 38.4                  # screen px per tile of height
STEP = 0.014                 # voxel size along the ground, in tiles
ZSTEP = 1.0 / RISE           # voxel height: one screen pixel
LINK = 0.07                  # tread link spacing, in tiles

# Olive drab with dark steel and a glowing sight, to match the cyberpunk-industrial kit.
HULL = (96, 110, 66)
HULL_DARK = (70, 80, 50)
TURRET = (106, 120, 72)
TREAD = (40, 40, 44)
TREAD_LINK = (78, 78, 84)
WHEEL = (64, 66, 70)
HUB = (120, 122, 110)
BARREL = (60, 64, 56)
SIGHT = (70, 245, 255)
HAZARD = (230, 180, 40)
EXHAUST = (50, 46, 44)
OUTLINE = (16, 16, 22)

# Light from above and the screen's top left (world -x, a little +y).
_L = (-0.45, 0.35, 1.0)
_LN = math.sqrt(sum(c * c for c in _L))
LIGHT = tuple(c / _LN for c in _L)


def world_forward(degrees):
    """The world direction (x, y) a facing angle looks along: screen angle -> world."""
    angle = math.radians(degrees)  # clockwise from North (screen up)
    sx, sy = math.sin(angle), -math.cos(angle)
    # Inverse of screen = ((x - y) * W/2, (x + y) * H/2).
    x = sx / TILE_W + sy / TILE_H
    y = sy / TILE_H - sx / TILE_W
    length = math.hypot(x, y)
    return x / length, y / length


# --- the solid ------------------------------------------------------------------------

def in_stadium(f, z, f_half, zc, radius):
    """Inside a track's side profile: a bar f_half long with round ends of `radius`."""
    if abs(z - zc) > radius:
        return False
    core = f_half - radius
    if abs(f) <= core:
        return True
    end = core if f > 0 else -core
    return (f - end) ** 2 + (z - zc) ** 2 <= radius * radius


def material(f, r, z):
    """What fills the point (f forward, r right, z up, in tiles), None when empty."""
    ar = abs(r)
    # Barrel, mantlet and muzzle brake, along the front.
    bz = 0.405
    if 0.12 <= f <= 0.66 and r * r + (z - bz) ** 2 <= 0.024 ** 2:
        return "barrel"
    if 0.62 <= f <= 0.70 and r * r + (z - bz) ** 2 <= 0.036 ** 2:
        return "barrel"
    if 0.08 <= f <= 0.16 and ar <= 0.075 and 0.35 <= z <= 0.46:
        return "turret_dark"
    # Turret: a rounded body narrowing towards the roof, a cupola and a sight.
    if 0.33 <= z <= 0.46:
        narrowing = 1.0 - (z - 0.33) * 1.6
        df, dr = (f + 0.06) / (0.21 * narrowing), r / (0.16 * narrowing)
        if df * df + dr * dr <= 1.0:
            if z >= 0.40 and 0.04 < f < 0.12 and -0.12 < r < -0.06:
                return "sight"
            return "turret"
    if 0.46 <= z <= 0.51 and (f + 0.13) ** 2 + (r - 0.07) ** 2 <= 0.05 ** 2:
        return "turret_dark"
    # Upper hull: wider than the gap between the tracks, front and rear plates sloped.
    if 0.22 <= z <= 0.33 and ar <= 0.30:
        top_front = 0.33 - max(0.0, f - 0.26) * 1.1
        top_rear = 0.33 - max(0.0, -f - 0.40) * 1.5
        if -0.47 <= f <= 0.50 and z <= min(top_front, top_rear):
            if z >= 0.31 and ar > 0.22:
                return "hazard" if int((f + 0.5) / 0.08) % 2 == 0 else "hull"
            return "hull"
    # Exhaust boxes on the rear deck.
    if -0.44 <= f <= -0.34 and 0.10 <= ar <= 0.20 and 0.33 <= z <= 0.37:
        return "exhaust"
    # Lower hull between the tracks, its glacis sloping down to the front.
    if ar <= 0.19 and 0.05 <= z <= 0.22 and -0.46 <= f <= 0.52 - (0.22 - z) * 0.6:
        return "hull_dark"
    # Tracks: rounded bars on each side, road wheels on their outer faces.
    if 0.19 <= ar <= 0.32 and in_stadium(f, z, 0.48, 0.105, 0.105):
        return "tread"
    if 0.32 < ar <= 0.345:
        for i in range(5):
            wf = -0.32 + i * 0.16
            d2 = (f - wf) ** 2 + (z - 0.105) ** 2
            if d2 <= 0.022 ** 2:
                return "hub"
            if d2 <= 0.065 ** 2:
                return "wheel"
    return None


def frange(a, b, step):
    n = max(1, int(round((b - a) / step)))
    return [a + (i + 0.5) * (b - a) / n for i in range(n)]


def voxelize(fill=material, bounds=((-0.52, 0.72), (-0.37, 0.37), (0.0, 0.54)), scale=1.0):
    """The surface voxels of the solid `fill` (f, r, z -> material or None) within `bounds`
    ((f range), (r range), (z range), in tiles): (f, r, z, material, normal) with normals in
    the vehicle's frame. Defaults to the tank. `scale` (the size project() will draw it at)
    makes the voxels that much finer, so the bigger drawing has no gaps."""
    (f0, f1), (r0, r1), (z0, z1) = bounds
    fs = frange(f0, f1, STEP / scale)
    rs = frange(r0, r1, STEP / scale)
    zs = frange(z0, z1, ZSTEP / scale)
    grid = [[[fill(f, r, z) for z in zs] for r in rs] for f in fs]
    nf, nr, nz = len(fs), len(rs), len(zs)

    def filled(i, j, k):
        return 0 <= i < nf and 0 <= j < nr and 0 <= k < nz and grid[i][j][k] is not None

    voxels = []
    for i in range(nf):
        for j in range(nr):
            for k in range(nz):
                kind = grid[i][j][k]
                if kind is None:
                    continue
                exposed = False
                normal = [0.0, 0.0, 0.0]
                # Empty neighbours in a 5x5x5 box push the normal away from them.
                for di in range(-2, 3):
                    for dj in range(-2, 3):
                        for dk in range(-2, 3):
                            if (di or dj or dk) and not filled(i + di, j + dj, k + dk):
                                normal[0] += di * STEP / scale
                                normal[1] += dj * STEP / scale
                                normal[2] += dk * ZSTEP / scale
                                if abs(di) + abs(dj) + abs(dk) == 1:
                                    exposed = True
                if not exposed:
                    continue
                length = math.sqrt(sum(c * c for c in normal)) or 1.0
                voxels.append((fs[i], rs[j], zs[k], kind, [c / length for c in normal]))
    return voxels


# --- drawing ---------------------------------------------------------------------------

BASE = {
    "hull": HULL, "hull_dark": HULL_DARK, "turret": TURRET, "turret_dark": HULL_DARK,
    "barrel": BARREL, "sight": SIGHT, "hazard": HAZARD, "exhaust": EXHAUST,
    "wheel": WHEEL, "hub": HUB,
}


def colour(kind, f, phase):
    if kind == "tread":
        link = (f + phase * LINK) / LINK
        return TREAD_LINK if (link % 1.0) < 0.35 else TREAD
    return BASE[kind]


def project(degrees, voxels, scale=1.0, frame=(FRAME_W, FRAME_H), anchor=ANCHOR):
    """Which voxel each pixel shows at this facing, and its light: {(px, py): (index, lit)}.
    `scale` draws the vehicle that many times bigger, in a `frame` (w, h) around `anchor`."""
    frame_w, frame_h = frame
    fx, fy = world_forward(degrees)
    rx, ry = -fy, fx  # right of forward in world space
    shown = {}
    depth = {}
    for index, (f, r, z, kind, (nf, nr, nz)) in enumerate(voxels):
        x, y = (f * fx + r * rx) * scale, (f * fy + r * ry) * scale
        z *= scale
        sx = anchor[0] + (x - y) * TILE_W / 2
        sy = anchor[1] + (x + y) * TILE_H / 2 - z * RISE
        d = (x + y) * TILE_H / 2 + z * RISE  # towards the viewer and up = in front
        wx, wy = nf * fx + nr * rx, nf * fy + nr * ry
        lambert = max(0.0, wx * LIGHT[0] + wy * LIGHT[1] + nz * LIGHT[2])
        lit = 2.0 if kind == "sight" else 0.5 + 0.7 * lambert
        for px in (int(sx), int(sx) + 1):
            for py in (int(sy), int(sy) + 1):
                if 0 <= px < frame_w and 0 <= py < frame_h and d > depth.get((px, py), -1e9):
                    depth[(px, py)] = d
                    shown[(px, py)] = (index, lit)
    return shown


def render(shown, voxels, phase):
    image = blank(FRAME_W, FRAME_H)
    for (px, py), (index, lit) in shown.items():
        f, _, _, kind, _ = voxels[index]
        image[py][px] = (*shade(colour(kind, f, phase), lit), 255)
    return outlined(image)


def outlined(image):
    """A one-pixel dark outline around the silhouette, so it reads on any ground."""
    out = [row[:] for row in image]
    frame_h, frame_w = len(image), len(image[0])
    for y in range(frame_h):
        for x in range(frame_w):
            if image[y][x][3]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < frame_w and 0 <= ny < frame_h and image[ny][nx][3]:
                    out[y][x] = (*OUTLINE, 255)
                    break
    return out


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join("resource", "sprite", "units")
    os.makedirs(out, exist_ok=True)
    voxels = voxelize()
    frames = []
    for row in range(FACINGS):
        shown = project(row * 360.0 / FACINGS, voxels)
        frames.append(render(shown, voxels, 0.0))
        for frame in range(DRIVE_FRAMES):
            frames.append(render(shown, voxels, frame / DRIVE_FRAMES))
    write_sprite(out, "battle_tank", frames, COLUMNS, anchor=ANCHOR,
                 clips={"idle": (0, 1, 0, True), "drive": (1, DRIVE_FRAMES, DRIVE_FPS, True)})
    print(f"wrote battle_tank ({len(voxels)} surface voxels, {FACINGS} facings) to {out}")


if __name__ == "__main__":
    main()
