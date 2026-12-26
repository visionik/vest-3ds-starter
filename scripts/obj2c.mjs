#!/usr/bin/env node
// Minimal Wavefront .obj -> C vertex array converter for Nintendo 3DS citro3d.
// Emits position (vec3) + flat face normal (vec3) triangles.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname } from "node:path";

const [,, inObj, outHeader, symbolName = "kObjVerts"] = process.argv;
if (!inObj || !outHeader) {
  console.error("Usage: obj2c.mjs <input.obj> <output.h> [symbolName]");
  process.exit(1);
}

const text = readFileSync(inObj, "utf8");
const verts = [];
const tris = [];

for (const raw of text.split(/\r?\n/)) {
  const line = raw.trim();
  if (!line || line.startsWith("#")) continue;
  const parts = line.split(/\s+/);
  if (parts[0] === "v") {
    verts.push([Number(parts[1]), Number(parts[2]), Number(parts[3])]);
  } else if (parts[0] === "f") {
    const idx = parts.slice(1).map((tok) => parseInt(tok.split("/")[0], 10) - 1);
    for (let i = 1; i + 1 < idx.length; i++) {
      tris.push([idx[0], idx[i], idx[i + 1]]);
    }
  }
}

const outVerts = [];
for (const [ia, ib, ic] of tris) {
  const a = verts[ia], b = verts[ib], c = verts[ic];
  const ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
  const vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
  let nx = uy * vz - uz * vy;
  let ny = uz * vx - ux * vz;
  let nz = ux * vy - uy * vx;
  const len = Math.hypot(nx, ny, nz) || 1;
  nx /= len; ny /= len; nz /= len;
  const uvs = [[0.5, 1.0], [0.0, 0.0], [1.0, 0.0]];
  outVerts.push(
    { p: a, n: [nx, ny, nz], uv: uvs[0] },
    { p: b, n: [nx, ny, nz], uv: uvs[1] },
    { p: c, n: [nx, ny, nz], uv: uvs[2] },
  );
}

const fmt = (n) => `${n.toFixed(5)}f`;
const rows = outVerts.map(
  (v) => `    {{${fmt(v.p[0])}, ${fmt(v.p[1])}, ${fmt(v.p[2])}}, {${fmt(v.n[0])}, ${fmt(v.n[1])}, ${fmt(v.n[2])}}, {${fmt(v.uv[0])}, ${fmt(v.uv[1])}}},`
);

mkdirSync(dirname(outHeader), { recursive: true });
writeFileSync(
  outHeader,
  `/* Auto-generated from ${inObj} by scripts/obj2c.mjs */\n#pragma once\n\nstatic const int ${symbolName}_count = ${outVerts.length};\nstatic const Vertex ${symbolName}[${outVerts.length}] = {\n${rows.join("\n")}\n};\n`,
  "utf8",
);
console.log(`Generated ${outHeader} (${outVerts.length} vertices)`);
