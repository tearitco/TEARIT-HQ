// museum_extract.js - one-off (node): runs the friend's own generate() from the Museum of Pals page UNCHANGED and writes the voxel models of its three fleet cars as merged BOX rows.
const fs = require("fs"); const html = fs.readFileSync(process.argv[2], "utf8");
const a = html.indexOf('"use strict";\nconst clamp'), b = html.indexOf("function pose(", a);
if (a < 0 || b < 0) throw Error("generator block not found");
const src = html.slice(a, b) + "\nreturn { fleet, generate, voxSize };";
const { fleet, generate, voxSize } = new Function(src)();
const tier = +process.argv[3] || 1, out = {};
for (const spec of fleet) {
  const m = generate({ ...spec, tier });
  out[spec.name] = { spec: { id: spec.id, name: spec.name, type: spec.type, length: spec.length, width: spec.width, height: spec.height, paint: spec.paint, source: spec.source, body: spec.body || "pickup" }, L: m.L, W: m.W, H: m.H, cell: m.cell, cells: m.shell.map((c) => [c.x, c.y, c.z, c.color]) };
}
fs.writeFileSync(process.argv[4], JSON.stringify(out));
for (const k in out) console.log(k, "tier", tier, "grid", out[k].L, out[k].W, out[k].H, "cell m", out[k].cell, "surface voxels", out[k].cells.length, "colours", new Set(out[k].cells.map((c) => c[3])).size);
