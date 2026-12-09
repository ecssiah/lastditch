#!/usr/bin/env python3
# =============================================================================
# File:    tools/head_items.py
# Purpose: Generates the models and textures of the items worn on the head: the
#          judge's crown and the hat of each agent class. Each item is a set of
#          boxes on the pixel grid of the blocks (64 pixels to a cell), standing on
#          the head slot, EQUIPMENT_SLOT_HEIGHT: the actor's brow, just above its
#          eyes. +X is the way the actor faces.
#
#          The model shader does no lighting, so the shading is painted in: every
#          face takes its material's color, lightest on top, darker on the sides
#          facing along Y than along X, and darkest underneath, as on the actor's
#          own texture. Faces of one material and direction share a swatch of the
#          texture, one texel to a pixel of surface, which is what the renderer and
#          tests/test_presentation.c expect.
#
#          Each item is also written as a voxel design, one voxel to a pixel, for
#          each nation: the template the tribe's crown and class hats start from,
#          which its player can redesign in the game (src/app/data/design.h).
#
# Usage:   python3 tools/head_items.py
#          Run from the repository root. Writes assets/model/<item>.obj,
#          assets/textures/item/<layer>.png and
#          assets/designs/<item>_<nation>.ldv.
# =============================================================================

import struct
import zlib

TEXTURE_SIZE = 128
PIXELS_PER_CELL = 64

# The actor, as seen from the head slot, in pixels: a body 36 pixels across up to 9,
# 30 across up to 15 and 22 across up to 21. Every item encloses the part above the
# slot, and none of the faces it hides is drawn.
ACTOR = [
    (-18, 18, -18, 18, -200, 9, None),
    (-15, 15, -15, 15, 9, 15, None),
    (-11, 11, -11, 11, 15, 21, None),
]

# Color multipliers by the direction a face looks.
SHADE = {"+z": 1.25, "-z": 0.72, "+x": 1.00, "-x": 1.00, "+y": 0.88, "-y": 0.88}

NATIONS = {
    "bear": (60, 160, 96),
    "eagle": (64, 116, 204),
    "lion": (136, 82, 204),
    "wolf": (204, 64, 76),
}

GOLD = (198, 156, 54)


def square(half, z0, z1, material):
    """A box centered on the head, half pixels to each side."""
    return (-half, half, -half, half, z0, z1, material)


# Each item: its boxes, as (x0, x1, y0, y1, z0, z1, material) in pixels.
JUDGE_CROWN = [
    # The band around the brow, two pixels thick, hugging the head.
    (18, 20, -20, 20, 0, 6, "gold"),
    (-20, -18, -20, 20, 0, 6, "gold"),
    (-18, 18, 18, 20, 0, 6, "gold"),
    (-18, 18, -20, -18, 0, 6, "gold"),
    # Points: a broad one in front, one in the middle of each other side, a small
    # post at each corner.
    (18, 20, -3, 3, 6, 11, "gold"),
    (-20, -18, -2, 2, 6, 10, "gold"),
    (-2, 2, 18, 20, 6, 10, "gold"),
    (-2, 2, -20, -18, 6, 10, "gold"),
    (18, 20, 18, 20, 6, 9, "gold"),
    (18, 20, -20, -18, 6, 9, "gold"),
    (-20, -18, 18, 20, 6, 9, "gold"),
    (-20, -18, -20, -18, 6, 9, "gold"),
    # A stone of the nation's color on the front of the band.
    (20, 21, -2, 2, 1, 5, "gem"),
]

MILITARY_CAP = [
    # A flat-topped cap with a stiff band and a short peak in front.
    square(20, 0, 5, "band"),
    square(19, 5, 23, "cloth"),
    (20, 25, -14, 14, 0, 2, "peak"),
    (19, 20, -3, 3, 9, 15, "badge"),
]

MERCHANT_CAP = [
    # A soft cap: a fur band, a full crown that spills over it, a smaller top and a
    # button.
    square(20, 0, 4, "fur"),
    square(23, 4, 13, "cloth"),
    square(19, 13, 22, "cloth_top"),
    square(3, 22, 24, "button"),
]

HEAD_WRAP = [
    # Turns of cloth, alternating in shade, narrowing to a knot, with a pin in front.
    square(19, 0, 5, "linen"),
    square(20, 5, 10, "linen_dark"),
    square(18, 10, 15, "linen"),
    square(15, 15, 22, "linen_dark"),
    square(9, 22, 25, "linen"),
    (20, 21, -2, 2, 6, 9, "pin"),
]

