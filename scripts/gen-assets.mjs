#!/usr/bin/env node
// Pure-Node procedural PNG generator for Nintendo 3DS tex3ds (.t3x) textures & sprites.
import { deflateSync } from "node:zlib";
import { writeFileSync, mkdirSync } from "node:fs";

function crc32(buf) {
  let c = 0xffffffff;
  for (let i = 0; i < buf.length; i++) {
    c ^= buf[i];
    for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xedb88320 & -(c & 1));
  }
  return (c ^ 0xffffffff) >>> 0;
}

function chunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length, 0);
  const t = Buffer.from(type, "ascii");
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(Buffer.concat([t, data])), 0);
  return Buffer.concat([len, t, data, crc]);
}

function encodePng(w, h, rgba) {
  const raw = Buffer.alloc((w * 4 + 1) * h);
  for (let y = 0; y < h; y++) {
    raw[y * (w * 4 + 1)] = 0;
    rgba.copy(raw, y * (w * 4 + 1) + 1, y * w * 4, (y + 1) * w * 4);
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0);
  ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; // bit depth
  ihdr[9] = 6; // RGBA
  const sig = Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]);
  return Buffer.concat([sig, chunk("IHDR", ihdr), chunk("IDAT", deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]);
}

mkdirSync("/Users/visionik/Projects/vest-3ds-starter/assets", { recursive: true });

// 1. 64x64 3D mesh grid/panel texture (tile.png)
{
  const w = 64, h = 64;
  const rgba = Buffer.alloc(w * h * 4);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const border = x < 3 || x >= w - 3 || y < 3 || y >= h - 3;
      const inner  = (x === 31 || x === 32 || y === 31 || y === 32);
      const checker = (((x >> 3) + (y >> 3)) & 1) === 0;
      let r = checker ? 210 : 175;
      let g = checker ? 225 : 190;
      let b = checker ? 245 : 215;
      if (border) { r = 255; g = 255; b = 255; }
      else if (inner) { r = 135; g = 155; b = 185; }
      const o = (y * w + x) * 4;
      rgba[o] = r; rgba[o + 1] = g; rgba[o + 2] = b; rgba[o + 3] = 255;
    }
  }
  writeFileSync("/Users/visionik/Projects/vest-3ds-starter/assets/tile.png", encodePng(w, h, rgba));
}

// 2. 32x32 bottom-screen HUD badge sprite (badge.png)
{
  const w = 32, h = 32;
  const rgba = Buffer.alloc(w * h * 4);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const dx = x - 15.5, dy = y - 15.5;
      const d = Math.hypot(dx, dy);
      const o = (y * w + x) * 4;
      if (d <= 13.5) {
        const ring = d >= 10.5;
        rgba[o]     = ring ? 90  : 42;
        rgba[o + 1] = ring ? 200 : 128;
        rgba[o + 2] = ring ? 255 : 230;
        rgba[o + 3] = 255;
      }
    }
  }
  writeFileSync("/Users/visionik/Projects/vest-3ds-starter/assets/badge.png", encodePng(w, h, rgba));
}

// 3. tex3ds sprite sheet descriptor (sprites.t3s) for citro2d
writeFileSync(
  "/Users/visionik/Projects/vest-3ds-starter/assets/sprites.t3s",
  "--atlas -f rgba8888 -z auto\nbadge.png\n",
  "utf8",
);

// 4. 48x48 Home Menu icon (icon.png) + 256x128 Home Menu banner (banner.png) + 1s WAV (banner.wav)
{
  const w = 48, h = 48;
  const rgba = Buffer.alloc(w * h * 4);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const dx = x - 23.5, dy = y - 23.5;
      const d = Math.hypot(dx, dy);
      const o = (y * w + x) * 4;
      const bg = d > 19 ? 1 : 0;
      rgba[o]     = bg ? 16 : (d > 15 ? 90 : 42);
      rgba[o + 1] = bg ? 26 : (d > 15 ? 200 : 128);
      rgba[o + 2] = bg ? 48 : (d > 15 ? 255 : 230);
      rgba[o + 3] = 255;
    }
  }
  writeFileSync("/Users/visionik/Projects/vest-3ds-starter/assets/icon.png", encodePng(w, h, rgba));
}
{
  const w = 256, h = 128;
  const rgba = Buffer.alloc(w * h * 4);
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const grid = (x % 32 === 0) || (y % 32 === 0);
      const o = (y * w + x) * 4;
      rgba[o]     = grid ? 64 : 18 + ((y * 28) >> 7);
      rgba[o + 1] = grid ? 150 : 32 + ((y * 42) >> 7);
      rgba[o + 2] = grid ? 230 : 62 + ((x * 48) >> 8);
      rgba[o + 3] = 255;
    }
  }
  writeFileSync("/Users/visionik/Projects/vest-3ds-starter/assets/banner.png", encodePng(w, h, rgba));
}
{
  // 1.0s mono PCM16 22050 Hz chime WAV for bannertool
  const sr = 22050, samples = sr, dataSize = samples * 2;
  const wav = Buffer.alloc(44 + dataSize);
  wav.write("RIFF", 0); wav.writeUInt32LE(36 + dataSize, 4); wav.write("WAVE", 8);
  wav.write("fmt ", 12); wav.writeUInt32LE(16, 16); wav.writeUInt16LE(1, 20);
  wav.writeUInt16LE(1, 22); wav.writeUInt32LE(sr, 24); wav.writeUInt32LE(sr * 2, 28);
  wav.writeUInt16LE(2, 32); wav.writeUInt16LE(16, 34);
  wav.write("data", 36); wav.writeUInt32LE(dataSize, 40);
  for (let i = 0; i < samples; i++) {
    const t = i / sr;
    const env = Math.max(0, 1 - t);
    const freq = t < 0.35 ? 523.25 : 783.99;
    wav.writeInt16LE(Math.round(Math.sin(2 * Math.PI * freq * t) * env * 12000), 44 + i * 2);
  }
  writeFileSync("/Users/visionik/Projects/vest-3ds-starter/assets/banner.wav", wav);
}

console.log("Generated assets/{tile,badge,icon,banner}.png, banner.wav, and sprites.t3s");
