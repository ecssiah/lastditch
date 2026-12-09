#!/usr/bin/env python3
# =============================================================================
# File:    tools/insignia.py
# Purpose: Generates the template of each nation's tribal insignia: a block face
#          texture, 64 pixels to a side like every other, that marks a structure as
#          the nation's own. It is the design a tribe's insignia starts from; its
#          player can redesign it in the game (src/app/data/design.h). The faces of
#          the totems in front of each temple show it.
#
#          The pattern is a carved stone tile: a frame, a band of teeth inside it and
#          a stepped diamond at the center with an eye, in the nation's color.
#
# Usage:   python3 tools/insignia.py
#          Run from the repository root. Writes
#          assets/textures/block/insignia_<nation>.png.
# =============================================================================

import struct
import zlib

SIZE = 64

NATIONS = {
    "bear": (60, 160, 96),
    "eagle": (64, 116, 204),
    "lion": (136, 82, 204),
    "wolf": (204, 64, 76),
}

STONE = (92, 88, 82)
STONE_DARK = (58, 55, 51)
BONE = (214, 204, 178)


def noise(x, y, seed):
    """A small, repeatable wobble in a texel's brightness, as on the other textures."""
    value = (x * 374761393 + y * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    value = ((value ^ (value >> 13)) * 1274126177) & 0xFFFFFFFF

    return ((value >> 16) % 9) - 4


def scale(color, factor):
    return tuple(max(0, min(255, round(channel * factor))) for channel in color)


def pattern(x, y, nation_color):
    """The color of one pixel of the insignia, before the wobble."""
    # Distances from the edge of the tile and from its center, which lies between
    # pixels 31 and 32.
    edge = min(x, y, SIZE - 1 - x, SIZE - 1 - y)
    cx = abs(x * 2 - (SIZE - 1)) // 2
    cy = abs(y * 2 - (SIZE - 1)) // 2
    diamond = cx + cy

    if edge < 2:
        return STONE_DARK

    if edge < 5:
        return scale(nation_color, 0.70)

    if edge == 5:
        return STONE_DARK

    # A band of teeth pointing inward, three pixels deep.
    if 6 <= edge < 10:
        along = x if min(y, SIZE - 1 - y) == edge or min(y, SIZE - 1 - y) < min(x, SIZE - 1 - x) else y
        tooth = along % 8

        if edge - 6 <= min(tooth, 7 - tooth) - 1:
            return BONE

        return STONE

    # The stepped diamond: rings of the nation's color, bone and stone, with an eye.
    if diamond <= 3:
        return STONE_DARK

    if diamond <= 6:
        return BONE

    if diamond <= 11:
        return nation_color

    if diamond <= 13:
        return STONE_DARK

    if diamond <= 16 and (cx // 2 + cy // 2) % 2 == 0:
        return scale(nation_color, 0.80)

    if diamond <= 18:
        return BONE if diamond % 2 == 0 else STONE

    return STONE


def write_png(path, rows):
    raw = b"".join(b"\x00" + bytes(channel for pixel in row for channel in pixel) for row in rows)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        out.write(chunk(b"IEND", b""))


def main():
    for seed, (nation, nation_color) in enumerate(NATIONS.items()):
        rows = []

        for y in range(SIZE):
            row = []

            for x in range(SIZE):
                wobble = noise(x, y, seed + 11)
                red, green, blue = (max(0, min(255, channel + wobble)) for channel in pattern(x, y, nation_color))
                row.append((red, green, blue, 255))

            rows.append(row)

        write_png("assets/textures/block/insignia_%s.png" % nation, rows)


if __name__ == "__main__":
    main()
