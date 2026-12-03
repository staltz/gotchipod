#!/usr/bin/env bash
set -euo pipefail

OUT="${1:-/tmp/ipod-snap.jpg}"
SIZE="${SIZE:-1280x720}"
DEV="${DEV:-0}"
PIXFMT="${PIXFMT:-uyvy422}"
CROP="${CROP:-800:600:240:60}"

rm -f "$OUT"

FILTER=()
if [ -n "$CROP" ]; then
  FILTER=(-vf "crop=$CROP")
fi

ffmpeg -hide_banner -loglevel error \
  -f avfoundation -framerate 30 -video_size "$SIZE" -pixel_format "$PIXFMT" -i "$DEV" \
  "${FILTER[@]}" -frames:v 1 -update 1 -q:v 2 -y "$OUT"

if [ ! -s "$OUT" ]; then
  echo "snap: capture failed" >&2
  exit 1
fi
echo "$OUT"
