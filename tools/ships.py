#!/usr/bin/env python3
# =============================================================================
# File:    tools/ships.py
# Purpose: Generates the craft that fly to the tower: the trading ship that docks
#          beside each nation's platform, and the hoverbike each raider rides to
#          and from a breach in the outer walls.
#
#          Each is one model of boxes on the pixel grid of the blocks (64 pixels to
#          a cell), built and laid out as tools/head_items.py builds what is worn,
#          and its own texture, painted for it: hull plating with its seams and
#          rivets, glass, engines and their glow, stripes. Faces of one material
#          looking one way share a swatch of the texture, one texel to a pixel of
#          surface, which is what the renderer and tests/test_presentation.c expect.
#
#          The trading ship is long along Y, its nose at +Y, the way it flies, and
#          has its doorway in the side at -X, which faces the platform: a hold two
#          cells wide and two high opens on to a deck one cell above its bottom,
#          down the middle of which its trader walks out. The hoverbike faces +X:
#          a small enclosed craft, shut all round, its raider riding inside out of
#          sight.
#
# Usage:   python3 tools/ships.py
#          Run from the repository root. Writes assets/model/ship.obj,
#          assets/textures/ship/ship.png, assets/model/hoverbike.obj and
#          assets/textures/hoverbike/hoverbike.png.
# =============================================================================

import os
import struct
import sys
import zlib

# The tool reads tools/head_items.py as a module, and leaves no cache behind for it.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import head_items  # noqa: E402

# A cell of the world, in pixels.
CELL = 64
# Longest side of a tile of a face, in pixels: four cells.
TILE = 256


def cells(value):
    """A length in cells, as pixels."""
    return int(round(value * CELL))


def box(x0, x1, y0, y1, z0, z1, material):
    """A box given in cells, as head_items.py takes it: in pixels."""
    return (cells(x0), cells(x1), cells(y0), cells(y1), cells(z0), cells(z1), material)


# The trading ship, in cells. The hold, x -4 to 2, y -1 to 1, z 1 to 3, is left open,
# and the deck under it is the top of the lower hull, at z 1.
SHIP = [
    # Skids under the lower hull, the lowest of the ship.
    box(-3.0, -2.5, -4.5, 4.0, 0.0, 0.25, "skid"),
    box(3.5, 4.0, -4.5, 4.0, 0.0, 0.25, "skid"),
    # The lower hull, whose top is the deck.
    box(-3.5, 4.5, -5.5, 5.0, 0.25, 1.0, "hull_dark"),
    # The upper hull around the hold: before it, behind it, beyond it and over it.
    box(-3.5, 4.5, 1.0, 5.0, 1.0, 3.5, "hull"),
    box(-3.5, 4.5, -5.5, -1.0, 1.0, 3.5, "hull"),
    box(2.0, 4.5, -1.0, 1.0, 1.0, 3.5, "hull"),
    box(-3.5, 2.0, -1.0, 1.0, 3.0, 3.5, "hull"),
    # The upper deck, set in from the hull's edges, and the spine along it.
    box(-3.0, 4.0, -5.0, 4.5, 3.5, 4.0, "hull"),
    box(-1.5, 2.5, -4.5, 2.0, 4.0, 4.5, "hull_dark"),
    # The step down from the doorway on to the platform.
    box(-4.0, -3.5, -1.0, 1.0, 0.75, 1.0, "hull_dark"),
    # Sponsons along both sides, clear of the doorway.
    box(-4.0, -3.5, 1.5, 4.0, 0.75, 2.0, "hull_dark"),
    box(-4.0, -3.5, -4.5, -1.5, 0.75, 2.0, "hull_dark"),
    box(4.5, 5.0, -4.5, 3.5, 0.75, 2.25, "hull_dark"),
    # The nose, stepping in towards its tip, its top stepping down to it.
    box(-3.0, 4.0, 5.0, 6.0, 0.5, 3.0, "hull"),
    box(-2.0, 3.0, 6.0, 6.75, 1.0, 2.5, "hull"),
    box(-1.0, 2.0, 6.75, 7.25, 1.25, 2.0, "hull_dark"),
    # The bridge on the spine, forward, and the band of its windows.
    box(-1.75, 2.75, 2.0, 4.0, 4.0, 5.0, "hull"),
    box(-1.5, 2.5, 4.0, 4.0625, 4.25, 4.75, "glass"),
    box(-1.8125, -1.75, 2.25, 3.75, 4.25, 4.75, "glass"),
    box(2.75, 2.8125, 2.25, 3.75, 4.25, 4.75, "glass"),
    # The mast on the bridge.
    box(0.4375, 0.5625, 2.75, 2.875, 5.0, 6.0, "metal"),
    # The fin on the back of the spine.
    box(0.25, 0.75, -5.5, -3.5, 4.0, 5.5, "trim"),
    # The twin engines astern, and the glow of their exhausts.
    box(-3.25, -1.0, -7.0, -5.5, 0.75, 3.0, "engine"),
    box(2.0, 4.25, -7.0, -5.5, 0.75, 3.0, "engine"),
    box(-3.0, -1.25, -7.0625, -7.0, 1.0, 2.75, "glow"),
    box(2.25, 4.0, -7.0625, -7.0, 1.0, 2.75, "glow"),
    # A stripe down each side, broken by the doorway, and the lamp over it.
    box(-3.5625, -3.5, -5.0, -1.0, 2.5, 2.75, "stripe"),
    box(-3.5625, -3.5, 1.0, 4.5, 2.5, 2.75, "stripe"),
    box(4.5, 4.5625, -5.0, 4.5, 2.5, 2.75, "stripe"),
    box(-3.5625, -3.5, -0.25, 0.25, 3.125, 3.25, "lamp"),
]

