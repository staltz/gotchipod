#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SIM="$ROOT/build/tama_sim"
ART="$ROOT/payload/os/tamaart.bin"
D="$(mktemp -d "${TMPDIR:-/tmp}/tama_art.XXXXXX")"
export TAMA_ASSETS="$ROOT/payload/os/assets.bin"
[ -f "$ART" ] || { echo "no $ART: bake first"; exit 2; }
cat > "$D/s.txt" <<'S'
wait 600
press center
wait 800
press center
wait 5200
press center
wait 1500
pet 0 2 0
wear out_sailor
wear hat_beanie
wait 1500
art
S
want() {
  local out
  out="$(cd "$D" && TAMA_ART="$2" "$SIM" "$D/s.txt" 2>&1 | grep '^art:' || true)"
  if ! printf '%s\n' "$out" | grep -q "^art: $3"; then echo "FAIL: $1: expected 'art: $3', got '$out'"; exit 1; fi
  echo "ok: $1 ($out)"
}
python3 -I - "$ART" "$D" "$ROOT/payload/os/assets_gen.h" <<'PY'
import struct, sys, re
art = open(sys.argv[1], 'rb').read()
d = sys.argv[2]
open(d + '/trunc.bin', 'wb').write(art[:len(art) // 2])
b = bytearray(art); b[12] ^= 1; open(d + '/build.bin', 'wb').write(b)
b = bytearray(art); b[0] = ord('X'); open(d + '/magic.bin', 'wb').write(b)
b = bytearray(art); b[24] ^= 1; open(d + '/hcrc.bin', 'wb').write(b)
gid = int(re.search(r'G_WEAR_OUTFIT_OUT_SAILOR_DOG_ADULT = (\d+)', open(sys.argv[3]).read()).group(1))
n = struct.unpack_from('<I', art, 16)[0]
for i in range(n):
    g, off, cs, crc = struct.unpack_from('<IIII', art, 32 + 16 * i)
    if g == gid:
        b = bytearray(art); b[off + cs // 2] ^= 0x40; open(d + '/stream.bin', 'wb').write(b)
PY
want "intact file is used" "$ART" "Art file ok"
want "missing file" none "Art file: file not found"
want "no such path" "$D/nope.bin" "Art file: file not found"
want "truncated file" "$D/trunc.bin" "Art file: wrong size"
want "stale file (other build id)" "$D/build.bin" "Art file: for another build"
want "not an art file" "$D/magic.bin" "Art file: not an art file"
want "damaged header" "$D/hcrc.bin" "Art file: damaged header"
want "one damaged stream: only that group is dropped" "$D/stream.bin" "Art file ok (.*1 failed reads"
echo "OK: art file fallbacks"
rm -rf "$D"
