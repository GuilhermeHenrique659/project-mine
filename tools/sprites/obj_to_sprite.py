"""Renders Wavefront .obj models into a sprite sheet for the game (stdlib only).

Run from the project root:

  python tools/sprites/obj_to_sprite.py <name> <frame.obj>... [options]

Each .obj is one animation frame (a column); the model is turned to --facings angles (a
row each, row i faces i * 360 / facings degrees clockwise from North / screen up, like
world::Facing; use 8 for world::Direction order). Every frame is projected like the game
camera (a tile is a 64x32 diamond, one tile of height is 38.4 px) with a depth buffer and
Lambert light from the top left, then written with pixel.write_sprite as
<out>/<name>_sheet.png + <name>.sprite.

The model: units are tiles after --scale (or --fit). It is centred on the ground: the
middle of its footprint (or of the --center-on groups) becomes the sprite's anchor and its
lowest point touches the ground (--no-center keeps the file's origin). Default axes are
Blender's .obj export: +Y up, -Z forward; change them with --up / --forward.

Colours, by priority: per-vertex colours ("v x y z r g b"); the material's texture (map_Kd
in the .mtl, or, with --texture-dir, a file named after the material: "8430f8ee_dds" ->
8430f8ee.dds), sampled with the face's UVs; the material's Kd. A material with Ke is drawn
unlit (lights, glowing sights). Normals from "vn" shade smoothly; faces without them are
flat-shaded. Textures: .dds (DXT1/3/5, uncompressed) and PNGs written by pixel.write_png.

Options:
  --out DIR           output directory (default resource/sprite/units)
  --facings N         rows, 1 to 359 (default 8); row i faces i * 360 / N degrees
  --scale S           tiles per model unit (default 1)
  --fit T             scale so the model's longest ground extent is T tiles (overrides --scale)
  --up AXIS           model up axis: x, y, z, -x, -y, -z (default y)
  --forward AXIS      model forward axis (default -z)
  --groups A,B        only draw faces of these "g" / "o" groups (default: all)
  --center-on A,B     centre the anchor on these groups' footprint (default: the whole model)
  --no-center         keep the model's own origin as the anchor
  --texture-dir DIR   where to look for textures named after materials
  --frame WxH         frame size in px (default: fitted to every facing + 2 px)
  --supersample K     render K times larger and average down: smoother edges (default 2)
  --brightness B      multiply every colour (default 1); textures are often dark
  --no-outline        skip the 1 px dark outline around the silhouette
  --fps F             fps of the "anim" clip when there are several frames (default 8)
  --clip NAME=A,N,F   extra clip: N frames from column A at F fps, looping; repeatable
                      (e.g. --clip drive=0,1,0 for a model with no drive animation)
  --jobs J            parallel processes (default: all cores)
"""
import argparse
import math
import multiprocessing
import os

from dds import read_dds
from pixel import blank, read_png, write_sprite

