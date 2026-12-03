#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OS="$ROOT/payload/os"
mkdir -p "$ROOT/build"
node "$ROOT/tools/gen_items.mjs" --check
clang -DTAMA_HOST -O1 -g -Wall -Wextra -Wno-unused-function -I"$ROOT/payload" -I"$OS" \
  "$HERE/parity.c" "$OS/base.c" "$OS/items.c" "$OS/save.c" "$OS/game.c" -o "$ROOT/build/parity"
TZ=UTC node "$HERE/parity.mjs" "$@"
