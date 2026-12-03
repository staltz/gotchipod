#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SIM="$ROOT/build/tama_sim"
SCRIPTS="regression.txt coats.txt wear.txt views.txt petart.txt spirit.txt devmode.txt"
[ -x "$SIM" ] || { echo "no $SIM: run tools/build_os.sh first" >&2; exit 2; }

if [ "${1:-}" = ref ]; then
  [ -n "${2:-}" ] || { echo "usage: $0 ref DIR" >&2; exit 2; }
  OUT="$2"; MODE=ref
else
  [ -n "${1:-}" ] || { echo "usage: $0 [ref] DIR" >&2; exit 2; }
  REF="$1"; OUT="$(mktemp -d "${TMPDIR:-/tmp}/tama_check.XXXXXX")"; MODE=cmp
fi
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
export TAMA_SIM_DIR="$HERE"
export TAMA_ASSETS="${TAMA_ASSETS:-$ROOT/payload/os/assets.bin}"
export TAMA_ART="${TAMA_ART:-$ROOT/payload/os/tamaart.bin}"
: > "$OUT/sim.log"
for sc in $SCRIPTS; do
  (cd "$OUT" && "$SIM" "$HERE/$sc") >> "$OUT/sim.log" 2>&1 || { cat "$OUT/sim.log"; echo "simulator failed" >&2; exit 1; }
done
(cd "$OUT" && TAMA_ART=none "$SIM" "$HERE/noart.txt") > "$OUT/noart.log" 2>&1 || { cat "$OUT/noart.log"; echo "simulator failed without the art file" >&2; exit 1; }
grep -q "^art: Art file: file not found" "$OUT/noart.log" || { cat "$OUT/noart.log"; echo "fallback check: the simulator did not report the art file as missing" >&2; exit 1; }
n=$(ls "$OUT"/*.ppm | wc -l | tr -d ' ')
if [ "$MODE" = ref ]; then
  echo "stored $n frames in $OUT"
  exit 0
fi
bad=0
for f in "$REF"/*.ppm; do
  b="$(basename "$f")"
  if [ ! -f "$OUT/$b" ] || ! cmp -s "$f" "$OUT/$b"; then echo "DIFFERENT: $b"; bad=$((bad + 1)); fi
done
cmp -s "$REF/sim.log" "$OUT/sim.log" || { echo "DIFFERENT: sim.log"; bad=$((bad + 1)); }
if [ "$bad" -eq 0 ]; then echo "OK: $n frames identical to $REF"; rm -rf "$OUT"; else echo "$bad differences (frames in $OUT)"; exit 1; fi
