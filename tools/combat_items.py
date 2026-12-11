#!/usr/bin/env python3
# =============================================================================
# File:    tools/combat_items.py
# Purpose: Generates the assets of the fighting in the tower: the models and
#          textures of the firearm, held at the right side, and of the personal
#          shield, a belt with an emitter buckled about the waist, and the texture
#          the scavengers wear on the actor model.
#
#          The items are built as tools/head_items.py builds what is worn on the
#          head, from boxes on the pixel grid of the blocks, and its code is used to
#          write them. Each stands on its slot, EQUIPMENT_SLOT_HEIGHT, and +X is the
#          way the actor faces. The scavengers' texture is one of the nations'
#          actor textures, its colors turned to the drab, rusted grey of the
#          unaffiliated, with the eyes left as they are.
#
# Usage:   python3 tools/combat_items.py
#          Run from the repository root. Writes assets/model/firearm.obj,
#          assets/model/shield.obj, assets/textures/item/firearm.png,
#          assets/textures/item/shield.png and
#          assets/textures/actor/scavenger.png.
# =============================================================================

import os
import struct
import sys
import zlib

# The tool reads tools/head_items.py as a module, and leaves no cache behind for it.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import head_items  # noqa: E402

# The body of the actor about each slot, in pixels from the slot: 36 pixels across.
BODY = [(-18, 18, -18, 18, -100, 100, None)]

# A short rifle held at the right side, its grip in the hand slot: a stock and
# receiver, a barrel reaching forward and a sight on top.
FIREARM = [
    (2, 7, -24, -20, 0, 5, "grip"),
    (-6, 14, -24, -20, 5, 10, "body"),
    (14, 25, -23, -21, 7, 9, "barrel"),
    (8, 12, -23, -21, 10, 12, "sight"),
    (-12, -6, -24, -20, 4, 9, "stock"),
]

# A belt about the waist, a little proud of the body, with the emitter in front: a
# housing and its glowing lens.
SHIELD = [
    (18, 20, -20, 20, 0, 4, "belt"),
    (-20, -18, -20, 20, 0, 4, "belt"),
    (-18, 18, 18, 20, 0, 4, "belt"),
    (-18, 18, -20, -18, 0, 4, "belt"),
    (20, 23, -5, 5, 0, 6, "housing"),
    (23, 24, -3, 3, 1, 5, "lens"),
]

ITEMS = {
    "firearm": (FIREARM, {"grip": (58, 46, 36), "body": (72, 76, 82), "barrel": (44, 46, 50), "sight": (30, 30, 32), "stock": (86, 62, 42)}),
    "shield": (SHIELD, {"belt": (52, 50, 46), "housing": (96, 100, 108), "lens": (110, 200, 236)}),
}

# The scavengers' look: a drab grey, rusted towards brown.
SCAVENGER_COLOR = (118, 104, 88)


def build(boxes):
    """Lays the faces out as tools/head_items.py does, hiding those against the body."""
    original = head_items.ACTOR
    head_items.ACTOR = BODY

    try:
        return head_items.build(boxes)
    finally:
        head_items.ACTOR = original


def read_png(path):
    """Reads an 8-bit RGBA PNG without interlacing: its size and its rows of pixels."""
    with open(path, "rb") as source:
        data = source.read()

    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("%s is not a PNG" % path)

    position = 8
    width = height = 0
    compressed = b""

    while position < len(data):
        length = struct.unpack(">I", data[position:position + 4])[0]
        kind = data[position + 4:position + 8]
        body = data[position + 8:position + 8 + length]
        position += 12 + length

        if kind == b"IHDR":
            width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", body)

            if depth != 8 or color != 6 or interlace != 0:
                raise SystemExit("%s is not 8-bit RGBA" % path)
        elif kind == b"IDAT":
            compressed += body

    raw = zlib.decompress(compressed)
    stride = width * 4
    rows = []
    previous = bytearray(stride)
    offset = 0

    for _ in range(height):
        kind = raw[offset]
        line = bytearray(raw[offset + 1:offset + 1 + stride])
        offset += 1 + stride

        for index in range(stride):
            left = line[index - 4] if index >= 4 else 0
            up = previous[index]
            up_left = previous[index - 4] if index >= 4 else 0

            if kind == 1:
                line[index] = (line[index] + left) & 0xFF
            elif kind == 2:
                line[index] = (line[index] + up) & 0xFF
            elif kind == 3:
                line[index] = (line[index] + (left + up) // 2) & 0xFF
            elif kind == 4:
                estimate = left + up - up_left
                distances = (abs(estimate - left), abs(estimate - up), abs(estimate - up_left))
                predictor = left if distances[0] <= distances[1] and distances[0] <= distances[2] else up if distances[1] <= distances[2] else up_left
                line[index] = (line[index] + predictor) & 0xFF

        rows.append(line)
        previous = line

    return width, height, rows


def write_rgba_png(path, width, height, rows):
    raw = b"".join(b"\x00" + bytes(row) for row in rows)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        out.write(chunk(b"IEND", b""))


def write_scavenger_texture():
    """Recolors the wolf's actor texture: every texel takes the scavengers' color at its
    own brightness, but for the near-greys and the black, the eyes and the unused."""
    width, height, rows = read_png("assets/textures/actor/agent_wolf.png")
    # The brightest of the wolf's own color, which maps to the scavengers' color.
    reference = max(max(row[index] for index in range(0, len(row), 4)) for row in rows) or 1

    for row in rows:
        for index in range(0, len(row), 4):
            red, green, blue = row[index], row[index + 1], row[index + 2]

            # Grey and black texels, the eyes and the empty texture, keep as they are.
            if max(red, green, blue) - min(red, green, blue) < 12:
                continue

            scale = red / reference

            for channel in range(3):
                row[index + channel] = max(0, min(255, round(SCAVENGER_COLOR[channel] * scale * 1.15)))

    write_rgba_png("assets/textures/actor/scavenger.png", width, height, rows)


def main():
    for seed, (name, (boxes, colors)) in enumerate(ITEMS.items()):
        faces, swatches, placed = build(boxes)
        path = "assets/model/%s.obj" % name
        head_items.write_obj(path, name, faces, placed)

        # The model says which tool made it.
        with open(path) as source:
            text = source.read().replace("generated by tools/head_items.py", "generated by tools/combat_items.py", 1)

        with open(path, "w") as out:
            out.write(text)

        head_items.write_png("assets/textures/item/%s.png" % name, swatches, placed, colors, seed + 16)

    write_scavenger_texture()


if __name__ == "__main__":
    main()
