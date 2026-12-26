# Vest-to-3DS Shared Command-Buffer ABI (v1)

This ABI defines a flat, zero-copy binary contract between a **Vest** game module (compiled to `wasm32` via `wasm-rt` or native LLVM) and any **Host Driver** (Nintendo 3DS `libctru` + `citro2d` / `citro3d`, or a Browser HTML5 Canvas / WebGL preview).

Because Vest automatically exports zero-copy pointers (`verin_buf_ptr_<name>`) for top-level typed arrays (`i32[]`, `f32[]`), both hosts read and write fixed-size shared buffers directly in memory with zero JSON parsing or per-draw-call FFI overhead.

---

## 1. Shared Buffers

| Buffer | Vest Declaration | Direction | Purpose |
| --- | --- | --- | --- |
| `input_buf` | `var input_buf = i32[16]` | Host -> Vest | Per-frame 3DS/browser inputs written before `tick` |
| `cmd_buf` | `var cmd_buf = f32[4096]` | Vest -> Host | Flat stream of 2D, 3D, camera, and audio commands |
| `cmd_meta` | `var cmd_meta = i32[4]` | Vest -> Host | `[0] = cmd_float_count`, `[1] = frame_counter`, `[2] = active_state_id`, `[3] = flags` |

---

## 2. Input Layout (`input_buf: i32[16]`)

| Index | Field | Encoding |
| --- | --- | --- |
| `0` | `keys_held` | Bitmask matching `libctru` `KEY_*` bits (see below) |
| `1` | `keys_down` | Newly pressed buttons this frame |
| `2` | `keys_up` | Newly released buttons this frame |
| `3` | `cpad_x` | Circle Pad X (`-156` to `+156`) |
| `4` | `cpad_y` | Circle Pad Y (`-156` to `+156`) |
| `5` | `touch_x` | Bottom touchscreen X (`0..319`) |
| `6` | `touch_y` | Bottom touchscreen Y (`0..239`) |
| `7` | `touch_active` | `1` if stylus is down, `0` otherwise |
| `8` | `slider_3d_milli` | Stereoscopic 3D slider (`0..1000`, from `osGet3DSliderState() * 1000`) |
| `9` | `dt_micros` | Frame delta in microseconds (e.g. `16667` for 60 Hz) |
| `10` | `cstick_x` | New 3DS C-Stick X (`-156..+156`) |
| `11` | `cstick_y` | New 3DS C-Stick Y (`-156..+156`) |
| `12..15` | `reserved` | Set to `0` |

### Button Bitmask (`libctru` compatible)

| Bit | Mask | 3DS Button | Browser Key |
| --- | --- | --- | --- |
| 0 | `0x0001` | A | `Z` / `Enter` |
| 1 | `0x0002` | B | `X` / `Shift` |
| 2 | `0x0004` | SELECT | `Backspace` |
| 3 | `0x0008` | START | `Space` / `Escape` |
| 4 | `0x0010` | D-Right | `ArrowRight` |
| 5 | `0x0020` | D-Left | `ArrowLeft` |
| 6 | `0x0040` | D-Up | `ArrowUp` |
| 7 | `0x0080` | D-Down | `ArrowDown` |
| 8 | `0x0100` | R | `E` |
| 9 | `0x0200` | L | `Q` |
| 10 | `0x0400` | X | `C` |
| 11 | `0x0800` | Y | `V` |

---

## 3. Command Stream (`cmd_buf: f32[4096]`)

Each command begins with an opcode (stored as an exact integer `f32`, e.g. `1.0`, `2.0`, ...), followed by fixed-count `f32` arguments. The host loops while `cursor < cmd_meta[0]`.

### Screen Constants

* `0.0` = Top screen (`400x240`, stereoscopic 3D capable)
* `1.0` = Bottom screen (`320x240`, touch / HUD)

### Opcodes

| Opcode | Name | Floats (incl. opcode) | Payload Layout |
| --- | --- | --- | --- |
| `1.0` | `CMD_CLEAR` | 5 | `[1, screen, r, g, b]` (`0.0..1.0`) |
| `2.0` | `CMD_SET_CAMERA_3D` | 11 | `[2, eye_x, eye_y, eye_z, tgt_x, tgt_y, tgt_z, fov_deg, near, far, stereo_scale]` |
| `3.0` | `CMD_DRAW_MESH_3D` | 14 | `[3, mesh_id, tex_id, px, py, pz, rx, ry, rz, sx, sy, sz, r, g_or_pack]` (see note below) |
| `4.0` | `CMD_DRAW_RECT_2D` | 9 | `[4, screen, x, y, w, h, r, g, b]` |
| `5.0` | `CMD_DRAW_SPRITE_2D` | 9 | `[5, screen, sheet_id, sprite_id, x, y, scale_x, scale_y, rot_rad]` |
| `6.0` | `CMD_DRAW_TEXT_ID` | 6 | `[6, screen, text_id, x, y, value_f32]` (avoids dynamic string marshaling in hot loop) |
| `7.0` | `CMD_PLAY_SFX` | 4 | `[7, sfx_id, volume, pan]` (`pan` in `-1.0..+1.0`) |

> Note on `CMD_DRAW_MESH_3D` (14 floats):
> `mesh_id`: `0` = unit cube, `1` = pyramid, `2` = plane, `3+` = custom `.bin` asset index.
> `rx, ry, rz`: Euler angles in radians.
> `r, g_or_pack`: tint `r` (`0..1`) and `g` (`0..1`); for full RGBA tint, use `CMD_DRAW_MESH_3D_RGBA` (`opcode 8.0`, 16 floats) with `[8, mesh_id, tex_id, px, py, pz, rx, ry, rz, sx, sy, sz, r, g, b, a]`.

---

## 4. Stereoscopic 3D Rendering Contract

Vest emits `CMD_SET_CAMERA_3D` and `CMD_DRAW_MESH_3D` **once per frame**.
The 3DS host (`citro3d`) automatically executes the 3D command list:
* **Once** when `osGet3DSliderState() == 0.0f` (2D mode on top screen).
* **Twice** when `osGet3DSliderState() > 0.0f`: once for `GFX_LEFT` with `-iod` and once for `GFX_RIGHT` with `+iod` using `Mtx_PerspStereoTilt(&proj, fov, C3D_AspectRatioTop, near, far, iod, 2.0f, false)`.

The browser preview renders the same stream on a 400x240 top canvas (with optional side-by-side or red/cyan anaglyph 3D preview driven by an HTML range slider) and a 320x240 interactive bottom canvas.
