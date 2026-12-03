#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$(dirname "$HERE")")"
OUT="${TMPDIR:-/tmp}/tama_usbtest.$$"
clang -DTAMA_HOST -O1 -g -Wall -Wextra -I"$ROOT/payload" -I"$ROOT/payload/os" \
  "$HERE/test_usbcdc.c" "$ROOT/payload/os/usbcdc.c" -o "$OUT"
"$OUT"
rm -f "$OUT"
