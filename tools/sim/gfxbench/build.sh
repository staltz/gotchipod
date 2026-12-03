#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; R="$(cd "$HERE/../../.." && pwd)"
GFX="$1"; OUT="$2"; shift 2
export PATH="/opt/homebrew/opt/llvm/bin:$PATH"
FILES=""; for s in base lzma assets items save wear petart game room audio theme i18n ui_core ui_pet ui_walk ui_home ui_life ui_name ui_menus ui_games ui_catch ui_rhythm ui_catalog ui_catcam os dbgcmd dbglink; do FILES="$FILES $R/payload/os/$s.c"; done
F=(-DTAMA_HOST -O2 -fno-vectorize -fno-slp-vectorize -g -w -I"$R/payload" -I"$R/payload/os" -Wno-builtin-macro-redefined '-D__DATE__="Jan  1 2027"' '-D__TIME__="09:00:00"')
clang "${F[@]}" -Dmain=sim_main_unused -c "$R/payload/os/plat_host.c" -o "$OUT.plat.o"
clang "${F[@]}" "$@" $FILES "$GFX" "$OUT.plat.o" "$HERE/bench.c" -o "$OUT"
rm -f "$OUT.plat.o"
