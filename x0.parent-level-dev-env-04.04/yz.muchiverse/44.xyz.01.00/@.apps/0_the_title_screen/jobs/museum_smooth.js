// smooth.js - one-off (node): the SMOOTH LOOK of the friend's three cars as a few boxes each, from their real dimensions and the proportions the Museum generator uses (wheel centres at 19.5% and 81.5% of the length, wheel radius 0.337 m, body between 20% and 61% of the height, cab above). Metres -> cells: /2.
const fs = require("fs"); const spec = JSON.parse(fs.readFileSync(process.argv[2], "utf8")); const place = JSON.parse(process.argv[3]); const tiles = new Map(); const rows = [];
const T = (hex) => { const k = "mp_" + hex.slice(1).toLowerCase(); tiles.set(k, hex.slice(1).toLowerCase()); return k; };
const DARK = "#2a263a", GLASS = "#385c88", METAL = "#babacb", LAMP = "#ffe786", TAIL = "#ffb42c";
const f = (n) => n.toFixed(4);
function box(name, x0, x1, y0, y1, z0, z1, col, cx, cy, side) { // metres relative to the car centre (x towards the nose), z above ground; rows in cells
  rows.push(`BOX | ${name} | ${f(3 + z0 / 2)} | ${f(3 + z1 / 2)} | 0 | ${T(col)} | ${T(side || col)} | ${f(cx + (x0 + x1) / 4)} | ${f(cy + (y0 + y1) / 4)} | ${f((x1 - x0) / 4)} | ${f((y1 - y0) / 4)}`); }
for (const name in spec) {
  const { length: L, width: W, height: H, paint, body } = spec[name].spec, [cx, cy] = place[name], p = "s" + name.toLowerCase() + "_", hw = W / 2, R = 0.337;
  const xf = (0.5 - 0.195) * L, xr = (0.5 - 0.815) * L;                         // front and rear wheel centres (metres from the centre, nose positive)
  for (const [n, x] of [["axf", xf], ["axr", xr]]) box(p + n, x - R, x + R, -hw - 0.1, hw + 0.1, 0, 2 * R, DARK, cx, cy);
  const bt = 0.61 * H, ct = H;
  if (body === "van") {
    box(p + "hood", 0.5 * L - 0.84, 0.5 * L, -0.975 * hw, 0.975 * hw, 0.2 * H, bt, paint, cx, cy);                    // short nose
    box(p + "box", -0.5 * L, 0.5 * L - 0.84, -0.96 * hw, 0.96 * hw, 0.2 * H, ct, paint, cx, cy);                        // the tall van body
    box(p + "glass", 0.5 * L - 1.5, 0.5 * L - 0.8, -0.97 * hw, 0.97 * hw, 0.68 * H, 0.9 * H, GLASS, cx, cy);          // windscreen and sides
  } else if (body === "compact") {
    box(p + "body", -0.5 * L, 0.5 * L, -0.975 * hw, 0.975 * hw, 0.2 * H, bt, paint, cx, cy);
    box(p + "cab", -0.5 * L + 0.25 * L, 0.5 * L - 0.16 * L, -0.85 * hw, 0.85 * hw, bt, ct, paint, cx, cy);
    box(p + "glass", -0.5 * L + 0.27 * L, 0.5 * L - 0.18 * L, -0.87 * hw, 0.87 * hw, 0.68 * H, 0.9 * H, GLASS, cx, cy);
  } else {                                                                                                                 // pickup
    box(p + "body", -0.5 * L, 0.5 * L, -0.975 * hw, 0.975 * hw, 0.2 * H, 0.35 * H, paint, cx, cy);                    // the chassis slab
    box(p + "hood", 0.5 * L - 0.44 * L, 0.5 * L, -0.975 * hw, 0.975 * hw, 0.35 * H, bt, paint, cx, cy);                // engine bay
    box(p + "cab", 0.5 * L - 0.56 * L, 0.5 * L - 0.16 * L, -0.9 * hw, 0.9 * hw, bt, ct, paint, cx, cy);                // cab
    box(p + "glass", 0.5 * L - 0.52 * L, 0.5 * L - 0.2 * L, -0.92 * hw, 0.92 * hw, 0.68 * H, 0.9 * H, GLASS, cx, cy);
    box(p + "bedl", -0.5 * L, 0.5 * L - 0.57 * L, -0.975 * hw, -0.82 * hw, 0.35 * H, 0.55 * H, paint, cx, cy);          // bed walls
    box(p + "bedr", -0.5 * L, 0.5 * L - 0.57 * L, 0.82 * hw, 0.975 * hw, 0.35 * H, 0.55 * H, paint, cx, cy);
  }
  box(p + "lamp", 0.5 * L - 0.05, 0.5 * L, -0.8 * hw, 0.8 * hw, 0.25 * H, 0.4 * H, LAMP, cx, cy);                        // headlights
  box(p + "tail", -0.5 * L, -0.5 * L + 0.05, -0.8 * hw, 0.8 * hw, 0.26 * H, 0.38 * H, TAIL, cx, cy);                    // tail lights
}
fs.writeFileSync(process.argv[4], rows.join("\n") + "\n"); fs.writeFileSync(process.argv[5], [...tiles].map(([k, h], i) => `${k}|${h}`).join("\n") + "\n"); console.error("smooth rows", rows.length);
