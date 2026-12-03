#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
PAYLOAD="$ROOT/payload"
BUILD="$ROOT/build"

export PATH="/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:$PATH"

CC=clang
CPU_FLAGS="--target=arm-none-eabi -mcpu=arm926ej-s -marm -march=armv5te"
CFLAGS="$CPU_FLAGS -O2 -ffreestanding -nostdlib -fno-builtin -fno-common \
  -fno-stack-protector -fomit-frame-pointer -Wall -Wextra -Werror \
  -I$PAYLOAD"

mkdir -p "$BUILD"

echo "== assembling start.S"
$CC $CPU_FLAGS -c "$PAYLOAD/start.S" -o "$BUILD/start_rb.o"

echo "== compiling ${SRC:-main.c}"
$CC $CFLAGS -c "$PAYLOAD/${SRC:-main.c}" -o "$BUILD/main_rb.o"

echo "== linking for SDRAM 0x08000000"
ld.lld -T "$PAYLOAD/link_rb.ld" "$BUILD/start_rb.o" "$BUILD/main_rb.o" -o "$BUILD/tama_rb.elf"

echo "== objcopy -> flat binary"
llvm-objcopy -O binary "$BUILD/tama_rb.elf" "$BUILD/tama_rb.bin"

echo "== wrapping as Rockbox rockbox.ipod (model 117 / nn3g)"
python3 - "$BUILD/tama_rb.bin" "$BUILD/rockbox.ipod" <<'PY'
import struct, sys

src, dst = sys.argv[1], sys.argv[2]
body = open(src, "rb").read()
checksum = (117 + sum(body)) & 0xFFFFFFFF
header = struct.pack(">I4s", checksum, b"nn3g")
img = header + body
open(dst, "wb").write(img)

raw = open(dst, "rb").read()
hdr_csum, magic = struct.unpack_from(">I4s", raw, 0)
calc_csum = (117 + sum(raw[8:])) & 0xFFFFFFFF
assert magic == b"nn3g", f"bad magic {magic!r}"
assert hdr_csum == calc_csum, f"checksum mismatch: {hdr_csum:#x} != {calc_csum:#x}"
print(f"wrote {dst} ({len(raw)} bytes, body={len(body)}, checksum=0x{hdr_csum:08x})")
PY

echo "== disassembly of entry (0x08000000)"
llvm-objdump -d --start-address=0x08000000 --stop-address=0x08000040 "$BUILD/tama_rb.elf" | tail -n +6
echo "== ok"
