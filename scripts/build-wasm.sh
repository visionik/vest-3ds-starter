#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERIN_CLI="${VERIN_CLI:-/Users/visionik/Projects/verin/dist/cli.js}"
VERIN_RT_WASM="${VERIN_RT_WASM:-/Users/visionik/Projects/verin/runtime/verin_rt.wasm}"

mkdir -p "$ROOT/build" "$ROOT/3ds/generated"

echo "0. Generating procedural PNG textures and sprites.t3s..."
node "$ROOT/scripts/gen-assets.mjs"

echo "1. Converting assets/pyramid.obj -> 3ds/generated/pyramid_mesh.h..."
node "$ROOT/scripts/obj2c.mjs" "$ROOT/assets/pyramid.obj" "$ROOT/3ds/generated/pyramid_mesh.h" kPyramidVerts

echo "2. Checking and compiling game/tunnel3d.verin -> build/cube3d.wasm..."
node "$VERIN_CLI" check "$ROOT/game/tunnel3d.verin"
node "$VERIN_CLI" compile "$ROOT/game/tunnel3d.verin" --target wasm-rt --mode raw -o "$ROOT/build/cube3d.wasm"
cp "$VERIN_RT_WASM" "$ROOT/build/verin_rt.wasm"

echo "3. Checking for wasm2c..."
if command -v wasm2c >/dev/null 2>&1; then
  wasm2c "$ROOT/build/verin_rt.wasm" -o "$ROOT/3ds/generated/verin_rt_wasm.c" -n verin_rt
  wasm2c "$ROOT/build/cube3d.wasm"   -o "$ROOT/3ds/generated/cube3d_wasm.c"   -n cube3d
  WABT_PREFIX="$(brew --prefix wabt)"
  cp "$WABT_PREFIX/share/wabt/wasm2c/"* "$ROOT/3ds/generated/"
  cp "$WABT_PREFIX/include/wasm-rt"*.h "$ROOT/3ds/generated/" 2>/dev/null || true
  echo "Generated 3ds/generated/{verin_rt_wasm,cube3d_wasm}.{c,h} + wasm-rt runtime."
else
  echo "wasm2c not installed yet (install with: brew install wabt)."
fi
