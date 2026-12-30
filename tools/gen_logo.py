#!/usr/bin/env python3
"""Makes images/Logo.bin and src/logo_palette.h: the title, 256x40 with 16 colours.

Needs numpy; with a file name after it, it also writes a PNG to look at (Pillow).
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent.parent
W, H = 256, 40
TEXT = "MEGA RAIDER"
FONT = {
    "M": "#...# ##.## ##### #.#.# #...# #...# #...#",
    "E": "##### #.... #.... ####. #.... #.... #####",
    "G": ".#### #.... #.... #.### #...# #...# .####",
    "A": ".###. #...# #...# ##### #...# #...# #...#",
    "I": "##### ..#.. ..#.. ..#.. ..#.. ..#.. #####",
    "D": "####. #...# #...# #...# #...# #...# ####.",
    "R": "####. #...# #...# ####. #.#.. #..#. #...#",
}


def twice(a):
    """Double the size and round the corners (Scale2x)."""
    p = np.pad(a, 1)
    up, down, left, right = p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    out = np.kron(a, np.ones((2, 2), int))
    ok = (up != down) & (left != right)
    out[0::2, 0::2] = np.where(ok & (left == up), left, a)
    out[0::2, 1::2] = np.where(ok & (up == right), right, a)
    out[1::2, 0::2] = np.where(ok & (left == down), left, a)
    out[1::2, 1::2] = np.where(ok & (down == right), right, a)
    return out


def shifted(a, dy, dx):
    p = np.pad(a, 8)
    return np.roll(p, (dy, dx), (0, 1))[8:-8, 8:-8]


# 0 nothing, 1 shadow and outline, 2 the light edge, 3 the dark edge, 4-15 the face from top to bottom
def face():
    top, mid, low = np.array([215, 255, 255]), np.array([40, 200, 255]), np.array([130, 40, 220])
    for i in range(12):
        t = i / 11
        yield top + (mid - top) * t * 2 if t < .5 else mid + (low - mid) * (t * 2 - 1)


COLORS = [(0, 0, 0), (16, 8, 48), (255, 255, 255), (60, 10, 120), *face()]

word = np.zeros((H, W), int)
x = 18
for c in TEXT:
    if c == " ":
        x += 9
        continue
    glyph = twice(twice(np.array([[p == "#" for p in row] for row in FONT[c].split()], int)))
    word[5:33, x:x + 20] |= glyph
    x += 21

on = word == 1
out = np.zeros((H, W), int)
for d in range(1, 5):  # the letters are thick: they go down and to the right
    out[shifted(on, d, d // 2)] = 1
for dy in (-1, 0, 1):
    for dx in (-1, 0, 1):
        out[shifted(on, dy, dx)] = 1
rows = np.repeat(np.arange(H)[:, None], W, 1)
out[on] = (4 + np.clip((rows - 5) * 12 // 28, 0, 11))[on]
out[on & ~shifted(on, 1, 0)] = 2
out[on & ~shifted(on, -1, 0)] = 3

(HERE / "images/Logo.bin").write_bytes(bytes((out[:, 0::2] << 4 | out[:, 1::2]).astype(np.uint8).ravel()))
words = [0] + [(b >> 3) << 11 | (g >> 3) << 6 | 0x20 | r >> 3 for r, g, b in (tuple(int(v) for v in c) for c in COLORS[1:])]
(HERE / "src/logo_palette.h").write_text(
    "// Made by tools/gen_logo.py\nstatic const uint16_t logo_palette[16] = {\n    "
    + ", ".join(f"0x{w:04X}" for w in words[:8]) + ",\n    " + ", ".join(f"0x{w:04X}" for w in words[8:]) + ",\n};\n")
if len(sys.argv) > 1:
    from PIL import Image
    rgb = np.array([(90, 160, 250), *COLORS[1:]]).astype(np.uint8)[out]
    Image.fromarray(rgb).resize((W * 3, H * 3), 0).save(sys.argv[1])
