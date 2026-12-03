#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
SIM="$ROOT/build/tama_sim"
D="$(mktemp -d "${TMPDIR:-/tmp}/tama_save.XXXXXX")"
export TAMA_ASSETS="$ROOT/payload/os/assets.bin" TAMA_SAVE="$D/save.bin"
printf 'wait 3000\npress center\nfps off\nwait 6500\nstate\n' > "$D/a.txt"
printf 'state\nfps\nvolume\ndev\nclicker\n' > "$D/b.txt"
printf 'wait 3000\npress center\nfps on\nwait 6500\nstate\n' > "$D/c.txt"
TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/a.txt" | tee "$D/a.out"
ls -l "$D/save.bin" | awk '{print "save file: " $5 " bytes"}'
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | tee "$D/b.out"
pa="$(sed -n 's/.*| \([a-z]* [a-z]*\) coat.*/\1/p' "$D/a.out")"
pb="$(sed -n 's/.*| \([a-z]* [a-z]*\) coat.*/\1/p' "$D/b.out")"
[ -n "$pa" ] && [ "$pa" = "$pb" ] || { echo "FAIL: pet differs ($pa / $pb)"; exit 1; }
grep -q 'resumed=1 away=305' "$D/b.out" || { echo "FAIL: not resumed with the expected time away"; exit 1; }
grep -q '^fps off' "$D/b.out" && grep -q '^volume 4' "$D/b.out" && grep -q '^dev off' "$D/b.out" && grep -q '^clicker on' "$D/b.out" || { echo "FAIL: the default settings (fps off, volume 4, dev off, clicker on) did not survive"; exit 1; }
TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/c.txt" > /dev/null
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q '^fps on' || { echo "FAIL: the FPS counter was not saved"; exit 1; }
for v in 2 0 5 1 3; do
  rm -f "$D/save.bin"
  printf 'wait 3000\npress center\nvolume %s\ndev on\nwait 6500\nstate\n' "$v" > "$D/d.txt"
  TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/d.txt" > /dev/null
  TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b4.out"
  grep -q "^volume $v\$" "$D/b4.out" && grep -q '^dev on' "$D/b4.out" && grep -q '^fps off' "$D/b4.out" && grep -q '^clicker on' "$D/b4.out" || { echo "FAIL: volume $v with the Developer row unlocked was not saved (the clicker stays on at any volume)"; exit 1; }
done
rm -f "$D/save.bin"
printf 'wander off\nwait 600\npress center\nwait 800\npress center\nwait 5200\npress center\nwait 1500\nname Mochi\nwait 500\npress menu\nwait 700\nwheel 1\npress center\nwait 700\npress center\nwait 300\nwheel -3\npress center\nwait 300\nwheel 1\npress center\nwait 300\npress next\nwait 200\npress next\nwait 200\npress next\nwait 6500\nstate\n' > "$D/e.txt"
TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/e.txt" > /dev/null
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b5.out"
grep -q '^volume 1$' "$D/b5.out" && grep -q '^dev on' "$D/b5.out" && grep -q '^clicker off' "$D/b5.out" || { echo "FAIL: Volume, Clicker off and the Developer unlock did not survive through the buttons"; cat "$D/b5.out"; exit 1; }
cp "$D/save.bin" "$D/cur_noclick.bin"
printf 'wait 3000\npress center\nclicker off\nwait 6500\nstate\n' > "$D/h.txt"
rm -f "$D/save.bin"; TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/h.txt" > /dev/null
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b8.out"
grep -q '^volume 4$' "$D/b8.out" && grep -q '^clicker off' "$D/b8.out" || { echo "FAIL: Clicker off at volume 4 was not saved"; cat "$D/b8.out"; exit 1; }
printf 'wait 3000\npress center\nvolume 0\nwait 6500\nstate\n' > "$D/h.txt"
rm -f "$D/save.bin"; TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/h.txt" > /dev/null
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b8.out"
grep -q '^volume 0$' "$D/b8.out" && grep -q '^clicker on' "$D/b8.out" || { echo "FAIL: Clicker on at volume 0 was not saved"; cat "$D/b8.out"; exit 1; }
old() {
  python3 - "$1" "$2" "$3" "$4" "$5" "$6" "$(grep -c '^    { "[a-z_]*", ".*", CAT_' "$ROOT/payload/os/items_gen.h")" <<'PY'
import sys
ver, src, dst, sp, coat, spirit, nit = int(sys.argv[1]), sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6]), int(sys.argv[7])
b = bytearray(open(src, 'rb').read())
assert b[:3] == b'TG\x05' and b[19] & 1 == 0, 'unexpected save layout'
i = 20 + (nit + 7) // 8 + 11
assert b[i] == 1, 'no pet in the save'
if sp >= 0: b[i + 1] = sp; b[i + 2] = coat
n = b[i + 6]
sx = i + 7 + n + 8 + 15
if ver >= 3:
    b[sx:sx + 3] = (spirit * 1000).to_bytes(3, 'little')
else:
    del b[sx:sx + 3]
    ln = (b[3] | b[4] << 8) - 3
    b[3] = ln & 0xFF; b[4] = ln >> 8
