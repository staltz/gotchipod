#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OS="$ROOT/payload/os"
mkdir -p "$ROOT/build"
clang -DTAMA_HOST -O1 -g -Wall -Wextra -Wno-sign-compare -Wno-unused-parameter -Wno-unused-function \
  -I"$ROOT/payload" "$HERE/harness.c" "$HERE/nand_mock.c" "$OS/fatfile.c" "$OS/artfile.c" "$OS/savestore.c" "$OS/base.c" \
  -o "$ROOT/build/savetest"
echo "built $ROOT/build/savetest"
