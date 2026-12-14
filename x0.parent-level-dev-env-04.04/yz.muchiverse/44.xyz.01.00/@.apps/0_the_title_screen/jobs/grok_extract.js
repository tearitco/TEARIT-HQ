// grok_extract.js - one-off (node), PROVENANCE ONLY (2026-12-14): runs a Grok three.js scene script with a stub THREE and writes its boxes and cylinders as geom_op rows. Output is the data; this tool is not part of the game.
// usage: node grok_extract.js <scene.html> <out_geometry.pdl> <out_tiles.pdl> <tile_id_start> [maxExtentMetres]
// Units: three.js metres, y up. Ours: 1 cell = 2 m; x_cell = x/2, y_cell = z/2 (the scene is centred on 0,0 and moved to the corner), level z = 3.0 + y/2. Shapes thinner than 0.2 m in both footprint sizes are dropped (railing posts); shapes wider than maxExtent (the ground slab) are dropped.
const fs = require("fs"), vm = require("vm");
const [, , src, outG, outT, idStart, maxExt] = process.argv; const MAXE = parseFloat(maxExt || "60");
const html = fs.readFileSync(src, "utf8"); const m = html.match(/<script>([\s\S]*?)<\/script>/g).map(s => s.replace(/<\/?script>/g, "")).join("\n");
const shapes = [];
class V { constructor(x, y, z) { this.x = x || 0; this.y = y || 0; this.z = z || 0; } set(x, y, z) { this.x = x; this.y = y; this.z = z; return this; } normalize() { return this; } clone() { return new V(this.x, this.y, this.z); } copy() { return this; } add() { return this; } sub() { return this; } multiplyScalar() { return this; } applyAxisAngle() { return this; } crossVectors() { return this; } setFromMatrixColumn() { return this; } }
class Color { constructor(h) { this.h = h; } }
class Mat { constructor(o) { this.color = (o && o.color !== undefined) ? o.color : 0x808080; this.opacity = o && o.opacity; this.visible = !(o && o.visible === false); } }
class Mesh { constructor(g, mt) { this.g = g; this.m = mt; this.position = new V(); this.rotation = { x: 0, y: 0, z: 0 }; this.scale = new V().set(1, 1, 1); this.castShadow = 0; this.receiveShadow = 0; } }
const loose = () => new Proxy(function () {}, { get: (t, k) => (k === Symbol.toPrimitive ? () => 0 : loose()), set: () => true, apply: () => loose() });
const noop = () => ({ set() {}, position: new V(), add() {}, lookAt() {} });
const THREE = { Scene: class { constructor() { this.background = null; this.fog = null; } add(o) { if (o instanceof Mesh) shapes.push(o); } },
  Color, Fog: class {}, PerspectiveCamera: class { constructor() { this.position = new V(); this.rotation = { x: 0, y: 0, z: 0 }; } lookAt() {} }, WebGLRenderer: class { constructor() { this.domElement = {}; this.shadowMap = {}; } setSize() {} setPixelRatio() {} render() {} },
  AmbientLight: class {}, DirectionalLight: class { constructor() { this.position = new V(); this.shadow = loose(); } }, PointLight: class { constructor() { this.position = new V(); } }, HemisphereLight: class {},
  MeshStandardMaterial: Mat, MeshBasicMaterial: Mat, MeshLambertMaterial: Mat, BoxGeometry: class { constructor(w, h, d) { this.t = "box"; this.w = w; this.h = h; this.d = d; } },
  CylinderGeometry: class { constructor(rt, rb, h) { this.t = "cyl"; this.r = Math.max(rt, rb); this.h = h; } }, PlaneGeometry: class { constructor() { this.t = "plane"; } }, CanvasTexture: class {}, Mesh, Group: class { add() {} }, Clock: class { getDelta() { return 0; } }, Vector3: V, DoubleSide: 2, Euler: class { constructor() { this.x = 0; this.y = 0; this.z = 0; } set() { return this; } }, MathUtils: { clamp: (v, a, b) => Math.min(b, Math.max(a, v)), degToRad: (d) => d * Math.PI / 180 } };
