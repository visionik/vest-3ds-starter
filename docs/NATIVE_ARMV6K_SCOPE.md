# Engineering Scope: Native `armv6k-none-eabihf` LLVM Target for `vest-lang/vest`

This document scopes what is needed to compile Vest directly to native Nintendo 3DS ARM11 (`armv6k-none-eabihf`) object files via `vest compile --target llvm --triple armv6k-none-eabihf` without going through WASM + `wasm2c`.

---

## 1. Target & Data Layout (`src/target.ts`, `src/native-build.ts`)

* **Current state**: `compileTargetFromTriple()` in `src/target.ts` only recognizes `wasm32`, `arm64`/`aarch64`, and defaults everything else to `x86_64`, with `os` limited to `windows | darwin | wasi | browser | linux`.
* **Required changes**:
  1. Add `arch: "armv6k"` (or `"arm"`) and `os: "horizon"` (Nintendo 3DS OS) / `"none"` to `CompileTarget`.
  2. Set `target.ptr.bytes = 4`, `target.endian = "little"`, `simd = false` (ARM11 MPCore has VFPv2 scalar float, no NEON).
  3. Support LLVM data layout for 32-bit EABI hard-float:
     `target datalayout = "e-m:e-p:32:32-Fi8-i64:64-v128:64:128-a:0:32-n32-S64"`
     `target triple = "armv6k-none-eabihf"`
  4. Stamp `clang` / LLVM function attributes `"target-cpu"="mpcore"` and `"target-features"="+vfp2,-neon,-thumb-mode"` (or allow `-mfloat-abi=hard`).

---

## 2. 32-Bit Pointer & Size Audit (`src/llvm-emit.ts`)

* **Good news**: `VerinVal` is 64-bit NaN-boxed (`i64`) with 48-bit pointer payloads. A 32-bit ARM pointer (`i32`) zero-extends cleanly into the low 32 bits of `VerinVal` (`zext i32 ... to i64` and `trunc i64 ... to i32`), so the value representation does not need to change.
* **Required changes**:
  1. Parameterize pointer-sized integer type (`ptrIntTy = ptrBytes === 4 ? "i32" : "i64"`) for `ptrtoint`, `inttoptr`, `malloc`/`calloc`/`memcpy` `size_t` arguments, and GEP indices where `size_t` is expected.
  2. Ensure `sizeof(void*)` and `sizeof(size_t)` assumptions in runtime struct GEPs match 32-bit `verin_rt.h` layout (e.g., `VerinRtHeader`, `VerinStr`, `VerinList`, `VerinTBuf`).

---

## 3. 32-Bit ARM AAPCS-VFP C ABI (`src/c-abi.ts`)

* **Current state**: `CAbiArch` supports `"x86_64" | "arm64" | "x86_64_win64"`.
* **Required changes**:
  1. Add `"armv6k_eabihf"` to `CAbiArch` with 32-bit pointer size (`size: 4, align: 4`) and 8-byte alignment for `i64`/`f64`.
  2. Implement AAPCS-VFP struct-by-value rules:
     * Homogeneous Floating-Point Aggregates (HFAs) of up to 4 `float`s (`s0..s3`) or 4 `double`s (`d0..d3`), e.g. `C3D_FVec` / `C3D_Mtx` helpers.
     * Small integer structs (`<= 4` bytes) in `r0`; larger structs split across `r0..r3` or passed via `byval` / `sret`.

---

## 4. Runtime Port (`runtime/verin_rt.c`, `runtime/verin_sys_3ds.c`)

* **Current state**: `runtime/verin_rt.c` is portable C, while `runtime/verin_posix.c`, `verin_net_rt.c`, and `verin_reactor.c` assume POSIX threads, sockets, and `mmap`.
* **Required changes**:
  1. Add a `#ifdef __3DS__` (or `verin_sys_3ds.c`) shim providing monotonic clock (`svcGetSystemTick()`), RNG (`PS_GenerateRandomBytes` or xorshift), and allocator hooks (`malloc` / `linearAlloc` for GPU-visible buffers).
  2. Compile `verin_rt.c` with `arm-none-eabi-gcc -march=armv6k -mtune=mpcore -mfloat-abi=hard -D__3DS__ -DVERIN_NO_POSIX=1` into `libverin_rt_3ds.a`.
  3. Disable `VERIN_FLAG_SHARED` 64-bit atomics or lower via `__atomic_*` intrinsics (ARMv6K supports `ldrex`/`strex` and `ldrexd`/`strexd`).

---

## 5. Effort Estimate

| Workstream | Files | Estimate |
| --- | --- | --- |
| Target triple + `ptrIntTy` audit | `src/target.ts`, `src/llvm-emit.ts`, `src/native-build.ts` | 1 to 2 days |
| AAPCS-VFP 32-bit C ABI | `src/c-abi.ts` | 1 day |
| `libctru` runtime shim + `libverin_rt_3ds.a` | `runtime/verin_rt.c`, `runtime/verin_sys_3ds.c` | 1 day |
| End-to-end CI build in `devkitpro/devkitarm` Docker | `.github/workflows/` + sample `.3dsx` | 0.5 day |
| **Total** | | **~3.5 to 4.5 days** |
