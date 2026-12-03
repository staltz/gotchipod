#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TMPDIR:-/tmp}/tama_bench_blit.$$"
mkdir -p "$OUT"
clang -DTAMA_HOST -O2 -I"$ROOT/payload" "$HERE/bench_blit.c" "$ROOT/payload/os/base.c" -lm -o "$OUT/bench"
"$OUT/bench" "${1:-run}" "${2:-3000}"
rm -rf "$OUT"
