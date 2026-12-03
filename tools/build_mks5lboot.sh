#!/usr/bin/env bash
set -euo pipefail

ROCKBOX_URL="${ROCKBOX_URL:-https://github.com/Rockbox/rockbox.git}"
ROCKBOX_COMMIT=4b1a197304df1ee05f2dd59432fb726adae66d9b

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
OUT="$ROOT/build/rockbox"
SRC="$OUT/src"

mkdir -p "$OUT"
if [ ! -d "$SRC/.git" ]; then
  git clone --quiet --filter=blob:none --no-checkout "$ROCKBOX_URL" "$SRC"
fi
git -C "$SRC" fetch --quiet --filter=blob:none origin "$ROCKBOX_COMMIT" 2>/dev/null || true
git -C "$SRC" sparse-checkout set --no-cone /utils/mks5lboot/ /utils/libtools.make /tools/version.sh
git -C "$SRC" -c advice.detachedHead=false checkout --quiet --detach "$ROCKBOX_COMMIT"

CC="${CC:-$(command -v clang || command -v gcc)}"
make -C "$SRC/utils/mks5lboot" --no-print-directory CC="$CC" > "$OUT/build.log" 2>&1 \
  || { cat "$OUT/build.log" >&2; exit 1; }
cp "$SRC/utils/mks5lboot/mks5lboot" "$OUT/mks5lboot"

"$OUT/mks5lboot" --mkdfu-uninst ipodnano3g "$OUT/check-uninst.dfu" >/dev/null
rm -f "$OUT/check-uninst.dfu"
echo "$OUT/mks5lboot"
