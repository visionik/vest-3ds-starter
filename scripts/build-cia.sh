#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ELF="${1:-$ROOT/3ds-native/vest_tunnel3d_native.elf}"
OUT_CIA="${2:-$ROOT/build/vest_tunnel3d.cia}"

MAKEROM="${MAKEROM:-$ROOT/tools/bin/makerom}"
if [ ! -x "$MAKEROM" ]; then MAKEROM="$(command -v makerom || true)"; fi
if [ -z "$MAKEROM" ]; then
  echo "makerom not found. Install from https://github.com/3DSGuy/Project_CTR/releases"
  exit 1
fi

mkdir -p "$ROOT/build"

# Run bannertool natively if available, else via Docker using tools/bin/bannertool-linux
if command -v bannertool >/dev/null 2>&1; then
  bannertool makesmdh -s "Vest Tunnel Runner" -l "Vest 3DS Stereoscopic Tunnel Runner" -p "Viz" -i "$ROOT/assets/icon.png" -o "$ROOT/build/icon.icn"
  bannertool makebanner -i "$ROOT/assets/banner.png" -a "$ROOT/assets/banner.wav" -o "$ROOT/build/banner.bnr"
elif [ -x "$ROOT/tools/bin/bannertool-linux" ]; then
  docker run --rm --platform linux/amd64 -v "$ROOT:/src" -w /src ubuntu:24.04 sh -c '
    /src/tools/bin/bannertool-linux makesmdh -s "Vest Tunnel Runner" -l "Vest 3DS Stereoscopic Tunnel Runner" -p "Viz" -i /src/assets/icon.png -o /src/build/icon.icn &&
    /src/tools/bin/bannertool-linux makebanner -i /src/assets/banner.png -a /src/assets/banner.wav -o /src/build/banner.bnr
  '
else
  echo "bannertool not found. Install from https://github.com/carstene1ns/3ds-bannertool/releases"
  exit 1
fi

"$MAKEROM" -f cia -o "$OUT_CIA" -rsf "$ROOT/3ds/app.rsf" -target t -exefslogo \
  -elf "$ELF" -icon "$ROOT/build/icon.icn" -banner "$ROOT/build/banner.bnr"
ls -lh "$OUT_CIA"