if ver < 5:
    b[2] = ver
    b[5] &= ~0x40
if ver < 4:
    b[5] = (1 if b[5] >> 3 & 7 else 0) | (b[5] & 6)
c = 0xFFFF
for x in b[:-2]:
    c ^= x << 8
    for _ in range(8): c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
b[-2:] = bytes([c & 0xFF, c >> 8])
open(dst, 'wb').write(b)
PY
}
rm -f "$D/save.bin"
TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/a.txt" > /dev/null
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > /dev/null
cp "$D/save.bin" "$D/cur.bin"
old 4 "$D/cur.bin" "$D/save.bin" -1 0 10
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q 'needs=[0-9]*/[0-9]*/[0-9]*/[0-9]*/[0-9]*/10 ' || { echo "FAIL: the Spirit need was not saved"; exit 1; }
old 3 "$D/cur.bin" "$D/save.bin" -1 0 10
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b6.out"
grep -q 'needs=[0-9]*/[0-9]*/[0-9]*/[0-9]*/[0-9]*/10 ' "$D/b6.out" && grep -q '^volume 4$' "$D/b6.out" && grep -q '^dev off' "$D/b6.out" && grep -q '^fps off' "$D/b6.out" || { echo "FAIL: a version 3 save with sound on did not become volume 4"; cat "$D/b6.out"; exit 1; }
printf 'wait 3000\npress center\nvolume 0\nfps on\ndev on\nwait 6500\nstate\n' > "$D/f.txt"
TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/f.txt" > /dev/null
cp "$D/save.bin" "$D/cur_off.bin"
old 3 "$D/cur_off.bin" "$D/save.bin" -1 0 10
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b7.out"
grep -q '^volume 0$' "$D/b7.out" && grep -q '^dev off' "$D/b7.out" && grep -q '^fps on' "$D/b7.out" || { echo "FAIL: a version 3 save with sound off did not become volume 0 (fps kept, dev off)"; cat "$D/b7.out"; exit 1; }
printf 'wait 3000\npress center\nvolume 3\nwait 6500\nstate\n' > "$D/g.txt"
TAMA_RTC="2027-01-01 09:00:30" "$SIM" "$D/g.txt" > /dev/null
old 3 "$D/save.bin" "$D/save.bin" -1 0 10
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q '^volume 4$' || { echo "FAIL: a version 3 save of a quieter pet did not read as sound on"; exit 1; }
old 4 "$D/cur_noclick.bin" "$D/save.bin" -1 0 10
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b9.out"
grep -q '^volume 1$' "$D/b9.out" && grep -q '^clicker on' "$D/b9.out" && grep -q '^dev on' "$D/b9.out" || { echo "FAIL: a version 4 save at volume 1 did not read as Clicker on"; cat "$D/b9.out"; exit 1; }
old 4 "$D/cur_off.bin" "$D/save.bin" -1 0 10
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b9.out"
grep -q '^volume 0$' "$D/b9.out" && grep -q '^clicker off' "$D/b9.out" || { echo "FAIL: a version 4 save at volume 0 did not read as Clicker off"; cat "$D/b9.out"; exit 1; }
old 2 "$D/cur.bin" "$D/save.bin" -1 0 0
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | tee "$D/b2.out" | grep -q 'needs=[0-9]*/[0-9]*/[0-9]*/[0-9]*/[0-9]*/80 ' || { echo "FAIL: a version 2 save did not get Spirit 80"; exit 1; }
cp "$D/cur.bin" "$D/save.bin"
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" > "$D/b3.out"
[ "$(sed -n 's/.*\(| .* needs=[0-9]*\/[0-9]*\/[0-9]*\/[0-9]*\/[0-9]*\)\/.*bond.*/\1/p' "$D/b2.out")" = "$(sed -n 's/.*\(| .* needs=[0-9]*\/[0-9]*\/[0-9]*\/[0-9]*\/[0-9]*\)\/.*bond.*/\1/p' "$D/b3.out")" ] || { echo "FAIL: a version 2 save lost something"; exit 1; }
old 1 "$D/cur.bin" "$D/save.bin" 2 0 0
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q '| parrot scarlet coat' || { echo "FAIL: version 1 penguin did not become a parrot"; exit 1; }
old 1 "$D/cur.bin" "$D/save.bin" 5 1 0
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q '| squirrel grey coat' || { echo "FAIL: version 1 grey cat did not become a grey squirrel"; exit 1; }
old 1 "$D/cur.bin" "$D/save.bin" 0 1 0
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q 'resumed=0' || { echo "FAIL: a version 1 save with a coat out of range was accepted"; exit 1; }
cp "$D/cur.bin" "$D/save.bin"
printf '\377' | dd of="$D/save.bin" bs=1 seek=20 conv=notrunc 2>/dev/null
TAMA_RTC="2027-01-01 17:30:00" "$SIM" "$D/b.txt" | grep -q 'resumed=0' || { echo "FAIL: corrupt save was accepted"; exit 1; }
echo "OK: save, resume, volume / Clicker / Developer row / FPS counter settings (version 5) and their migration from versions 4 and 3, Spirit and its migration from version 2, old-cast migration and corrupt-save rejection"
rm -rf "$D"
