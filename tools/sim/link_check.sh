#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SIM="$ROOT/build/tama_sim"
TAMA="$ROOT/tools/tama.py"
[ -x "$SIM" ] || { echo "no $SIM: run tools/build_os.sh first" >&2; exit 2; }
W="$(mktemp -d "${TMPDIR:-/tmp}/tama_link.XXXXXX")"
export TAMA_SIM_DIR="$HERE"
export TAMA_ASSETS="${TAMA_ASSETS:-$ROOT/payload/os/assets.bin}"
export TAMA_ART="${TAMA_ART:-$ROOT/payload/os/tamaart.bin}"
cd "$W"
"$SIM" --serve > "$W/serve.log" 2>&1 &
SPID=$!
trap 'kill $SPID 2>/dev/null || true; rm -rf "$W"' EXIT
PORT=""
for _ in $(seq 1 100); do
  PORT="$(sed -n 's/^serving on \(\/dev\/[^ ]*\).*/\1/p' "$W/serve.log" | head -1)"
  [ -n "$PORT" ] && break
  sleep 0.1
done
[ -n "$PORT" ] || { cat "$W/serve.log"; echo "the simulator did not report a port" >&2; exit 1; }
T() { python3 "$TAMA" --port "$PORT" "$@"; }
fail() { echo "FAIL: $*" >&2; exit 1; }

T ping | grep -q tama-os || fail "ping"
T version | grep -q "tama-os" || fail "version"
T state | grep -q "t=" || fail "state"
T perf | grep -q . || fail "perf"
T press C >/dev/null || fail "press"
T wheel 3 >/dev/null || fail "wheel"
T hold C 200 >/dev/null || fail "hold"

T shot "$W/a.png" | grep -q "153600 bytes" || fail "shot size"
python3 - "$W/a.png" <<'PY' || fail "the PNG is not a 320x240 image"
import struct, sys, zlib
d = open(sys.argv[1], "rb").read()
assert d[:8] == b"\x89PNG\r\n\x1a\n"
w, h = struct.unpack(">II", d[16:24])
assert (w, h) == (320, 240)
PY

cat > "$W/s.txt" <<'EOF'
# comment
coins 123
wait 100
press M
state
EOF
T script "$W/s.txt" | grep -q "coins=123" || fail "script"

if T cmd nosuchcommand >/dev/null 2>"$W/err"; then fail "unknown command was not an error"; fi
grep -q "unknown command" "$W/err" || fail "error text"
T ping | grep -q tama-os || fail "ping after error"

python3 - "$W/img.ipod" <<'PY'
import os, struct, sys
body = os.urandom(300000)
csum = (117 + sum(body)) & 0xFFFFFFFF
open(sys.argv[1], "wb").write(struct.pack(">I4s", csum, b"nn3g") + body)
PY
T run --no-wait "$W/img.ipod" | grep -q "crc .* ok" || fail "run upload"
T ping | grep -q tama-os || fail "ping after run"
python3 - "$W/img.ipod" "$W/bad.ipod" <<'PY'
import sys
d = bytearray(open(sys.argv[1], "rb").read()); d[100] ^= 1
open(sys.argv[2], "wb").write(d)
PY
if T run --no-wait "$W/bad.ipod" >/dev/null 2>&1; then fail "a bad image was accepted"; fi
echo "link check: OK"
