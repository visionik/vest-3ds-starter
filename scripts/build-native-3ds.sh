#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERIN_DIR="${VERIN_DIR:-/Users/visionik/Projects/verin}"

mkdir -p "$ROOT/3ds-native/generated"

echo "1. Emitting native armv6k-none-eabihf LLVM IR from game/tunnel3d.verin..."
node "$VERIN_DIR/dist/cli.js" compile "$ROOT/game/tunnel3d.verin" \
  --target llvm --triple armv6k-none-eabihf --mode raw \
  -o "$ROOT/3ds-native/generated/tunnel3d.ll"

echo "2. Compiling tunnel3d.ll -> ARMv6K ELF object via clang..."
clang --target=armv6k-none-eabihf -mcpu=mpcore -mfloat-abi=hard -O2 -Wno-override-module \
  -c "$ROOT/3ds-native/generated/tunnel3d.ll" \
  -o "$ROOT/3ds-native/generated/tunnel3d_llvm.o"

echo "3. Syncing Verin C runtime + 3DS shim..."
cp "$VERIN_DIR/runtime/verin_rt.c" "$VERIN_DIR/runtime/verin_rt.h" "$VERIN_DIR/runtime/verin_sys_3ds.c" "$ROOT/3ds-native/generated/"

echo "4. Linking vest_tunnel3d_native.3dsx in devkitARM Docker..."
docker run --rm --platform linux/amd64 -v "$ROOT:/src" -w /src/3ds-native devkitpro/devkitarm make clean all
ls -lh "$ROOT/3ds-native/vest_tunnel3d_native.3dsx" "$ROOT/3ds/vest_cube3d.3dsx"