SHIP_COLORS = {
    "hull": (146, 154, 166),
    "hull_dark": (86, 92, 104),
    "skid": (52, 52, 58),
    "glass": (64, 132, 178),
    "trim": (176, 116, 44),
    "stripe": (192, 136, 46),
    "engine": (62, 64, 72),
    "glow": (255, 168, 72),
    "lamp": (240, 230, 170),
    "metal": (120, 122, 126),
}

# The hoverbike, in pixels: a small enclosed craft its raider rides inside, a hull
# on a skirt of hover plates, under a long canopy, with a stepped nose and its lamp,
# an engine pod down each side and a fin at the tail.
HOVERBIKE = [
    # The hover plates under the hull, and the glow under them, the lowest of it.
    (-56, 56, -24, 24, 0, 4, "glow"),
    (-64, 64, -32, 32, 4, 16, "pod"),
    # The hull, and the canopy over the cabin with its frame.
    (-80, 80, -40, 40, 16, 80, "body"),
    (-16, 72, -32, 32, 80, 104, "canopy"),
    (-24, -16, -32, 32, 80, 108, "metal"),
    (-24, 72, -4, 4, 104, 108, "metal"),
    # The nose, stepping in towards its tip, and the headlamp on it.
    (80, 112, -32, 32, 24, 72, "body"),
    (112, 128, -20, 20, 32, 64, "body"),
    (128, 130, -8, 8, 40, 56, "lamp"),
    # The tail, the fin over it, and its glow.
    (-96, -80, -32, 32, 24, 76, "body"),
    (-96, -64, -4, 4, 80, 120, "metal"),
    (-98, -96, -20, 20, 36, 64, "glow"),
    # An engine pod down each side, and the glow at the back of each.
    (-88, 40, 40, 56, 24, 56, "pod"),
    (-88, 40, -56, -40, 24, 56, "pod"),
    (-90, -88, 42, 54, 28, 52, "glow"),
    (-90, -88, -54, -42, 28, 52, "glow"),
    # A stripe down each side, over the pods.
    (-80, 80, 40, 42, 64, 68, "stripe"),
    (-80, 80, -42, -40, 64, 68, "stripe"),
]

