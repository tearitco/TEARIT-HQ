/* render.js - the canvas of the play page: TRUE GEOMETRY drawn top-down as vectors from the published geometry rows (the same rows the house engine draws in 3D), SPIN motion from the
 * clock (the same math as bvg_spin in the house engine), hotspots, the clone; and the MENU PAGES drawn as cards like the main screen. A projection: nothing here decides a fact. */
(function (root) {
  'use strict';
  var F = function (l) { return Mothra.fields(l); };
  function tiles(text) { var t = {}; Mothra.lines(text).forEach(function (l) { var g = F(l); if (g[0] === 'TILE' && g.length >= 5) t[g[1]] = '#' + g[4]; }); return t; }
  function layersOn(text) { var on = {}; Mothra.lines(text).forEach(function (l) { var g = F(l); if (g[0] === 'LAYER' && g.length >= 5 && g[3] === 'geometry') on[g[4]] = g[2] === 'on'; }); return on; }
  function shapes(raw, which) {
    var tl = tiles(raw['base_biomes.pdl']), on = layersOn(raw['base_layers.pdl']), out = [], spin = {};
    (which === 'garage' ? ['garage_geometry.pdl'] : ['base_geometry.pdl', 'base_vehicles.pdl']).forEach(function (f) { if (on[f] === false) return;
      Mothra.lines(raw[f]).forEach(function (l) { if (!l || l[0] === '#') return; var g = F(l), k = g[0], s;
        if (k === 'SPIN' && g.length >= 5) { spin[g[1]] = { x: +g[2] + .5, y: +g[3] + .5, dps: +g[4] }; return; }
        if (k === 'PRISM' && g.length >= 7) { var pts = g[6].split(' ').map(function (p) { var q = p.split(','); return [+q[0], +q[1]]; }); s = { k: 'P', name: g[1], z: +g[3], col: tl[g[4]] || '#888', pts: pts }; }
        else if (k === 'SEG' && g.length >= 7) { var a = g[5].split(','), b = g[6].split(','); s = { k: 'S', name: g[1], z: +g[2], r: +g[3], col: tl[g[4]] || '#888', a: [+a[0] + .5, +a[1] + .5], b: [+b[0] + .5, +b[1] + .5] }; }
        else if (k === 'CYL' && g.length >= 9) s = { k: 'C', name: g[1], z: +g[3], col: tl[g[4]] || '#888', c: [+g[6] + .5, +g[7] + .5], r: +g[8] };
        else if (k === 'BOX' && g.length >= 11) { var yaw = +g[4] * Math.PI / 180, cx = +g[7] + .5, cy = +g[8] + .5, hx = +g[9], hy = +g[10], c = Math.cos(yaw), sn = Math.sin(yaw), q = [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(function (m) { return [cx + m[0] * hx * c - m[1] * hy * sn, cy + m[0] * hx * sn + m[1] * hy * c]; }); s = { k: 'P', name: g[1], z: +g[3], col: tl[g[5]] || '#888', pts: q }; }
        if (s) out.push(s); }); });
    out.sort(function (a, b) { return a.z - b.z; });
    return { list: out, spin: spin, hasSpin: Object.keys(spin).length > 0 };
  }
  function spun(s, spin, t) {   /* the shape as it stands at t seconds (bvg_spin): a turned about its pivot in the plane */
    var m = spin[s.name]; if (!m || s.k !== 'S') return s;
    var a = ((m.dps * t) % 360) * Math.PI / 180, c = Math.cos(a), sn = Math.sin(a);
    function rot(p) { var dx = p[0] - m.x, dy = p[1] - m.y; return [m.x + dx * c - dy * sn, m.y + dx * sn + dy * c]; }
    return { k: 'S', name: s.name, z: s.z, r: s.r, col: s.col, a: rot(s.a), b: rot(s.b) };
  }
  function drawBase(ctx, W, H, sh, game, clone, t, zoom, page) {
    var S = zoom, cx = clone ? clone.px + .5 : 96, cy = clone ? clone.py + .5 : 85, ox = W / 2 - cx * S, oy = H / 2 - cy * S;
    page = page || 'mothra_base'; var dk0 = game.desk(page); ctx.fillStyle = page === 'mothra_base' ? '#245f80' : '#1b1740'; ctx.fillRect(0, 0, W, H); if (page !== 'mothra_base' && dk0) { ctx.fillStyle = '#5a5a5a'; ctx.fillRect(ox, oy, dk0.rows[0].length * S, dk0.rows.length * S); }
    sh.list.forEach(function (s0) { var s = spun(s0, sh.spin, t); ctx.fillStyle = s.col; ctx.strokeStyle = s.col;
      if (s.k === 'P') { ctx.beginPath(); s.pts.forEach(function (p, i) { var x = ox + p[0] * S, y = oy + p[1] * S; i ? ctx.lineTo(x, y) : ctx.moveTo(x, y); }); ctx.closePath(); ctx.fill(); }
      else if (s.k === 'C') { ctx.beginPath(); ctx.arc(ox + s.c[0] * S, oy + s.c[1] * S, s.r * S, 0, 6.2832); ctx.fill(); }
      else { ctx.lineWidth = Math.max(2, 2 * s.r * S); ctx.lineCap = 'round'; ctx.beginPath(); ctx.moveTo(ox + s.a[0] * S, oy + s.a[1] * S); ctx.lineTo(ox + s.b[0] * S, oy + s.b[1] * S); ctx.stroke(); } });
    var d = dk0; ctx.lineWidth = 2; ctx.font = '12px Georgia'; ctx.textBaseline = 'bottom';
    d.hot.forEach(function (h) { var x = ox + h.x * S, y = oy + h.y * S, near = clone && Math.abs(h.x - clone.px) + Math.abs(h.y - clone.py) <= 3;
      ctx.strokeStyle = '#ffd77a'; ctx.strokeRect(x + 1, y + 1, S - 2, S - 2); if (near) { ctx.fillStyle = '#fff6d6'; ctx.fillText(h.label, x - 4, y - 2); } });
    if (clone) { ctx.fillStyle = '#5aa0dc'; ctx.strokeStyle = '#fff'; ctx.lineWidth = 2; ctx.beginPath(); ctx.arc(ox + (clone.px + .5) * S, oy + (clone.py + .5) * S, S * .8, 0, 6.2832); ctx.fill(); ctx.stroke(); ctx.fillStyle = '#fff'; ctx.fillText(clone.name, ox + (clone.px + .5) * S - 14, oy + (clone.py - .3) * S); }
  }
  function drawRoom(ctx, W, H, game, page, clone) {   /* a menu page: the main-screen layout, cards where the hotspots are */
    var d = game.desk(page); if (!d) return; var w = d.rows[0].length, h = d.rows.length, S = Math.floor(Math.min(W / w, H / h));
    ctx.fillStyle = '#1b1740'; ctx.fillRect(0, 0, W, H); var ox = (W - w * S) / 2, oy = (H - h * S) / 2;
    d.rows.forEach(function (r, y) { for (var x = 0; x < r.length; x++) { ctx.fillStyle = r[x] > '3' ? '#6b4a1a' : '#2a2358'; ctx.fillRect(ox + x * S + 1, oy + y * S + 1, S - 2, S - 2); } });
    ctx.font = '15px Georgia'; ctx.textBaseline = 'middle';
    d.hot.forEach(function (hs) { var x = ox + hs.x * S, y = oy + hs.y * S, tw = ctx.measureText(hs.label).width + 16; ctx.fillStyle = '#f2e4c4'; ctx.strokeStyle = '#8a5f1c'; ctx.lineWidth = 2; ctx.fillRect(x, y, Math.max(S, tw), S); ctx.strokeRect(x, y, Math.max(S, tw), S); ctx.fillStyle = '#3a2a14'; ctx.fillText(hs.label, x + 8, y + S / 2); });
    if (clone) { ctx.fillStyle = '#5aa0dc'; ctx.strokeStyle = '#fff'; ctx.beginPath(); ctx.arc(ox + (clone.px + .5) * S, oy + (clone.py + .5) * S, S * .4, 0, 6.2832); ctx.fill(); ctx.stroke(); }
  }
  root.MothraRender = { shapes: shapes, drawBase: drawBase, drawRoom: drawRoom, spun: spun };
}(window));
