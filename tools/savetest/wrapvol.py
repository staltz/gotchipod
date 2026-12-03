#!/usr/bin/env python3
import argparse, struct, shutil
ap = argparse.ArgumentParser()
ap.add_argument("vol"); ap.add_argument("out")
ap.add_argument("--j", type=int, default=2); ap.add_argument("--start", type=int, default=64)
a = ap.parse_args()
SEC = 2048
vol = open(a.vol, "rb")
size = vol.seek(0, 2); vol.seek(0)
off = a.start * a.j * SEC
with open(a.out, "wb") as o:
    o.truncate(off + size)
    mbr = bytearray(SEC)
    struct.pack_into("<B3sB3sII", mbr, 0x1BE, 0, b"\0\0\0", 0x3F, b"\0\0\0", 1, 8)
    struct.pack_into("<B3sB3sII", mbr, 0x1CE, 0, b"\0\0\0", 0x0C, b"\0\0\0", a.start, size // (SEC * a.j))
    mbr[510:512] = b"\x55\xAA"
    o.write(mbr)
    o.seek(off)
    shutil.copyfileobj(vol, o)
