// tobox.js - one-off (node): merges the surface voxels of m1.json (extract.js output, tier 1) into BOX rows: greedy runs along x, then y, then z, same colour only. Prints PAGE rows and TILE rows.
const fs = require("fs"); const m = JSON.parse(fs.readFileSync(process.argv[2], "utf8")); const place = JSON.parse(process.argv[3]); // { "Ember": [cx, cy], ... }
const tiles = new Map(); const rows = []; let id = 30;
const tname = (hex) => { const k = "mp_" + hex.slice(1).toLowerCase(); if (!tiles.has(k)) tiles.set(k, { hex: hex.slice(1).toLowerCase(), id: id++ }); return k; };
for (const name in m) {
  const { L, W, H, cell, cells } = m[name], vox = new Map(), used = new Set();
  for (const [x, y, z, c] of cells) vox.set(x + "," + y + "," + z, c);
  const key = (x, y, z) => x + "," + y + "," + z, s = cell / 2, [cx, cy] = place[name]; let n = 0; const lc = name.toLowerCase();
  for (let z = 0; z < H; z++) for (let y = 0; y < W; y++) for (let x = 0; x < L; x++) {
    const k = key(x, y, z); if (used.has(k) || !vox.has(k)) continue; const col = vox.get(k);
    let x1 = x; while (x1 + 1 < L && !used.has(key(x1 + 1, y, z)) && vox.get(key(x1 + 1, y, z)) === col) x1++;
    let y1 = y; outerY: while (y1 + 1 < W) { for (let xx = x; xx <= x1; xx++) { const kk = key(xx, y1 + 1, z); if (used.has(kk) || vox.get(kk) !== col) break outerY; } y1++; }
    let z1 = z; outerZ: while (z1 + 1 < H) { for (let yy = y; yy <= y1; yy++) for (let xx = x; xx <= x1; xx++) { const kk = key(xx, yy, z1 + 1); if (used.has(kk) || vox.get(kk) !== col) break outerZ; } z1++; }
    for (let zz = z; zz <= z1; zz++) for (let yy = y; yy <= y1; yy++) for (let xx = x; xx <= x1; xx++) used.add(key(xx, yy, zz));
    // the friend's front is x = 0; ours faces +x, so flip x. cell space: centre cx,cy; 1 voxel = s cells (cell m / 2 m)
    const fx0 = L - 1 - x1, fx1 = L - 1 - x; const ccx = cx + ((fx0 + fx1 + 1) / 2 - L / 2) * s, ccy = cy + ((y + y1 + 1) / 2 - W / 2) * s;
    const hx = ((fx1 - fx0 + 1) / 2) * s, hy = ((y1 - y + 1) / 2) * s, zlo = 3 + z * s, zhi = 3 + (z1 + 1) * s, t = tname(col);
    rows.push(`BOX | v${lc}_b${n++} | ${zlo.toFixed(4)} | ${zhi.toFixed(4)} | 0 | ${t} | ${t} | ${ccx.toFixed(4)} | ${ccy.toFixed(4)} | ${hx.toFixed(4)} | ${hy.toFixed(4)}`);
  }
  console.error(name, "boxes", n, "from", cells.length, "voxels");
}
fs.writeFileSync(process.argv[4], rows.join("\n") + "\n");
fs.writeFileSync(process.argv[5], [...tiles].map(([k, v]) => `TILE  | ${k} | ${v.id} | ITEMS/mcl_wool/textures/wool_white.png | ${v.hex} | -      | -`).join("\n") + "\n");
