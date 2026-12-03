#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
P="$ROOT/payload"; OS="$P/os"
MODE="${1:-run}"; ROOM="${2:-$OS/room.c}"; ITERS="${3:-20}"
ROOM="$(cd "$(dirname "$ROOM")" && pwd)/$(basename "$ROOM")"
OUT="$(mktemp -d "${TMPDIR:-/tmp}/tama_bench_compose.XXXXXX")"
SRC="base lzma gfx assets items save wear petart game audio theme i18n ui_core ui_pet ui_walk ui_home ui_life ui_name ui_menus ui_games ui_catch ui_rhythm ui_catalog ui_catcam os"
FLAGS=(-DTAMA_HOST -O2 -w -I"$P" -I"$OS" -Wno-builtin-macro-redefined '-D__DATE__="Jan  1 2027"' '-D__TIME__="09:00:00"')
clang "${FLAGS[@]}" -Dmain=sim_main -c "$OS/plat_host.c" -o "$OUT/plat_host.o"
clang "${FLAGS[@]}" -DROOM_SRC="\"$ROOM\"" "$HERE/bench_compose.c" $(for s in $SRC dbgcmd dbglink; do echo "$OS/$s.c"; done) "$OUT/plat_host.o" -o "$OUT/bench"
export TAMA_ASSETS="${TAMA_ASSETS:-$OS/assets.bin}" TAMA_ART="${TAMA_ART:-$OS/tamaart.bin}"
"$OUT/bench" "$MODE" "$ITERS"
rm -rf "$OUT"