HOVERBIKE_COLORS = {
    "body": (150, 70, 46),
    "pod": (64, 62, 60),
    "metal": (120, 122, 126),
    "canopy": (54, 96, 120),
    "glow": (110, 210, 255),
    "lamp": (240, 230, 170),
    "stripe": (214, 180, 60),
}


def build(boxes):
    """Lays the faces out as tools/head_items.py does, against the boxes alone."""
    original = head_items.ACTOR
    head_items.ACTOR = []

    try:
        whole = [face for item in boxes for face in head_items.box_faces(item, boxes)]
    finally:
        head_items.ACTOR = original

    # A large face is cut into tiles of at most TILE pixels a side, which share the
    # swatch of their material: the plating carries on across them, and the texture
    # stays small.
    faces = []

    for direction, origin, a, b, length_a, length_b, material in whole:
        for start_a in range(0, length_a, TILE):
            for start_b in range(0, length_b, TILE):
                corner = list(origin)
                corner[a] += start_a
                corner[b] += start_b
                faces.append((direction, tuple(corner), a, b, min(TILE, length_a - start_a), min(TILE, length_b - start_b), material))

    swatches = {}

    for direction, _origin, _a, _b, length_a, length_b, material in faces:
        key = (material, direction)
        width, height = max(length_a, length_b), min(length_a, length_b)
        known = swatches.get(key, (0, 0))
        swatches[key] = (max(known[0], width), max(known[1], height))

    return faces, swatches


def pack(swatches, size):
    """Places swatches, {key: (width, height)}, in a texture, tallest first, each as
    low as it goes on the skyline of those placed before it, and leftmost."""
    # The skyline: the height of the texture filled so far, column by column.
    skyline = [0] * size
    placed = {}

    for key, (width, height) in sorted(swatches.items(), key=lambda item: (-item[1][1], -item[1][0], item[0])):
        best = None

        for x in range(0, size - width + 1):
            y = max(skyline[x:x + width])

            if y + height <= size and (best is None or y < best[1]):
                best = (x, y)

        if best is None:
            raise SystemExit("the swatches do not fit in a texture of %d" % size)

        x, y = best
        placed[key] = (x, y)

        for column in range(x, x + width):
            skyline[column] = y + height

    return placed