ITEMS = {
    "military_cap": (MILITARY_CAP, {"band": (60, 66, 40), "cloth": (88, 98, 58), "peak": (42, 38, 32), "badge": (180, 144, 62)}),
    "merchant_cap": (MERCHANT_CAP, {"fur": (96, 68, 42), "cloth": (132, 36, 44), "cloth_top": (116, 32, 40), "button": GOLD}),
    "head_wrap": (HEAD_WRAP, {"linen": (216, 206, 180), "linen_dark": (188, 176, 148), "pin": (70, 82, 150)}),
    "judge_crown": (JUDGE_CROWN, None),
}

# The axes each face spans, (a, b), with a x b along its outward normal, so that
# corners taken in a, a + b, b order run counterclockwise seen from outside.
FACE_AXES = {
    "+x": (1, 2), "-x": (2, 1),
    "+y": (2, 0), "-y": (0, 2),
    "+z": (0, 1), "-z": (1, 0),
}

NORMAL = {
    "+x": (1, 0, 0), "-x": (-1, 0, 0),
    "+y": (0, 1, 0), "-y": (0, -1, 0),
    "+z": (0, 0, 1), "-z": (0, 0, -1),
}


def subtract(rect, cut):
    """The parts of a rectangle, (a0, a1, b0, b1), outside another: at most four."""
    a0, a1, b0, b1 = rect
    c0, c1, d0, d1 = cut

    if c0 >= a1 or c1 <= a0 or d0 >= b1 or d1 <= b0:
        return [rect]

    parts = []

    if d0 > b0:
        parts.append((a0, a1, b0, d0))

    if d1 < b1:
        parts.append((a0, a1, d1, b1))

    middle_b0, middle_b1 = max(b0, d0), min(b1, d1)

    if c0 > a0:
        parts.append((a0, c0, middle_b0, middle_b1))

    if c1 < a1:
        parts.append((c1, a1, middle_b0, middle_b1))

    return parts


def box_faces(box, solids):
    """The visible parts of the faces of a box: (direction, origin corner, extent
    along a and b, material). A part is hidden where a solid, another box or the
    actor, lies against the face from outside."""
    x0, x1, y0, y1, z0, z1, material = box
    low = (x0, y0, z0)
    high = (x1, y1, z1)
    faces = []

    for direction, (a, b) in FACE_AXES.items():
        axis = "xyz".index(direction[1])
        plane = high[axis] if direction[0] == "+" else low[axis]
        # The pixel just outside the face, along its normal.
        outside = plane if direction[0] == "+" else plane - 1
        parts = [(low[a], high[a], low[b], high[b])]

        for solid in solids:
            if solid is box:
                continue

            solid_low = (solid[0], solid[2], solid[4])
            solid_high = (solid[1], solid[3], solid[5])

            if solid_low[axis] <= outside < solid_high[axis]:
                cut = (solid_low[a], solid_high[a], solid_low[b], solid_high[b])
                parts = [piece for part in parts for piece in subtract(part, cut)]

        for a0, a1, b0, b1 in parts:
            origin = [0, 0, 0]
            origin[axis] = plane
            origin[a] = a0
            origin[b] = b0
            faces.append((direction, tuple(origin), a, b, a1 - a0, b1 - b0, material))

    return faces


def pack(swatches):
    """Places swatches, {key: (width, height)}, in the texture by shelves."""
    placed = {}
    x = 0
    y = 0
    shelf = 0

    for key, (width, height) in sorted(swatches.items(), key=lambda item: (-item[1][1], -item[1][0], item[0])):
        if x + width > TEXTURE_SIZE:
            x = 0
            y += shelf
            shelf = 0

        if y + height > TEXTURE_SIZE:
            raise SystemExit("the swatches do not fit in the texture")

        placed[key] = (x, y)
        x += width
        shelf = max(shelf, height)

    return placed


def build(boxes):
    """Lays the faces of the boxes out: their swatches and where each lies."""
    solids = list(boxes) + ACTOR
    faces = [face for box in boxes for face in box_faces(box, solids)]
    swatches = {}

    for direction, _origin, _a, _b, length_a, length_b, material in faces:
        key = (material, direction)
        width, height = max(length_a, length_b), min(length_a, length_b)
        known = swatches.get(key, (0, 0))
        swatches[key] = (max(known[0], width), max(known[1], height))

    return faces, swatches, pack(swatches)