const ctx2d = new Proxy({}, { get: () => () => {}, set: () => true });
const el = () => ({ style: {}, getContext: () => ctx2d, appendChild() {}, addEventListener() {}, requestPointerLock() {}, width: 100, height: 100 });
const sandbox = { THREE, innerWidth: 1000, innerHeight: 700, devicePixelRatio: 1, console, Math, window: { innerWidth: 1000, innerHeight: 700, addEventListener() {}, devicePixelRatio: 1 }, document: { createElement: el, body: { appendChild() {} }, getElementById: el, addEventListener() {}, querySelector: el }, requestAnimationFrame() {}, setTimeout() {}, performance: { now: () => 0 }, Date, parseInt, parseFloat };
sandbox.window.document = sandbox.document; try { vm.runInNewContext(m, sandbox, { timeout: 4000 }); } catch (e) { console.error("script stopped (kept the shapes so far):", e.message); }
const tiles = new Map(); let id = parseInt(idStart || "100", 10); let minx = 1e9, miny = 1e9; const rows = [];
const tn = (h) => { const k = "gk_" + h.toString(16).padStart(6, "0"); if (!tiles.has(k)) tiles.set(k, id++); return k; };
const f = (v) => (Math.round(v * 100) / 100).toString();
for (const s of shapes) { const g = s.g; if (!s.m || !s.m.visible || g.t === "plane") continue; const p = s.position;
  if (g.t === "box") { if (Math.max(g.w, g.d) > MAXE) continue; if (g.w < 0.2 && g.d < 0.2) continue; if (Math.max(g.w, g.d, g.h) < 0.6) continue; minx = Math.min(minx, p.x - g.w / 2); miny = Math.min(miny, p.z - g.d / 2); rows.push({ k: "box", s, w: g.w, d: g.d, h: g.h }); }
  else if (g.t === "cyl") { if (Math.max(g.r * 2, g.h) < 0.6) continue; minx = Math.min(minx, p.x - g.r); miny = Math.min(miny, p.z - g.r); rows.push({ k: "cyl", s, r: g.r, h: g.h }); } }
const out = ["# " + require("path").basename(outG) + " - converted from a Grok three.js scene (" + require("path").basename(src) + ") by jobs/grok_extract.js, 2026-12-14. Metres -> cells (1 cell = 2 m); the scene corner is at 0,0. " + rows.length + " shapes."]; let n = 0;
for (const r of rows) { const p = r.s.position, col = tn(r.s.m.color), nm = "g" + (++n); const cx = (p.x - minx) / 2, cy = (p.z - miny) / 2;
  if (r.k === "box") { const yaw = Math.round((r.s.rotation.y || 0) * 180 / Math.PI); out.push(["BOX", nm, f(3 + (p.y - r.h / 2) / 2), f(3 + (p.y + r.h / 2) / 2), yaw, col, col, f(cx), f(cy), f(r.w / 4), f(r.d / 4)].join(" | ")); }
  else out.push(["CYL", nm, f(3 + (p.y - r.h / 2) / 2), f(3 + (p.y + r.h / 2) / 2), col, col, f(cx), f(cy), f(r.r / 2)].join(" | ")); }
fs.writeFileSync(outG, out.join("\n") + "\n"); fs.writeFileSync(outT, [...tiles].map(([k, v]) => `TILE  | ${k} | ${v} | ITEMS/mcl_wool/textures/wool_white.png | ${k.slice(3)} | -      | -`).join("\n") + "\n");
let maxx = 0, maxy = 0; for (const r of rows) { maxx = Math.max(maxx, (r.s.position.x - minx) / 2); maxy = Math.max(maxy, (r.s.position.z - miny) / 2); }
console.log(`${rows.length} shapes, ${tiles.size} colours, extent about ${f(maxx)} x ${f(maxy)} cells`);
