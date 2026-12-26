#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERIN_DIR="${VERIN_DIR:-/Users/visionik/Projects/verin}"

mkdir -p "$ROOT/3ds-arcade2d/generated" "$ROOT/build"

echo "1. Generating assets & compiling game/arcade2d.verin -> armv6k-none-eabihf LLVM IR..."
node "$ROOT/scripts/gen-assets.mjs"
node "$VERIN_DIR/dist/cli.js" check "$ROOT/game/arcade2d.verin"
node "$VERIN_DIR/dist/cli.js" verify "$ROOT/game/arcade2d.verin" --depth 8 --max-states 500 --allow-partial
node "$VERIN_DIR/dist/cli.js" compile "$ROOT/game/arcade2d.verin" \
  --target llvm --triple armv6k-none-eabihf --mode raw \
  -o "$ROOT/3ds-arcade2d/generated/arcade2d.ll"

echo "2. Compiling arcade2d.ll -> ARMv6K ELF object via clang..."
clang --target=armv6k-none-eabihf -mcpu=mpcore -mfloat-abi=hard -O2 -Wno-override-module \
  -c "$ROOT/3ds-arcade2d/generated/arcade2d.ll" \
  -o "$ROOT/3ds-arcade2d/generated/arcade2d_llvm.o"

echo "3. Syncing Verin C runtime + 3DS shim..."
cp "$VERIN_DIR/runtime/verin_rt.c" "$VERIN_DIR/runtime/verin_rt.h" "$VERIN_DIR/runtime/verin_sys_3ds.c" "$ROOT/3ds-arcade2d/generated/"

echo "4. Linking vest_arcade2d_native.3dsx in devkitARM Docker..."
docker run --rm --platform linux/amd64 -v "$ROOT:/src" -w /src/3ds-arcade2d devkitpro/devkitarm make clean all

echo "5. Packaging vest_arcade2d.cia..."
sed -e 's/Vest Tunnel Runner/Vest Star Catcher 2D/g' \
    -e 's/CTR-H-VSTR/CTR-H-VS2D/g' \
    -e 's/0xF5A12/0xF5A13/g' "$ROOT/3ds/app.rsf" > "$ROOT/build/arcade2d.rsf"

docker run --rm --platform linux/amd64 -v "$ROOT:/src" -w /src ubuntu:24.04 sh -c '
  /src/tools/bin/bannertool-linux makesmdh -s "Vest Star Catcher 2D" -l "Vest 3DS Star Catcher 2D" -p "Viz" -i /src/assets/icon.png -o /src/build/icon2d.icn &&
  /src/tools/bin/bannertool-linux makebanner -i /src/assets/banner.png -a /src/assets/banner.wav -o /src/build/banner2d.bnr
'
"$ROOT/tools/bin/makerom" -f cia -o "$ROOT/build/vest_arcade2d.cia" -rsf "$ROOT/build/arcade2d.rsf" -target t -exefslogo \
  -elf "$ROOT/3ds-arcade2d/vest_arcade2d_native.elf" -icon "$ROOT/build/icon2d.icn" -banner "$ROOT/build/banner2d.bnr"

ls -lh "$ROOT/3ds-arcade2d/vest_arcade2d_native.3dsx" "$ROOT/build/vest_arcade2d.cia"