TILE_W, TILE_H = 64, 32
RISE = 38.4                      # screen px per tile of height
OUTLINE = (16, 16, 22)
DEFAULT_COLOUR = (180, 180, 180)
_L = (-0.45, 0.35, 1.0)          # light from above and the screen's top left (as vehicles.py)
_LN = math.sqrt(sum(c * c for c in _L))
LIGHT = tuple(c / _LN for c in _L)
AXES = {"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}


# --- maths -----------------------------------------------------------------------------

def axis(name):
    sign = -1.0 if name.startswith("-") else 1.0
    return tuple(sign * c for c in AXES[name.lstrip("+-")])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def normalized(v):
    length = math.sqrt(dot(v, v)) or 1.0
    return tuple(c / length for c in v)


# --- loading ---------------------------------------------------------------------------

class Material:
    def __init__(self, colour=DEFAULT_COLOUR, emissive=False, texture=None):
        self.colour, self.emissive, self.texture = colour, emissive, texture


def load_texture(path):
    """(width, height, flat pixel list) or None when the file can't be read."""
    try:
        if path.lower().endswith(".dds"):
            return read_dds(path)
        image = read_png(path)
        return len(image[0]), len(image), [p for row in image for p in row]
    except (OSError, ValueError) as error:
        print(f"warning: texture {path}: {error}")
        return None


def guess_texture(name, texture_dir):
    """A texture file named after the material: "8430f8ee_dds" -> 8430f8ee.dds."""
    if not texture_dir:
        return None
    stem, _, ext = name.rpartition("_")
    candidates = [f"{stem}.{ext}"] if stem else []
    candidates += [f"{name}.dds", f"{name}.png"]
    for candidate in candidates:
        path = os.path.join(texture_dir, candidate)
        if os.path.exists(path):
            return path
    return None


def load_mtl(path):
    """{material: Material} from a .mtl file (texture paths, not yet loaded)."""
    materials, current = {}, None
    with open(path, encoding="utf-8", errors="replace") as file:
        for line in file:
            parts = line.split()
            if not parts:
                continue
            if parts[0] == "newmtl":
                current = Material()
                materials[" ".join(parts[1:])] = current
            elif current and parts[0] == "Kd":
                current.colour = tuple(int(max(0.0, min(1.0, float(v))) * 255)
                                       for v in parts[1:4])
            elif current and parts[0] == "Ke" and any(float(v) > 0 for v in parts[1:4]):
                current.emissive = True
            elif current and parts[0] == "map_Kd":
                current.texture = os.path.join(os.path.dirname(path), parts[-1])
    return materials


def load_obj(path, forward, up, groups, texture_dir):
    """(triangles, textures): triangles in the model frame (f forward, r right, z up) as
    (group, [corner] * 3) with corner = (position, normal|None, uv|None, colour, emissive,
    texture path|None); textures maps each used path to its pixels."""
    right = cross(forward, up)
    to_frame = lambda v: (dot(v, forward), dot(v, right), dot(v, up))
    positions, colours, normals, uvs = [], [], [], []
    materials, textures = {}, {}
    current, group = Material(), ""
    triangles = []

    def index(token, size):
        i = int(token)
        return i - 1 if i > 0 else size + i

    with open(path, encoding="utf-8", errors="replace") as file:
        for line in file:
            parts = line.split()
            if not parts:
                continue
            kind = parts[0]
            if kind == "v":
                positions.append(to_frame(tuple(float(v) for v in parts[1:4])))
                colours.append(tuple(int(float(v) * 255) for v in parts[4:7])
                               if len(parts) >= 7 else None)
            elif kind == "vn":
                normals.append(normalized(to_frame(tuple(float(v) for v in parts[1:4]))))
            elif kind == "vt":
                uvs.append((float(parts[1]), float(parts[2]) if len(parts) > 2 else 0.0))
            elif kind in ("g", "o"):
                group = " ".join(parts[1:])
            elif kind == "mtllib":
                mtl = os.path.join(os.path.dirname(path), " ".join(parts[1:]))
                if os.path.exists(mtl):
                    materials.update(load_mtl(mtl))
            elif kind == "usemtl":
                name = " ".join(parts[1:])
                current = materials.get(name) or Material(texture=guess_texture(name, texture_dir))
                materials[name] = current
            elif kind == "f":
                if groups and group not in groups:
                    continue
                if current.texture and current.texture not in textures:
                    textures[current.texture] = load_texture(current.texture)
                texture = current.texture if textures.get(current.texture) else None
                corners = []
                for token in parts[1:]:
                    refs = token.split("/")
                    vi = index(refs[0], len(positions))
                    uv = uvs[index(refs[1], len(uvs))] if len(refs) > 1 and refs[1] else None
                    normal = (normals[index(refs[2], len(normals))]
                              if len(refs) > 2 and refs[2] else None)
                    colour = colours[vi] or current.colour
                    corners.append((positions[vi], normal, uv, colour, current.emissive,
                                    None if colours[vi] or uv is None else texture))
                for i in range(1, len(corners) - 1):  # fan-triangulate polygons
                    triangles.append((group, [corners[0], corners[i], corners[i + 1]]))
    return triangles, {k: v for k, v in textures.items() if v}


def transformed(triangles, offset, factor):
    def move(p):
        return tuple((p[i] - offset[i]) * factor for i in range(3))
    return [[(move(p), n, uv, c, e, t) for p, n, uv, c, e, t in tri] for _, tri in triangles]


def footprint(triangles, groups=None):
    """(min, max) corners of the bounding box of the given groups (all when None)."""
    points = [c[0] for g, tri in triangles if not groups or g in groups for c in tri]
    if not points:
        points = [c[0] for _, tri in triangles for c in tri]
    return ([min(p[i] for p in points) for i in range(3)],
            [max(p[i] for p in points) for i in range(3)])


# --- projection ------------------------------------------------------------------------

def world_forward(degrees):
    """The world direction (x, y) a facing angle looks along: screen angle -> world."""
    angle = math.radians(degrees)
    sx, sy = math.sin(angle), -math.cos(angle)
    x = sx / TILE_W + sy / TILE_H
    y = sy / TILE_H - sx / TILE_W
    length = math.hypot(x, y)
    return x / length, y / length


def projector(degrees):
    """Maps a model-frame point to (screen x, screen y, depth) relative to the anchor, and a
    model-frame normal to world space. Larger depth is nearer the viewer."""
    fx, fy = world_forward(degrees)
    rx, ry = -fy, fx

    def point(p):
        f, r, z = p
        x, y = f * fx + r * rx, f * fy + r * ry
        return ((x - y) * TILE_W / 2, (x + y) * TILE_H / 2 - z * RISE,
                (x + y) * TILE_H / 2 + z * RISE)

    def normal(n):
        f, r, z = n
        return (f * fx + r * rx, f * fy + r * ry, z)

    return point, normal


def bounds(triangles, facings):
    """Screen extent (min x, min y, max x, max y) over every facing, anchor at 0, 0."""
    points = {c[0] for tri in triangles for c in tri}
    xs, ys = [], []
    for row in range(facings):
        point, _ = projector(row * 360.0 / facings)
        for p in points:
            sx, sy, _ = point(p)
            xs.append(sx)
            ys.append(sy)
    return min(xs), min(ys), max(xs), max(ys)


# --- rasterising -----------------------------------------------------------------------

def light(emissive, normal):
    if emissive:
        return 1.0
    return 0.5 + 0.7 * max(0.0, dot(normal, LIGHT))


def render(triangles, textures, degrees, size, anchor, k, brightness):
    """One frame, rasterised K times larger then box-filtered down."""
    width, height = size[0] * k, size[1] * k
    ax, ay = anchor[0] * k, anchor[1] * k
    point, to_world = projector(degrees)
    depth = [[-1e18] * width for _ in range(height)]
    colour = [[None] * width for _ in range(height)]
    for tri in triangles:
        (x0, y0, d0), (x1, y1, d1), (x2, y2, d2) = [
            (ax + x * k, ay + y * k, d) for x, y, d in (point(c[0]) for c in tri)]
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(area) < 1e-9:
            continue
        left, right = max(0, int(min(x0, x1, x2))), min(width - 1, int(max(x0, x1, x2)) + 1)
        top, bottom = max(0, int(min(y0, y1, y2))), min(height - 1, int(max(y0, y1, y2)) + 1)
        if left > right or top > bottom:
            continue
        p0, p1, p2 = (c[0] for c in tri)
        face = normalized(to_world(cross(tuple(b - a for a, b in zip(p0, p1)),
                                         tuple(b - a for a, b in zip(p0, p2)))))
        # Facing away from the camera (which looks along -x, -y, down): use the other side,
        # so models with flipped winding still light correctly.
        if dot(face, (1.0, 1.0, 1.2)) < 0:
            face = tuple(-c for c in face)
        lights = []
        for _, n, _, _, emissive, _ in tri:
            if n is None:
                lights.append(light(emissive, face))
                continue
            w = normalized(to_world(n))
            lights.append(light(emissive, w if dot(w, face) >= 0 else tuple(-c for c in w)))
        lights = [l * brightness for l in lights]
        texture = textures.get(tri[0][5])
        if texture:
            tw, th, texels = texture
            (u0, v0), (u1, v1), (u2, v2) = (c[2] for c in tri)
        else:
            colours = [c[3] for c in tri]
        for py in range(top, bottom + 1):
            cy = py + 0.5
            for px in range(left, right + 1):
                cx = px + 0.5
                w0 = ((x1 - cx) * (y2 - cy) - (x2 - cx) * (y1 - cy)) / area
                w1 = ((x2 - cx) * (y0 - cy) - (x0 - cx) * (y2 - cy)) / area
                w2 = 1.0 - w0 - w1
                if w0 < 0 or w1 < 0 or w2 < 0:
                    continue
                d = w0 * d0 + w1 * d1 + w2 * d2
                if d <= depth[py][px]:
                    continue
                lit = w0 * lights[0] + w1 * lights[1] + w2 * lights[2]
                if texture:
                    u = (w0 * u0 + w1 * u1 + w2 * u2) % 1.0
                    v = (w0 * v0 + w1 * v1 + w2 * v2) % 1.0
                    texel = texels[min(th - 1, int((1.0 - v) * th)) * tw
                                   + min(tw - 1, int(u * tw))]
                    if texel[3] < 128:  # cut-out (alpha-tested) texels
                        continue
                    base = texel
                else:
                    base = tuple(w0 * a + w1 * b + w2 * c for a, b, c in zip(*colours))
                depth[py][px] = d
                colour[py][px] = (min(255, int(base[0] * lit)), min(255, int(base[1] * lit)),
                                  min(255, int(base[2] * lit)))
    return downsample(colour, size, k)


def downsample(colour, size, k):
    image = blank(*size)
    for y in range(size[1]):
        for x in range(size[0]):
            samples = [colour[y * k + j][x * k + i] for j in range(k) for i in range(k)]
            filled = [s for s in samples if s is not None]
            if len(filled) * 2 < len(samples):  # keep pixel-art edges hard: majority wins
                continue
            image[y][x] = (*(sum(s[c] for s in filled) // len(filled) for c in range(3)), 255)
    return image


def outlined(image):
    """A one-pixel dark outline around the silhouette, so it reads on any ground."""
    height, width = len(image), len(image[0])
    out = [row[:] for row in image]
    for y in range(height):
        for x in range(width):
            if image[y][x][3]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < width and 0 <= ny < height and image[ny][nx][3]:
                    out[y][x] = (*OUTLINE, 255)
                    break
    return out


# --- parallel rendering ----------------------------------------------------------------

_JOB = {}


def _init(job):
    _JOB.update(job)


def _render_row(row):
    job = _JOB
    degrees = row * 360.0 / job["facings"]
    frames = []
    for model in job["models"]:
        frame = render(model, job["textures"], degrees, job["size"], job["anchor"],
                       job["k"], job["brightness"])
        frames.append(frame if job["no_outline"] else outlined(frame))
    return frames


# --- main ------------------------------------------------------------------------------

def split(value):
    return set(v.strip() for v in value.split(",") if v.strip()) if value else None


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("name")
    parser.add_argument("objs", nargs="+")
    parser.add_argument("--out", default=os.path.join("resource", "sprite", "units"))
    parser.add_argument("--facings", type=int, default=8)
    parser.add_argument("--scale", type=float, default=1.0)
    parser.add_argument("--fit", type=float)
    parser.add_argument("--up", default="y")
    parser.add_argument("--forward", default="-z")
    parser.add_argument("--groups")
    parser.add_argument("--center-on")
    parser.add_argument("--no-center", action="store_true")
    parser.add_argument("--texture-dir")
    parser.add_argument("--frame")
    parser.add_argument("--supersample", type=int, default=2)
    parser.add_argument("--brightness", type=float, default=1.0)
    parser.add_argument("--no-outline", action="store_true")
    parser.add_argument("--fps", type=float, default=8)
    parser.add_argument("--clip", action="append", default=[])
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    args = parser.parse_args()

    if not 1 <= args.facings < 360:
        parser.error("--facings must be between 1 and 359")
    forward, up = axis(args.forward), axis(args.up)
    if dot(forward, up) != 0:
        parser.error("--forward and --up must be different axes")
    loaded = [load_obj(path, forward, up, split(args.groups), args.texture_dir)
              for path in args.objs]
    if not all(triangles for triangles, _ in loaded):
        parser.error("a model has no faces (check --groups)")
    textures = {}
    for _, found in loaded:
        textures.update(found)

    # Placement from the first frame, so every frame shares one anchor.
    low, high = footprint(loaded[0][0])
    offset = (0.0, 0.0, 0.0)
    if not args.no_center:
        c_low, c_high = footprint(loaded[0][0], split(args.center_on))
        offset = ((c_low[0] + c_high[0]) / 2, (c_low[1] + c_high[1]) / 2, low[2])
    extent = max(high[0] - low[0], high[1] - low[1]) or 1.0
    factor = args.fit / extent if args.fit else args.scale
    models = [transformed(triangles, offset, factor) for triangles, _ in loaded]

    margin = 2  # room for the outline
    boxes = [bounds(m, args.facings) for m in models]
    min_x, min_y = min(b[0] for b in boxes), min(b[1] for b in boxes)
    max_x, max_y = max(b[2] for b in boxes), max(b[3] for b in boxes)
    if args.frame:
        size = tuple(int(v) for v in args.frame.lower().split("x"))
        anchor = (size[0] // 2, int(size[1] - max_y - margin))
    else:
        reach = max(-min_x, max_x)  # symmetric, so the anchor sits mid-frame
        size = (int(math.ceil(2 * reach)) + 2 * margin, int(math.ceil(max_y - min_y)) + 2 * margin)
        anchor = (size[0] // 2, int(math.ceil(-min_y)) + margin)

    job = {"models": models, "textures": textures, "facings": args.facings, "size": size,
           "anchor": anchor, "k": max(1, args.supersample), "brightness": args.brightness,
           "no_outline": args.no_outline}
    rows = range(args.facings)
    if args.jobs > 1:
        with multiprocessing.Pool(args.jobs, _init, (job,)) as pool:
            rendered = pool.map(_render_row, rows)
    else:
        _init(job)
        rendered = [_render_row(row) for row in rows]
    frames = [frame for row in rendered for frame in row]

    clips = {"idle": (0, 1, 0, True)}
    if len(models) > 1:
        clips["anim"] = (0, len(models), args.fps, True)
    for spec in args.clip:
        name, _, values = spec.partition("=")
        try:
            first, count, fps = (float(v) for v in values.split(","))
        except ValueError:
            parser.error(f"--clip {spec}: expected NAME=first,count,fps")
        if not name or first < 0 or count < 1 or first + count > len(models):
            parser.error(f"--clip {spec}: frames outside the {len(models)} column(s)")
        clips[name] = (int(first), int(count), fps, True)
    os.makedirs(args.out, exist_ok=True)
    write_sprite(args.out, args.name, frames, len(models), anchor=anchor, clips=clips)
    print(f"wrote {args.name} ({len(models)} frame(s) x {args.facings} facings, "
          f"{size[0]}x{size[1]} px, anchor {anchor}, {len(textures)} texture(s)) to {args.out}")


if __name__ == "__main__":
    main()
