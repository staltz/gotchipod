#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
cd "$ROOT"

fail() { echo "make_release: $*" >&2; exit 1; }

[ "$(uname -s)" = "Darwin" ] || fail "the bundle contains a macOS mks5lboot, so build it on a Mac"
ARCH="$(uname -m)"

GAME_IMG=build/os/rockbox.ipod
GAME_ART=build/os/TAMAART.BIN
BOOT=vendor/rockbox/bootloader-ipodnano3g.ipod
TOOL=build/rockbox/mks5lboot

[ -f "$GAME_IMG" ] && [ -f "$GAME_ART" ] || fail "the game is not built (missing $GAME_IMG or $GAME_ART). Run ./tools/build_os.sh first."
if grep -aEq 'tama-os [^ ]*-usb1' "$GAME_IMG"; then
  fail "$GAME_IMG was built with TAMA_USB=1 (USB debug link enabled). Rebuild with ./tools/build_os.sh first."
fi
[ -f "$BOOT" ] || fail "missing $BOOT"
if [ ! -x "$TOOL" ]; then
  echo "make_release: building mks5lboot first (tools/build_mks5lboot.sh)"
  ./tools/build_mks5lboot.sh >/dev/null
fi
[ -x "$TOOL" ] || fail "mks5lboot is missing ($TOOL)"

VERSION="$(git describe --tags --always --dirty 2>/dev/null || echo unknown)"
NAME="gotchipod-$VERSION-macos-$ARCH"
OUT="dist/$NAME"

rm -rf "$OUT" "$OUT.zip"
mkdir -p "$OUT/bundle" "$OUT/tools/installer" "$OUT/vendor/rockbox"

cp install "$OUT/install"
cp tools/installer/*.py "$OUT/tools/installer/"
cp tools/tama.py "$OUT/tools/tama.py"
cp "$GAME_IMG" "$GAME_ART" "$OUT/bundle/"
cp "$BOOT" "$OUT/bundle/"
cp "$TOOL" "$OUT/bundle/mks5lboot"
cp LICENSE "$OUT/LICENSE"
cp THIRD_PARTY_LICENSES.md "$OUT/THIRD_PARTY_LICENSES.md"
cp vendor/rockbox/README.md "$OUT/vendor/rockbox/README.md"
chmod 755 "$OUT/install" "$OUT/bundle/mks5lboot"

SOURCE_URL="${SOURCE_URL:-$(git remote get-url origin 2>/dev/null | sed -E 's|^git@github\.com:|https://github.com/|; s|\.git$||' || true)}"
cat > "$OUT/SOURCE.txt" <<EOF
GotchiPod ($VERSION) is free software licensed under the GNU General Public
License, version 2 or later (see LICENSE and THIRD_PARTY_LICENSES.md).

Corresponding source code:
  GotchiPod: ${SOURCE_URL:-see the repository from which you downloaded this release}
  Rockbox (bootloader-ipodnano3g.ipod and mks5lboot):
    https://github.com/Rockbox/rockbox/tree/4b1a197304df1ee05f2dd59432fb726adae66d9b
    (see vendor/rockbox/README.md for rebuild instructions)
EOF

python3 - "$OUT/bundle" "$VERSION" <<'PY'
import hashlib, json, os, sys, time
d, version = sys.argv[1], sys.argv[2]
files = {}
for name in sorted(os.listdir(d)):
    if name == "manifest.json":
        continue
    h = hashlib.sha256()
    with open(os.path.join(d, name), "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    files[name] = {"sha256": h.hexdigest(), "size": os.path.getsize(os.path.join(d, name))}
with open(os.path.join(d, "manifest.json"), "w") as f:
    json.dump({"format": 1, "version": version, "built": time.strftime("%Y-%m-%dT%H:%M:%S%z"), "files": files}, f, indent=2)
    f.write("\n")
PY

(cd dist && zip -qr -y "$NAME.zip" "$NAME")

echo "$OUT"
echo "dist/$NAME.zip ($(du -h "dist/$NAME.zip" | cut -f1))"
