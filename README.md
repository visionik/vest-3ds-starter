# vest-3ds-starter

Dual-target (**Nintendo 3DS** + **Browser**) stereoscopic 3D game starter written in **Vest** (`vest-lang/vest`).

Includes **Vest 3DS Tunnel Runner**, a playable 3-lane stereoscopic 3D game with:
* Formally verified Vest statechart (`title -> playing <-> paused -> gameover`) with invariants (`lives >= 0`, `player_lane in [-1, 1]`, `score >= 0`, `best_score >= score`).
* **Native ARMv6K LLVM** compilation (`--target llvm --triple armv6k-none-eabihf`, `278 KB` `.3dsx`, `275 KB` `.cia`) AND **`wasm2c`** fallback (`317 KB` `.3dsx`) AND **Browser WebAssembly** dual-screen preview.
* PICA200 vertex shader with directional lighting and linear view-space depth fog (`3ds/source/vshader.v.pica`).
* Procedural scrolling stereoscopic 3D tunnel arch rings, `.obj` pyramid + textured cube meshes (`tex3ds` `.t3x`), rotating `citro2d` sprite badge, bottom-screen touch lane pads, `ndsp` PCM16 audio, and persistent high scores (`sdmc:/3ds/vest_tunnel3d/save.bin` on 3DS, `localStorage` in browser).

## Quick Start

```bash
# 1. One-command native ARMv6K .3dsx + Home Menu .cia build + launch in Azahar
./bin/vest-3ds build --cia --run

# 2. Run formal invariant verification
./bin/vest-3ds verify

# 3. Launch dual-screen browser preview
./bin/vest-3ds preview 8300
# Open http://localhost:8300/web/index.html
```

## Layout

* `bin/vest-3ds` : One-command CLI wrapper (`build [--cia] [--wasm] [--run]`, `verify`, `preview`).
* `game/tunnel3d.verin` : Playable stereoscopic 3D Tunnel Runner statechart game (with depth fog, scrolling tunnel rings, camera shake, and 3D particle bursts).
* `game/arcade2d.verin` : Playable 60 fps pure-2D dual-screen Star Catcher arcade game.
* `game/cube3d.verin` : Minimal stereoscopic 3D cube + pyramid starter.
* `3ds-native/` : Native ARMv6K LLVM + `verin_rt.c` + `verin_sys_3ds.c` host for **Tunnel Runner 3D** (`citro3d`, `citro2d`, `tex3ds`, `ndsp`, SDMC saves).
* `3ds-arcade2d/` : Native ARMv6K LLVM pure-2D `citro2d` host for **Star Catcher 2D** (built via `./scripts/build-arcade2d.sh`).
* `3ds/` : `wasm2c` host, PICA200 shader (`vshader.v.pica`), and Home Menu `.cia` ROM spec (`app.rsf`).
* `web/index.html` : Zero-dependency dual-screen browser preview with anaglyph 3D slider and WebAudio SFX.
* `docs/ABI.md` : Shared zero-copy Vest-to-3DS command-buffer ABI spec.
* `docs/NATIVE_ARMV6K_SCOPE.md` : Native `armv6k-none-eabihf` LLVM target architecture notes.
