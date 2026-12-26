#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERIN_DIR="${VERIN_DIR:-/Users/visionik/Projects/verin}"

mkdir -p "$ROOT/3ds-arcade2d/generated" "$ROOT/build"

echo "1. Verifying & compiling game/invaders2d.verin -> armv6k-none-eabihf LLVM IR + browser WASM..."
node "$ROOT/scripts/gen-assets.mjs"
node "$VERIN_DIR/dist/cli.js" check "$ROOT/game/invaders2d.verin"
node "$VERIN_DIR/dist/cli.js" verify "$ROOT/game/invaders2d.verin" --depth 8 --max-states 500 --allow-partial
node "$VERIN_DIR/dist/cli.js" compile "$ROOT/game/invaders2d.verin" --target wasm-rt --mode raw -o "$ROOT/build/invaders2d.wasm"
node "$VERIN_DIR/dist/cli.js" compile "$ROOT/game/invaders2d.verin" \
  --target llvm --triple armv6k-none-eabihf --mode raw \
  -o "$ROOT/3ds-arcade2d/generated/arcade2d.ll"

echo "2. Compiling invaders2d LLVM IR -> ARMv6K ELF object via clang..."
clang --target=armv6k-none-eabihf -mcpu=mpcore -mfloat-abi=hard -O2 -Wno-override-module \
  -c "$ROOT/3ds-arcade2d/generated/arcade2d.ll" \
  -o "$ROOT/3ds-arcade2d/generated/arcade2d_llvm.o"

cp "$VERIN_DIR/runtime/verin_rt.c" "$VERIN_DIR/runtime/verin_rt.h" "$VERIN_DIR/runtime/verin_sys_3ds.c" "$ROOT/3ds-arcade2d/generated/"

echo "3. Linking vest_invaders2d_native.3dsx in devkitARM Docker..."
docker run --rm --platform linux/amd64 -v "$ROOT:/src" -w /src/3ds-arcade2d devkitpro/devkitarm make clean all
cp "$ROOT/3ds-arcade2d/vest_arcade2d_native.3dsx" "$ROOT/build/vest_invaders2d_native.3dsx"
cp "$ROOT/3ds-arcade2d/vest_arcade2d_native.elf"  "$ROOT/build/vest_invaders2d_native.elf"

echo "4. Packaging vest_invaders2d.cia..."
sed -e 's/Vest Tunnel Runner/Vest Space Invaders/g' \
    -e 's/CTR-H-VSTR/CTR-H-VSIV/g' \
    -e 's/0xF5A12/0xF5A14/g' "$ROOT/3ds/app.rsf" > "$ROOT/build/invaders2d.rsf"

docker run --rm --platform linux/amd64 -v "$ROOT:/src" -w /src ubuntu:24.04 sh -c '
  /src/tools/bin/bannertool-linux makesmdh -s "Vest Space Invaders" -l "Vest 3DS Space Invaders 2D" -p "Viz" -i /src/assets/icon.png -o /src/build/icon_inv.icn &&
  /src/tools/bin/bannertool-linux makebanner -i /src/assets/banner.png -a /src/assets/banner.wav -o /src/build/banner_inv.bnr
'
"$ROOT/tools/bin/makerom" -f cia -o "$ROOT/build/vest_invaders2d.cia" -rsf "$ROOT/build/invaders2d.rsf" -target t -exefslogo \
  -elf "$ROOT/build/vest_invaders2d_native.elf" -icon "$ROOT/build/icon_inv.icn" -banner "$ROOT/build/banner_inv.bnr"

ls -lh "$ROOT/build/invaders2d.wasm" "$ROOT/build/vest_invaders2d_native.3dsx" "$ROOT/build/vest_invaders2d.cia"
