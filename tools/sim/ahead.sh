#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
N="${1:-4}"
OUT="$(mktemp -d "${TMPDIR:-/tmp}/tama_ahead.XXXXXX")"
export TAMA_SIM_DIR="$HERE" TAMA_ASSETS="${TAMA_ASSETS:-$ROOT/payload/os/assets.bin}" TAMA_ART="${TAMA_ART:-$ROOT/payload/os/tamaart.bin}"
for mode in 0 "$N"; do
  mkdir -p "$OUT/$mode"
  (cd "$OUT/$mode" && TAMA_SIM_IDLE=$mode TAMA_SIM_STATS="$OUT/stats$mode" "$ROOT/build/tama_sim" "$HERE/ahead.txt" > /dev/null 2>&1)
  echo "TAMA_SIM_IDLE=$mode: $(cat "$OUT/stats$mode")"
done
bad=0
for f in "$OUT/0"/*.ppm; do cmp -s "$f" "$OUT/$N/$(basename "$f")" || { echo "DIFFERENT: $(basename "$f")"; bad=$((bad + 1)); }; done
if [ "$bad" -eq 0 ]; then echo "OK: $(ls "$OUT/0"/*.ppm | wc -l | tr -d ' ') shots identical with and without composing ahead"; rm -rf "$OUT"; else echo "$bad differences (in $OUT)"; exit 1; fi