def write_obj(path, name, faces, placed):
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
            positions.append(tuple(value / PIXELS_PER_CELL for value in point))

            u, v = (step_a, step_b) if a_is_u else (step_b, step_a)
            # Texture rows run down from the top of the image; v runs up from its
            # bottom.
            uvs.append(((sx + u) / TEXTURE_SIZE, (TEXTURE_SIZE - (sy + height) + v) / TEXTURE_SIZE))
            normals.append(NORMAL[direction])

        triangles.append((first, first + 1, first + 2))
        triangles.append((first, first + 2, first + 3))

    with open(path, "w") as out:
        out.write("# Last Ditch item model: %s, generated by tools/head_items.py\n" % name)
        out.write("o %s\n" % name)

        for x, y, z in positions:
            out.write("v %.6f %.6f %.6f\n" % (x, y, z))

        for u, v in uvs:
            out.write("vt %.6f %.6f\n" % (u, v))

        for x, y, z in normals:
            out.write("vn %.6f %.6f %.6f\n" % (x, y, z))

        for triangle in triangles:
            out.write("f " + " ".join("%d/%d/%d" % (i + 1, i + 1, i + 1) for i in triangle) + "\n")


def noise(x, y, seed):
    """A small, repeatable wobble in a texel's brightness, as on the other textures."""
    value = (x * 374761393 + y * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    value = ((value ^ (value >> 13)) * 1274126177) & 0xFFFFFFFF

    return ((value >> 16) % 9) - 4


def write_png(path, swatches, placed, colors, seed):
    pixels = [[(0, 0, 0, 255)] * TEXTURE_SIZE for _ in range(TEXTURE_SIZE)]

    for (material, direction), (width, height) in swatches.items():
        sx, sy = placed[(material, direction)]
        base = colors[material]

        for y in range(sy, sy + height):
            for x in range(sx, sx + width):
                wobble = noise(x, y, seed)
                red, green, blue = (max(0, min(255, round(c * SHADE[direction]) + wobble)) for c in base)
                pixels[y][x] = (red, green, blue, 255)

    raw = b"".join(b"\x00" + bytes(channel for pixel in row for channel in pixel) for row in pixels)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", TEXTURE_SIZE, TEXTURE_SIZE, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        out.write(chunk(b"IEND", b""))


def write_voxel_design(path, name, boxes, colors):
    """Writes boxes as a voxel design: one voxel per pixel they fill, each run of
    voxels along X of one color on a line. The format is read by
    voxel_design_load in src/app/data/design.c."""
    materials = list(colors)
    filled = {}

    for x0, x1, y0, y1, z0, z1, material in boxes:
        for z in range(z0, z1):
            for y in range(y0, y1):
                for x in range(x0, x1):
                    filled[(x, y, z)] = materials.index(material) + 1

    with open(path, "w") as out:
        out.write("# Last Ditch voxel design: %s, generated by tools/head_items.py\n" % name)
        out.write("ldv 1\n")

        for material in materials:
            out.write("color %d %d %d\n" % colors[material])

        for z, y, x in sorted((z, y, x) for x, y, z in filled):
            color = filled[(x, y, z)]

            # A voxel continues the run of the one before it along X.
            if filled.get((x - 1, y, z)) == color:
                continue

            length = 1

            while filled.get((x + length, y, z)) == color:
                length += 1

            out.write("run %d %d %d %d %d\n" % (x, y, z, length, color))


def main():
    for seed, (name, (boxes, colors)) in enumerate(ITEMS.items()):
        faces, swatches, placed = build(boxes)
        write_obj("assets/model/%s.obj" % name, name, faces, placed)

        if colors is not None:
            write_png("assets/textures/item/%s.png" % name, swatches, placed, colors, seed)

            # Every nation starts from the same hat, and each changes its own.
            for nation in NATIONS:
                write_voxel_design(
                    "assets/designs/%s_%s.ldv" % (name, nation),
                    "%s_%s" % (name, nation), boxes, colors
                )

            continue

        # The crown is one model with a texture for each nation: its stone.
        for nation, gem in NATIONS.items():
            write_png(
                "assets/textures/item/%s_%s.png" % (name, nation),
                swatches, placed, {"gold": GOLD, "gem": gem}, seed
            )
            write_voxel_design(
                "assets/designs/%s_%s.ldv" % (name, nation),
                "%s_%s" % (name, nation), boxes, {"gold": GOLD, "gem": gem}
            )


if __name__ == "__main__":
    main()
