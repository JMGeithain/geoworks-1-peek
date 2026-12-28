#!/usr/bin/env python3
"""Macht aus den Symbolbildern in icon/ die sechs GEOS-1-Moniker.

desktop-color.txt und desktop-mono.txt stammen unveraendert aus Peek von
Daniel Nesbitt (Appl/Peek/artwork, Apache-2.0): 48 x 30 Punkte, je Punkt eine
Hexziffer (GEOS-Farbe), "." = durchsichtig. 48 x 30 passt genau; fuer 64 x 40
steht das Bild unverzerrt in der Mitte, fuer CGA wird es niedriger.
Aufruf: build_icon.py icon-ordner ziel-ordner"""
from pathlib import Path
import struct
import sys

TRANSPARENT = 0
SIZES = {
    5: (64, 40, 0x46, True),
    6: (64, 40, 0x41, False),
    7: (48, 30, 0x46, True),
    8: (48, 30, 0x41, False),
    9: (64, 18, 0x61, False),
    10: (48, 14, 0x61, False),
}


def read_txt(path):
    """Farbe n wird zu n + 1, durchsichtig zu 0"""
    return [[0 if c == '.' else int(c, 16) + 1 for c in line]
            for line in path.read_text().split()]


def resize_fit(src, width, height):
    sh, sw = len(src), len(src[0])
    scale = 1 if height >= sh else min(width / sw, height / sh)
    nw, nh = max(1, round(sw * scale)), max(1, round(sh * scale))
    ox, oy = (width - nw) // 2, (height - nh) // 2
    out = [[TRANSPARENT] * width for _ in range(height)]
    for y in range(nh):
        sy = min(sh - 1, int(y * sh / nh))
        for x in range(nw):
            sx = min(sw - 1, int(x * sw / nw))
            out[oy + y][ox + x] = src[sy][sx]
    return out


def packbits(row):
    out, i = bytearray(), 0
    while i < len(row):
        j = i
        while j + 1 < len(row) and row[j + 1] == row[i] and j - i < 127:
            j += 1
        if j - i + 1 >= 3:
            out.extend((257 - (j - i + 1), row[i]))
            i = j + 1
            continue
        literal = bytearray()
        while i < len(row) and len(literal) < 128:
            if i + 2 < len(row) and row[i] == row[i + 1] == row[i + 2]:
                break
            literal.append(row[i])
            i += 1
        out.append(len(literal) - 1)
        out.extend(literal)
    return out


def make_moniker(image, width, height, vmtype, color):
    img = resize_fit(image, width, height)
    bitmap = bytearray()
    for row in img:
        if color:
            mask = bytearray((width + 7) // 8)
            pixels = bytearray((width + 1) // 2)
            for x, idx in enumerate(row):
                opaque = idx != TRANSPARENT
                if opaque:
                    mask[x // 8] |= 0x80 >> (x % 8)
                col = idx - 1 if opaque else 15
                pixels[x // 2] |= col << 4 if x % 2 == 0 else col
            packed_row = mask + pixels
        else:
            packed_row = bytearray((width + 7) // 8)
            for x, idx in enumerate(row):
                if idx == 1:
                    packed_row[x // 8] |= 0x80 >> (x % 8)
        bitmap.extend(packbits(packed_row))
    btype = 0x11 if color else 0x00
    bmp = struct.pack("<HHBB", width, height, 1, btype) + bitmap
    return struct.pack("<BHH", vmtype, width, height) + b"\x1a" + struct.pack("<H", len(bmp)) + bmp + b"\0"


def main():
    source = Path(sys.argv[1])
    outdir = Path(sys.argv[2])
    outdir.mkdir(parents=True, exist_ok=True)
    images = [read_txt(source / f'desktop-{n}.txt') for n in ('mono', 'color')]
    for resid, (w, h, kind, color) in SIZES.items():
        target = outdir / f"mon_{resid}.bin"
        target.write_bytes(make_moniker(images[color], w, h, kind, color))
        print(f"{target}: {w}x{h}")


if __name__ == "__main__":
    main()

