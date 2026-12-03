#!/usr/bin/env python3
import argparse, random, struct

ap = argparse.ArgumentParser()
ap.add_argument("out")
ap.add_argument("--bps", type=int, default=4096)
ap.add_argument("--spc", type=int, default=1)
ap.add_argument("--j", type=int, default=2)
ap.add_argument("--frag", type=int, default=0)
ap.add_argument("--size", type=int, default=16384)
ap.add_argument("--flag", default="ON")
ap.add_argument("--nofile", action="store_true")
ap.add_argument("--vol-mb", type=int, default=300)
ap.add_argument("--cluster-base", type=int, default=10)
ap.add_argument("--header", default="TAMASAVEFILE-V1")
ap.add_argument("--start", type=int, default=64)
ap.add_argument("--art-size", type=int, default=0)
ap.add_argument("--art-frag", type=int, default=0)
ap.add_argument("--res", type=int, default=32)
a = ap.parse_args()

SEC = 2048
bps, spc = a.bps, a.spc
vol_off = (a.start * max(a.j, 1) * SEC) if a.j else 0
vol_bytes = a.vol_mb * 1024 * 1024
tot = vol_bytes // bps
res = a.res
clusters = (tot - res) // spc
fatsz = 1
while True:
    c = (tot - res - 2 * fatsz) // spc
    need = ((c + 2) * 4 + bps - 1) // bps
    if need <= fatsz:
        break
    fatsz = need
clusters = (tot - res - 2 * fatsz) // spc
data_start = res + 2 * fatsz
clbytes = bps * spc

img = open(a.out, "wb")
img.truncate(vol_off + vol_bytes + SEC)

def put(off, data):
    img.seek(off)
    img.write(data)

def sector_off(s):
    return vol_off + s * bps

def cl_off(c):
    return vol_off + (data_start + (c - 2) * spc) * bps

bs = bytearray(bps)
bs[0:3] = b"\xEB\x58\x90"
bs[3:11] = b"MSDOS5.0"
struct.pack_into("<HBHBHHBHHHII", bs, 11, bps, spc, res, 2, 0, 0, 0xF8, 0, 63, 255, 0, tot)
struct.pack_into("<IHHIHH", bs, 36, fatsz, 0, 0, 2, 1, 6)
bs[66] = 0x29
struct.pack_into("<I", bs, 67, 0x12345678)
bs[71:82] = b"PIPOD      "
bs[82:90] = b"FAT32   "
bs[510:512] = b"\x55\xAA"
put(sector_off(0), bs)
put(sector_off(6), bs)

fat = {}
fat[0] = 0x0FFFFFF8
fat[1] = 0xFFFFFFFF
fat[2] = 0x0FFFFFFF
fat[3] = 0x0FFFFFFF
nclu = (a.size + clbytes - 1) // clbytes
base = a.cluster_base
if a.frag:
    chain = [base + (i // 2) + (0 if i % 2 == 0 else 40) for i in range(nclu)]
else:
    chain = [base + i for i in range(nclu)]
for i, c in enumerate(chain):
    fat[c] = chain[i + 1] if i + 1 < nclu else 0x0FFFFFFF
achain = []
if a.art_size:
    n_art = (a.art_size + clbytes - 1) // clbytes
    c = 1000
    while len(achain) < n_art:
        piece = a.art_frag if a.art_frag else n_art
        for _ in range(min(piece, n_art - len(achain))):
            achain.append(c); c += 1
        c += 7
    for i, c in enumerate(achain):
        fat[c] = achain[i + 1] if i + 1 < n_art else 0x0FFFFFFF
fat[200] = 0x0FFFFFFF
fatbytes = bytearray(((clusters + 2) * 4 + bps - 1) // bps * bps)
for c, v in fat.items():
    struct.pack_into("<I", fatbytes, c * 4, v)
for n in range(2):
    put(sector_off(res + n * fatsz), fatbytes[: bps * 2] if len(fatbytes) > bps * 2 else fatbytes)
for n in range(2):
    put(sector_off(res + n * fatsz), bytes(fatbytes))

def dirent(name11, attr, cluster, size, nt=0):
    e = bytearray(32)
    e[0:11] = name11
    e[11] = attr
    e[12] = nt
    struct.pack_into("<H", e, 20, cluster >> 16)
    struct.pack_into("<H", e, 26, cluster & 0xFFFF)
    struct.pack_into("<I", e, 28, size)
    return bytes(e)

def lfn(seq, last, chars):
    e = bytearray(32)
    e[0] = seq | (0x40 if last else 0)
    e[11] = 0x0F
    idx = [1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30]
    s = (chars + "\0" + "￿" * 13)[:13]
    for i, o in enumerate(idx):
        struct.pack_into("<H", e, o, ord(s[i]))
    return bytes(e)

root = b""
root += dirent(b"PIPOD      ", 0x08, 0, 0)
root += dirent(b"IPOD_C~1   ", 0x10, 3, 0)
root += lfn(1, True, "iPod_Control")
root += dirent(b"TAMASAVETXT", 0x20, 200, 100)
root += dirent(b"\xE5AMASAVEBIN", 0x20, 200, a.size)
root += dirent(b"TAMASAVEBAK", 0x20, 200, a.size)
if not a.nofile:
    root += dirent(b"TAMASAVEBIN", 0x20, chain[0], a.size, nt=0)
if a.art_size:
    root += dirent(b"TAMAART BIN", 0x20, achain[0], a.art_size)
put(cl_off(2), root)
put(cl_off(3), dirent(b".          ", 0x10, 3, 0) + dirent(b"..         ", 0x10, 0, 0))

hdr = (a.header + "\n").encode() + (b"WRITE=" + a.flag.encode() + b"\n")
content = hdr + bytes(a.size - len(hdr))
for i, c in enumerate(chain):
    put(cl_off(c), content[i * clbytes:(i + 1) * clbytes])

if a.art_size:
    art = random.Random(4242).randbytes(a.art_size)
    open(a.out + ".art", "wb").write(art)
    for i, c in enumerate(achain):
        put(cl_off(c), art[i * clbytes:(i + 1) * clbytes])

if a.j:
    mbr = bytearray(SEC)
    struct.pack_into("<B3sB3sII", mbr, 0x1BE, 0, b"\0\0\0", 0x3F, b"\0\0\0", 1, 8)
    struct.pack_into("<B3sB3sII", mbr, 0x1CE, 0, b"\0\0\0", 0x0C, b"\0\0\0", a.start, vol_bytes // (SEC * a.j))
    mbr[510:512] = b"\x55\xAA"
    put(0, mbr)
img.close()
print("disk:", a.out, "bps", bps, "spc", spc, "j", a.j, "frag", a.frag, "chain", chain[:6], "file sector(s) at byte", cl_off(chain[0]))
