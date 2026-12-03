#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
PAYLOAD="$ROOT/payload"
BUILD="$ROOT/build"
WIND3X="${WIND3X:-/tmp/wInd3x/wind3x}"

export PATH="/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:$PATH"

CC=clang
CPU_FLAGS="--target=arm-none-eabi -mcpu=arm926ej-s -marm -march=armv5te"
CFLAGS="$CPU_FLAGS -O2 -ffreestanding -nostdlib -fno-builtin -fno-common \
  -fno-stack-protector -fomit-frame-pointer -Wall -Wextra -Werror \
  -I$PAYLOAD"

mkdir -p "$BUILD"

echo "== assembling start.S"
$CC $CPU_FLAGS -c "$PAYLOAD/start.S" -o "$BUILD/start.o"

echo "== compiling main.c"
$CC $CFLAGS -c "$PAYLOAD/main.c" -o "$BUILD/main.o"

echo "== linking"
ld.lld -T "$PAYLOAD/link.ld" "$BUILD/start.o" "$BUILD/main.o" -o "$BUILD/tama.elf"

echo "== objcopy -> flat binary"
llvm-objcopy -O binary "$BUILD/tama.elf" "$BUILD/tama.bin"

SIZE=$(stat -f%z "$BUILD/tama.bin")
BUDGET=131072
printf "== payload size: %s bytes (%s of %s usable)\n" "$SIZE" "$SIZE" "$BUDGET"
if [ "$SIZE" -ge "$BUDGET" ]; then
  echo "ERROR: payload exceeds the DFU image buffer (0x20000)" >&2
  exit 1
fi

if [ "$SIZE" -gt $((0x1E000)) ]; then
  echo "ERROR: payload leaves under 8 KB of stack" >&2
  exit 1
fi

echo "== disassembly of entry"
llvm-objdump -d --start-address=0x22000000 --stop-address=0x22000040 "$BUILD/tama.elf" | tail -n +6

if [ -x "$WIND3X" ]; then
  echo "== wrapping as DFU image"
  "$WIND3X" makedfu "$BUILD/tama.bin" "$BUILD/tama.dfu" -k n3g
  ls -l "$BUILD/tama.dfu"
else
  echo "== wInd3x not found at $WIND3X; skipping DFU wrap"
fi

echo "== ok"
