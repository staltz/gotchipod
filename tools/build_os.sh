#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
P="$ROOT/payload"
OS="$P/os"
B="$ROOT/build/os"
mkdir -p "$B"

export PATH="/opt/homebrew/opt/llvm/bin:/opt/homebrew/opt/lld/bin:$PATH"

SRC="base lzma gfx assets items save wear petart game room audio theme i18n ui_core ui_pet ui_walk ui_home ui_life ui_name ui_menus ui_games ui_catch ui_rhythm ui_catalog ui_catcam os"

node "$HERE/bake/gen_i18n.mjs"
node "$HERE/bake/gen_theme.mjs"

echo "== simulator"
clang -DTAMA_HOST -O1 -g -Wall -Wextra -Wno-unused-function -I"$P" \
  -Wno-builtin-macro-redefined '-D__DATE__="Jan  1 2027"' '-D__TIME__="09:00:00"' \
  $(for s in $SRC dbgcmd dbglink plat_host; do echo "$OS/$s.c"; done) -o "$ROOT/build/tama_sim"

echo "== iPod"
CPU="--target=arm-none-eabi -mcpu=arm926ej-s -marm -march=armv5te"
CFLAGS="$CPU -O2 -ffreestanding -nostdlib -fno-builtin -fno-common -fno-stack-protector \
  -fomit-frame-pointer -Wall -Wextra -Werror -Wno-unused-function -I$P"
clang $CPU -c "$P/start.S" -o "$B/start.o"
OBJS="$B/start.o"
case "${TAMA_SAVE:-rw}" in
  off) SAVE_MODE=0 ;; ro) SAVE_MODE=1 ;; rw) SAVE_MODE=2 ;;
  *) echo "TAMA_SAVE must be off, ro or rw" >&2; exit 2 ;;
esac
echo "   saving: ${TAMA_SAVE:-rw}"
case "${TAMA_USB:-1}" in
  0|1) USB=${TAMA_USB:-1} ;;
  *) echo "TAMA_USB must be 0 or 1" >&2; exit 2 ;;
esac
echo "   usb debug link: $USB"
REV=$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo nogit)
CFLAGS="$CFLAGS ${TAMA_CFLAGS:-} -DTAMA_USB=$USB -DTAMA_BUILD_INFO=\"$REV-save${TAMA_SAVE:-rw}-usb$USB\""
for s in $SRC libc_arm plat_ipod; do
  clang $CFLAGS -c "$OS/$s.c" -o "$B/$s.o"
  OBJS="$OBJS $B/$s.o"
done
if [ "$USB" = 1 ]; then
  for s in dbgcmd dbglink usbcdc usbdev dbgdev crash; do
    clang $CFLAGS -c "$OS/$s.c" -o "$B/$s.o"
    OBJS="$OBJS $B/$s.o"
  done
  clang $CPU -c "$OS/crash_asm.S" -o "$B/crash_asm.o"
  OBJS="$OBJS $B/crash_asm.o"
fi
for s in plat_ipod_save fatfile savestore artfile; do
  clang $CFLAGS -DTAMA_SAVE_MODE=$SAVE_MODE -c "$OS/$s.c" -o "$B/$s.o"
  OBJS="$OBJS $B/$s.o"
done
for s in nand ftl; do
  clang $CFLAGS -Wno-sign-compare -Wno-unused-parameter -c "$OS/$s.c" -o "$B/$s.o"
  llvm-objcopy --rename-section .bss=.ftlbss "$B/$s.o"
  OBJS="$OBJS $B/$s.o"
done
cat > "$B/assets_blob.S" <<EOF
    .section .rodata.assets, "a"
    .balign 4
    .global assets_start, assets_end
assets_start:
    .incbin "$OS/assets.bin"
assets_end:
EOF
clang $CPU -c "$B/assets_blob.S" -o "$B/assets_blob.o"
ld.lld -T "$OS/link_os.ld" $OBJS "$B/assets_blob.o" -o "$B/tama_os.elf"
llvm-objcopy -O binary "$B/tama_os.elf" "$B/tama_os.bin"

python3 - "$B/tama_os.bin" "$B/rockbox.ipod" <<'PY'
import struct, sys
body = open(sys.argv[1], "rb").read()
if len(body) > 8 * 1024 * 1024:
    sys.exit("image over the bootloader's 8 MB limit")
csum = (117 + sum(body)) & 0xFFFFFFFF
open(sys.argv[2], "wb").write(struct.pack(">I4s", csum, b"nn3g") + body)
print(f"wrote {sys.argv[2]}: {len(body) + 8} bytes ({100 * len(body) / (8 << 20):.1f}% of the 8 MiB image limit)")
PY

if [ -f "$OS/tamaart.bin" ]; then
  cp "$OS/tamaart.bin" "$B/TAMAART.BIN"
  echo "wrote $B/TAMAART.BIN: $(wc -c < "$B/TAMAART.BIN" | tr -d ' ') bytes (copy it next to rockbox.ipod; not part of the 8 MiB limit)"
  shasum "$B/rockbox.ipod" "$B/TAMAART.BIN" | sed 's|  .*/|  |'
else
  rm -f "$B/TAMAART.BIN"
  echo "no external art in this bake: rockbox.ipod is all the OS needs"
fi