def paint(material, direction, u, v, width, height, seed, hoverbike):
    """The color of one texel of a swatch, at (u, v) from its corner: the material's
    own pattern, shaded for the way its faces look, with a little wobble."""
    colors = HOVERBIKE_COLORS if hoverbike else SHIP_COLORS
    base = colors[material]
    shade = head_items.SHADE[direction]
    wobble = head_items.noise(u, v, seed)
    light = 1.0

    if material in ("hull", "hull_dark", "body"):
        # Long plates laid in rows, each row's seams staggered from the last, with a
        # pair of bolts at the end of every plate and each plate a shade of its own.
        plate_height = 40 if material != "body" else 20
        plate_width = 152 if material != "body" else 48
        row = v // plate_height
        across = u + (row % 3) * (plate_width // 3)
        plate = across // plate_width
        on_seam = v % plate_height == 0 or across % plate_width == 0
        on_bolt = across % plate_width in (5, 6) and v % plate_height in (8, plate_height - 8)
        light = 0.80 if on_seam else 1.10 if on_bolt else 1.0
        light *= (0.95, 1.0, 1.03, 0.98, 1.01)[(plate * 7 + row * 3 + seed) % 5]
    elif material in ("glass", "canopy"):
        # Lighter towards the top of the pane, with a streak of reflection.
        light = 0.85 + 0.35 * (v / max(1, height - 1))

        if (u + v) % 24 < 3:
            light = 1.45
    elif material == "engine":
        # Ribs around the engine.
        light = 0.75 if v % 6 < 2 else 1.0
    elif material in ("glow", "lamp"):
        # Brightest in the middle.
        du = abs(u - (width - 1) / 2.0) / max(1.0, width / 2.0)
        dv = abs(v - (height - 1) / 2.0) / max(1.0, height / 2.0)
        light = 1.15 - 0.35 * max(du, dv)
        shade = 1.0
        wobble = 0
    elif material in ("stripe", "trim"):
        light = 0.9 if u % 32 < 2 else 1.0
    elif material in ("pod", "skid", "metal"):
        light = 0.85 if (u + v) % 16 == 0 else 1.0

    return tuple(max(0, min(255, round(c * shade * light) + wobble)) for c in base)


def write_obj(path, name, faces, placed, size):
    """Writes the model as tools/head_items.py writes one, for a texture of a size,
    with texture coordinates to ten places: a multiple of 1 / 1024 is exact in
    them, so every face keeps one texel to a pixel."""
    positions = []
    uvs = []
    normals = []
    triangles = []

    for direction, origin, a, b, length_a, length_b, material in faces:
        sx, sy = placed[(material, direction)]
        a_is_u = length_a >= length_b
        height = min(length_a, length_b)
        corners = [(0, 0), (length_a, 0), (length_a, length_b), (0, length_b)]
        first = len(positions)

        for step_a, step_b in corners:
            point = list(origin)
            point[a] += step_a
            point[b] += step_b
            positions.append(tuple(value / CELL for value in point))

            u, v = (step_a, step_b) if a_is_u else (step_b, step_a)
            # Texture rows run down from the top of the image; v runs up from its
            # bottom.
            uvs.append(((sx + u) / size, (size - (sy + height) + v) / size))
            normals.append(head_items.NORMAL[direction])

        triangles.append((first, first + 1, first + 2))
        triangles.append((first, first + 2, first + 3))

    with open(path, "w") as out:
        out.write("# Last Ditch model: %s, generated by tools/ships.py\n" % name)
        out.write("o %s\n" % name)

        for x, y, z in positions:
            out.write("v %.6f %.6f %.6f\n" % (x, y, z))

        for u, v in uvs:
            out.write("vt %.10f %.10f\n" % (u, v))

        for x, y, z in normals:
            out.write("vn %.6f %.6f %.6f\n" % (x, y, z))

        for triangle in triangles:
            out.write("f " + " ".join("%d/%d/%d" % (i + 1, i + 1, i + 1) for i in triangle) + "\n")


def write_png(path, swatches, placed, size, seed, hoverbike):
    pixels = [[(0, 0, 0, 255)] * size for _ in range(size)]

    for (material, direction), (width, height) in swatches.items():
        sx, sy = placed[(material, direction)]

        for v in range(height):
            for u in range(width):
                red, green, blue = paint(material, direction, u, v, width, height, seed, hoverbike)
                pixels[sy + v][sx + u] = (red, green, blue, 255)

    raw = b"".join(b"\x00" + bytes(channel for pixel in row for channel in pixel) for row in pixels)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    os.makedirs(os.path.dirname(path), exist_ok=True)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        out.write(chunk(b"IEND", b""))


def make(name, boxes, size, model_path, texture_path, seed):
    faces, swatches = build(boxes)
    placed = pack(swatches, size)
    write_obj(model_path, name, faces, placed, size)
    write_png(texture_path, swatches, placed, size, seed, name == "hoverbike")

    used = sum(width * height for width, height in swatches.values())
    print("%s: %d faces, %d of %d texels used" % (name, len(faces), used, size * size))


def main():
    # Keep in step with SHIP_TEXTURE_SIZE and HOVERBIKE_TEXTURE_SIZE in
    # src/app/data/constants.h.
    make("ship", SHIP, 1024, "assets/model/ship.obj", "assets/textures/ship/ship.png", 3)
    make("hoverbike", HOVERBIKE, 512, "assets/model/hoverbike.obj", "assets/textures/hoverbike/hoverbike.png", 5)


if __name__ == "__main__":
    main()
