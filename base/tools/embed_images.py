#!/usr/bin/env python3
"""Turn the PNG pictures of the menu into a header for the loader, with 256 colours each to save memory."""

import argparse
import struct
import zlib
from collections import Counter
from pathlib import Path

COLORS = 256


def read_png(path):
    d = Path(path).read_bytes()
    assert d[:8] == b"\x89PNG\r\n\x1a\n"
    pos = 8
    idat = bytearray()
    width = height = depth = color = 0
    while pos < len(d):
        length, kind = struct.unpack(">I4s", d[pos : pos + 8])
        body = d[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, depth, color = struct.unpack(">IIBB", body[:10])
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
    assert depth == 8 and color in (2, 6), (depth, color)
    bpp = 3 if color == 2 else 4
    raw = zlib.decompress(bytes(idat))
    stride = width * bpp
    rows = []
    prev = bytearray(stride)
    i = 0
    for _ in range(height):
        f = raw[i]
        i += 1
        row = bytearray(raw[i : i + stride])
        i += stride
        for x in range(stride):
            a = row[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                row[x] = (row[x] + a) & 255
            elif f == 2:
                row[x] = (row[x] + b) & 255
            elif f == 3:
                row[x] = (row[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                row[x] = (row[x] + pr) & 255
        rows.append(row)
        prev = row
    rgb = bytearray()
    for row in rows:
        if bpp == 3:
            rgb += row
        else:
            for x in range(0, len(row), 4):
                rgb += row[x : x + 3]
    return width, height, bytes(rgb)


def boxes_of(colors, most):
    """Splits the colours into groups of similar ones: always the group that differs most, at its middle."""

    def measured(box):
        weight = sum(count for _, count in box)
        middle = [sum(color[i] * count for color, count in box) / weight for i in range(3)]
        spread = [sum((color[i] - middle[i]) ** 2 * count for color, count in box) for i in range(3)]
        axis = spread.index(max(spread))
        return spread[axis], axis, middle, box

    boxes = [measured(list(colors.items()))]
    while len(boxes) < most:
        widest = max(boxes, key=lambda each: each[0])
        spread, axis, middle, box = widest
        if spread == 0:
            break
        boxes.remove(widest)
        boxes.append(measured([each for each in box if each[0][axis] <= middle[axis]]))
        boxes.append(measured([each for each in box if each[0][axis] > middle[axis]]))
    return boxes


def with_palette(width, height, rgb):
    """The 256 colours that suit the picture best, and for each pixel the number of its colour.

    What is lost of a pixel goes to the ones beside and below it, so that no edges show in a sky.
    """
    pixels = list(zip(rgb[0::3], rgb[1::3], rgb[2::3]))
    palette = [tuple(round(part) for part in box[2]) for box in boxes_of(Counter(pixels), COLORS)]
    known = {}

    def nearest(color):
        key = tuple(part >> 2 for part in color)
        if key not in known:
            r, g, b = color
            known[key] = min(
                range(len(palette)),
                key=lambda i: (palette[i][0] - r) ** 2 + (palette[i][1] - g) ** 2 + (palette[i][2] - b) ** 2,
            )
        return known[key]

    numbers = bytearray()
    below = [[0.0] * 3 for _ in range(width + 2)]
    for y in range(height):
        lost, below = below, [[0.0] * 3 for _ in range(width + 2)]
        for x in range(width):
            wanted = [part + more for part, more in zip(pixels[y * width + x], lost[x + 1])]
            number = nearest([min(max(round(part), 0), 255) for part in wanted])
            numbers.append(number)
            for i in range(3):
                error = (wanted[i] - palette[number][i]) / 16
                lost[x + 2][i] += error * 7
                below[x][i] += error * 3
                below[x + 1][i] += error * 5
                below[x + 2][i] += error
    palette += [(0, 0, 0)] * (COLORS - len(palette))
    return bytes(part for color in palette for part in color) + bytes(numbers)


def picture(name, path):
    width, height, rgb = read_png(path)
    data = with_palette(width, height, rgb)
    return [
        f"inline constexpr uint8_t {name}Data[] = {{",
        *["    " + ",".join(str(b) for b in data[i : i + 24]) + "," for i in range(0, len(data), 24)],
        "};",
        f"inline constexpr Picture {name} = {{.data = {name}Data, .width = {width}, .height = {height}}};",
        "",
    ]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--header", required=True, type=Path)
    ap.add_argument("--footer", required=True, type=Path)
    ap.add_argument("--out", required=True, type=Path)
    a = ap.parse_args()
    lines = [
        "/* Generated by base/tools/embed_images.py. Do not edit. */",
        "#pragma once",
        "",
        '#include "core/host.hpp"',
        "",
        "namespace ol::artwork {",
        "",
        *picture("header", a.header),
        *picture("footer", a.footer),
        "} // namespace ol::artwork",
        "",
    ]
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.write_text("\n".join(lines))


if __name__ == "__main__":
    main()
