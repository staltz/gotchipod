#!/usr/bin/env python3
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PAYLOAD = os.path.join(os.path.dirname(HERE), "payload")

W = H = 32

TRANSPARENT = 0
BODY   = 1
HILITE = 2
EYE    = 3
PUPIL  = 4
LEAF   = 5
SHADE  = 6
CHEEK  = 7

RGB565 = {
    TRANSPARENT: 0x0000,
    BODY:        0xF800,
    HILITE:      0xFFE0,
    EYE:         0xFFFF,
    PUPIL:       0x0000,
    LEAF:        0x07E0,
    SHADE:       0x8410,
    CHEEK:       0xFC00,
}

RGB888 = {
    TRANSPARENT: (18, 18, 24),
    BODY:        (232, 32, 48),
    HILITE:      (255, 226, 90),
    EYE:         (255, 255, 255),
    PUPIL:       (24, 20, 28),
    LEAF:        (60, 200, 90),
    SHADE:       (120, 120, 132),
    CHEEK:       (255, 140, 60),
}

GRID = """
................................
.............GG.................
............GGGG................
.............GG.................
..........BBBBBBBB..............
........BBBBBBBBBBBB............
.......BBHHBBBBBBBBBB...........
......BBBHHBBBBBBBBBBB..........
.....BBBBBBBBBBBBBBBBBBB........
.....BBBBBBBBBBBBBBBBBBBB.......
....BBBBBBBBBBBBBBBBBBBBBB......
....BBWWWWBBBBBBBBWWWWBBBB......
....BBWWKKBBBBBBBBWWKKBBBB......
....BBWWKKBBBBBBBBWWKKBBBB......
....BBWWWWBBBBBBBBWWWWBBBB......
....BBBBBBBBBBBBBBBBBBBBBB......
....BBCCBBBBBBBBBBBBCCBBBB......
....BBCCBBBBBBBBBBBBCCBBBB......
....BBBBBBBBBBBBBBBBBBBBBB......
.....BBBBBBKKKKKKBBBBBBBB.......
.....BBBBBBKKKKKKBBBBBBBB.......
......BBBBBBBBBBBBBBBBBB........
.......BBBBBBBBBBBBBBBB.........
........BBBBBBBBBBBBBB..........
.........BBBBBBBBBBBB...........
........SSBBBBBBBBBBSS..........
........SS.SSBBBBSS.SS..........
........SS.SS....SS.SS..........
...........SS....SS.............
................................
................................
................................
"""

CHARS = {
    '.': TRANSPARENT,
    'B': BODY,
    'H': HILITE,
    'W': EYE,
    'K': PUPIL,
    'G': LEAF,
    'S': SHADE,
    'C': CHEEK,
}

def parse_grid():
    rows = [r for r in GRID.strip("\n").split("\n")]
    assert len(rows) == H, f"expected {H} rows, got {len(rows)}"
    out = []
    for y, row in enumerate(rows):
        assert len(row) == W, f"row {y} has {len(row)} chars, expected {W}"
        out.append([CHARS[c] for c in row])
    return out

def write_c(grid):
    lines = []
    lines.append("#ifndef TAMA_SPRITE_H")
    lines.append("#define TAMA_SPRITE_H")
    lines.append("")
    lines.append("#include \"runtime.h\"")
    lines.append("")
    lines.append(f"#define SPRITE_W {W}")
    lines.append(f"#define SPRITE_H {H}")
    lines.append("")
    lines.append("static const u16 sprite_palette[8] = {")
    for i in range(8):
        lines.append(f"    0x{RGB565[i]:04X},")
    lines.append("};")
    lines.append("")
    lines.append("static const u8 sprite_pixels[SPRITE_H][SPRITE_W] = {")
    for row in grid:
        lines.append("    { " + ", ".join(str(v) for v in row) + " },")
    lines.append("};")
    lines.append("")
    lines.append("#endif")
    path = os.path.join(PAYLOAD, "sprite.h")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    return path

def write_png(grid):
    scale = 6
    w, h = W * scale, H * scale
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        sy = y // scale
        for x in range(w):
            sx = x // scale
            r, g, b = RGB888[grid[sy][sx]]
            raw += bytes((r, g, b))

    def chunk(tag, data):
        out = struct.pack(">I", len(data)) + tag + data
        out += struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        return out

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")

    path = os.path.join(PAYLOAD, "preview.png")
    with open(path, "wb") as f:
        f.write(png)
    return path

if __name__ == "__main__":
    grid = parse_grid()
    used = sorted({v for row in grid for v in row})
    print(f"sprite: {W}x{H}, palette indices used: {used}")
    print("wrote", write_c(grid))
    print("wrote", write_png(grid))
