/* game.js - Mothra Base on the web (2026-12-13). ONE pure ES5 file, no network, no DOM: the ledger, the walking rule, missions, vehicles, pages and the key driver.
 * It MIRRORS the house C ops and is graded against them: ops/title_op.c (ledger rows, FNV-1a chain, missions, vehicles, PAGE), ops/title_step.c (the walking rule),
 * ops/title_driver.c (relay key -> action), ops/room_op.c (a page from ROOM and CELL rows). Harness case web_mothra runs the SAME key relay through the C driver and through
 * this file and compares the two ledgers BYTE FOR BYTE (every row and every chain value). A rule changes in BOTH copies.
 * The ledger is the only authority: a save is the ledger text; the picture, the feed and the pages are projections derived from it. No cash, no key, no chain in this file.
 * Data are the house's own .pdl / hotspots / map files, published byte for byte under data/. */
(function (root) {
  'use strict';
  function trim(s) { return String(s).replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, ''); }
  function fields(line) { var p = line.split(' | '), i; for (i = 0; i < p.length; i++) p[i] = trim(p[i]); return p; }
  function utf8(s) { return unescape(encodeURIComponent(s)); }
  function fnv(h, s) { var b = utf8(s), i; for (i = 0; i < b.length; i++) { h = (h ^ (b.charCodeAt(i) & 255)) >>> 0; h = Math.imul(h, 16777619) >>> 0; } return h >>> 0; }
  function hex8(n) { return ('00000000' + (n >>> 0).toString(16)).slice(-8); }
  function chain(prev, row) { return hex8(fnv(fnv(2166136261, prev), row)); }
  function atol(s) { var n = parseInt(s, 10); return isNaN(n) ? 0 : n; }
  function cut(s, n) { return String(s).slice(0, n); }
  function lines(text) { return String(text).split('\n').map(function (l) { return l.replace(/\r$/, ''); }); }

  /* ---------- data: options RULE rows, missions, vehicles, keys ---------- */
  function parseData(d) {
    var D = { rules: { clone_cost: 1, start_tears: 3, name_max: 24, busted_pct: 20, ko_pct: 30 }, options: [], missions: [], vtypes: [], vehicles: [], keys: [], rooms: {}, roomOrder: [] };
    lines(d.options).forEach(function (l) { var g = fields(l); if (!g[0] || g[0][0] === '#') return;
      if (g[0] === 'OPTION' && g.length >= 4) D.options.push({ id: g[1], label: g[2], action: g[3] });
      else if (g[0] === 'RULE' && g.length >= 3) { var v = atol(g[2]); if (g[1] === 'clone_cost') D.rules.clone_cost = v; else if (g[1] === 'start_tears') D.rules.start_tears = v; else if (g[1] === 'name_max') D.rules.name_max = v; else if (g[1] === 'busted_pct') D.rules.busted_pct = v; else if (g[1] === 'ko_pct') D.rules.ko_pct = v; } });
    lines(d.missions).forEach(function (l) { var g = fields(l); if (g[0] === 'MISSION' && g.length >= 6 && D.missions.length < 16) D.missions.push({ id: cut(g[1], 23), title: cut(g[2], 99), giver: cut(g[3], 23), goal: cut(g[4], 23), reward: atol(g[5]) }); });
    lines(d.vehicles).forEach(function (l) { var g = fields(l); if (g[0] === 'VTYPE' && g.length >= 4 && D.vtypes.length < 16) D.vtypes.push({ id: cut(g[1], 23), label: cut(g[2], 59), cls: cut(g[3], 15) });
      else if (g[0] === 'VEHICLE' && g.length >= 5 && D.vehicles.length < 32) D.vehicles.push({ id: cut(g[1], 23), type: cut(g[2], 23), name: cut(g[3], 59), start: cut(g[4], 7) }); });
    lines(d.keys).forEach(function (l) { var g = fields(l); if (g[0] === 'KEY' && g.length >= 3 && D.keys.length < 64) D.keys.push({ code: atol(g[1]), act: cut(g[2], 7) }); });
    lines(d.rooms).forEach(function (l) { var g = fields(l); if (!g[0] || g[0][0] === '#') return;
      if (g[0] === 'ROOM' && g.length >= 5) { D.rooms[g[1]] = { w: atol(g[2]), d: atol(g[3]), floor: g[4], cells: [] }; D.roomOrder.push(g[1]); }
      else if (g[0] === 'CELL' && g.length >= 8 && D.rooms[g[1]]) D.rooms[g[1]].cells.push({ x: atol(g[2]), y: atol(g[3]), kind: g[4], label: g[5], verb: g[6], arg: g[7] }); });
    return D;
  }

  /* ---------- a page from ROOM and CELL rows (room_op.c): floor glyph, walls one glyph higher, hotspots, the first spawn ---------- */
  function buildRoom(room) {
    var rows = [], x, y, i, hot = [], spawn = null, c, f = room.floor;
    for (y = 0; y < room.d; y++) { var r = ''; for (x = 0; x < room.w; x++) r += f; rows.push(r); }
    for (i = 0; i < room.cells.length; i++) { c = room.cells[i];
      if (c.kind === 'wall') { var w = String(parseInt(f, 10) + 1); rows[c.y] = rows[c.y].slice(0, c.x) + w + rows[c.y].slice(c.x + 1); }
      else if (c.kind === 'hotspot') hot.push({ x: c.x, y: c.y, label: c.label, verb: c.verb, arg: c.arg });
      else if (c.kind === 'spawn' && !spawn) spawn = { x: c.x, y: c.y }; }
    return { rows: rows, hot: hot, spawn: spawn || { x: 0, y: 0 }, geom: {}, bglyph: '' };
  }
  function parseHotspots(text) {
    var hot = [], spawn = null;
    lines(text).forEach(function (l) { if (!l) return;
      if (/^spawn[ \t]/.test(l)) { var m = /^spawn[ \t]+(-?\d+)[ \t]+(-?\d+)/.exec(l); if (m) spawn = { x: +m[1], y: +m[2] }; return; }
      var p = l.split('\t'); if (p.length < 5) return; var x = parseInt(p[0], 10), y = parseInt(p[1], 10); if (isNaN(x) || isNaN(y)) return; hot.push({ x: x, y: y, label: p[2], verb: p[3], arg: p[4] }); });
    return { hot: hot, spawn: spawn };
  }
  function parseGeomCells(text) {
    var g = {};
    lines(text).forEach(function (l) { if (!l || l[0] === '#') return; var m = /^(-?\d+) (-?\d+) (\d+)(?: #[0-9a-fA-F]{6})?$/.exec(l); if (!m) return; var h = +m[3]; if (h > 9) return; g[m[1] + ',' + m[2]] = h; });   /* a later line for the same cell wins (title_step.c) */
    return g;
  }

  /* ---------- the walking rule (title_step.c) ---------- */
  function effChar(desk, x, y) { var c = desk.rows[y].charAt(x), h = desk.geom[x + ',' + y]; if (h !== undefined) { var g = String(h); if (g > c) c = g; } return c; }
  function isHot(desk, x, y) { for (var i = 0; i < desk.hot.length; i++) if (desk.hot[i].x === x && desk.hot[i].y === y) return true; return false; }
  function neighbour(desk, x, y) { for (var i = 0; i < desk.hot.length; i++) { var dx = Math.abs(desk.hot[i].x - x), dy = Math.abs(desk.hot[i].y - y); if (dx + dy === 1) return i; } return -1; }
  function step(desk, x, y, key) {
    if (x < 0 || y < 0 || y >= desk.rows.length || x >= desk.rows[y].length) return { error: 'outside' };
    if (key === 'enter') { var i = neighbour(desk, x, y); return i >= 0 ? { x: x, y: y, act: { verb: desk.hot[i].verb, arg: desk.hot[i].arg } } : { x: x, y: y, nothing: true }; }
    var dx = key === 'left' ? -1 : key === 'right' ? 1 : 0, dy = key === 'up' ? -1 : key === 'down' ? 1 : 0, nx = x + dx, ny = y + dy, blocked = false;
    if (nx < 0 || ny < 0 || ny >= desk.rows.length || nx >= desk.rows[ny].length) blocked = true;
    else if (isHot(desk, nx, ny)) blocked = true;
    else if (desk.bglyph && desk.bglyph.indexOf(effChar(desk, nx, ny)) >= 0) blocked = true;
    else if (effChar(desk, nx, ny) > effChar(desk, x, y)) blocked = true;
    if (blocked) { nx = x; ny = y; }
    var h = neighbour(desk, nx, ny);
    return { x: nx, y: ny, blocked: blocked, hint: h >= 0 ? desk.hot[h].label + ': press Enter' : '-' };
  }

  /* ---------- the ledger (title_op.c) ---------- */
  function Game(data, files) {
    this.D = parseData(data); this.files = files; this.rows = []; this.last = '0';
    this.base = null; this.reset();
  }
  Game.prototype.reset = function () {
    var D = this.D, i;
    this.st = { clones: [], active: 'none', tears: D.rules.start_tears, prog: [], rec: {}, nrows: 0 };
    for (i = 0; i < D.vehicles.length; i++) this.st.rec[D.vehicles[i].id] = false;
  };
  Game.prototype.living = function (id) { var c = this.st.clones; for (var i = 0; i < c.length; i++) if (!c[i].dead && c[i].id === id) return c[i]; return null; };
  Game.prototype.applyRow = function (row) {   /* false = a bad row (tampered), exactly title_op.c replay_ledger */
    var st = this.st, g = row.split(' | '), k = g.length, i, c;
    if (g[0] === 'GRANT' && k >= 3) st.tears += atol(g[2]);
    else if (g[0] === 'CLONE_NEW' && k >= 4 && st.clones.length < 64) { st.clones.push({ id: cut(g[1], 15), name: cut(g[2], 99), dead: false, haspos: false, px: 0, py: 0, page: 'mothra_base' }); st.tears -= atol(g[3]); }
    else if (g[0] === 'CLONE_DEAD' && k >= 2) { for (i = 0; i < st.clones.length; i++) if (st.clones[i].id === g[1]) st.clones[i].dead = true; if (st.active === g[1]) st.active = 'none'; }
    else if (g[0] === 'ACTIVE' && k >= 2) st.active = cut(g[1], 15);
    else if (g[0] === 'PAGE' && k >= 3) { c = this.living(g[1]); if (!c) return false; c.page = cut(g[2], 39); c.haspos = false; }
    else if ((g[0] === 'BUSTED' || g[0] === 'KO') && k >= 4) { c = this.living(g[1]); var lost = atol(g[2]); if (!c || lost < 0 || lost > this.st.tears) return false; this.st.tears -= lost; c.page = g[0] === 'BUSTED' ? 'jail' : 'hospital'; c.haspos = false; }   /* the row IS the move; g[3] = items lost, 0 until a bag exists */
    else if (g[0] === 'VEHICLE_RECOVERED' && k >= 3) { var v = null; for (i = 0; i < this.D.vehicles.length; i++) if (this.D.vehicles[i].id === g[1] && this.D.vehicles[i].start === 'garage' && !st.rec[g[1]]) v = this.D.vehicles[i]; if (!v) return false; st.rec[v.id] = true; }
    else if (g[0] === 'POS' && k >= 4) { c = this.living(g[1]); if (!c) return false; c.haspos = true; c.px = atol(g[2]); c.py = atol(g[3]); }
    else if (g[0] === 'MISSION_START' && k >= 3 && st.prog.length < 128) st.prog.push({ mid: cut(g[1], 23), clone: cut(g[2], 15), done: false });
    else if (g[0] === 'MISSION_DONE' && k >= 3) { var hit = -1; for (i = 0; i < st.prog.length; i++) if (!st.prog[i].done && st.prog[i].mid === g[1] && st.prog[i].clone === g[2]) hit = i; if (hit < 0) return false; st.prog[hit].done = true; }
    else return false;
    return true;
  };
  Game.prototype.append = function (row) { var h = chain(this.last, row); this.rows.push(row + ' | h=' + h); this.last = h; this.st.nrows++; this.applyRow(row); };
  /* load a ledger text: every link is checked; returns {ok:true} or {ok:false, bad:<1-based row number>} (the house message: LEDGER TAMPERED at row N) */
  Game.prototype.load = function (text) {
    var ls = lines(text).filter(function (l) { return l !== ""; }), i;
    this.reset(); this.rows = []; this.last = '0';
    for (i = 0; i < ls.length; i++) {
      var p = ls[i].indexOf(' | h='); if (p < 0 || ls[i].length - (p + 5) !== 8) { this.reset(); this.rows = []; this.last = '0'; return { ok: false, bad: i + 1 }; }
      var row = ls[i].slice(0, p), hv = ls[i].slice(p + 5);
      if (chain(this.last, row) !== hv) { this.reset(); this.rows = []; this.last = '0'; return { ok: false, bad: i + 1 }; }
      this.last = hv; this.st.nrows++;
      if (!this.applyRow(row)) { this.reset(); this.rows = []; this.last = '0'; return { ok: false, bad: i + 1 }; }
      this.rows.push(ls[i]);
    }
    return { ok: true };
  };
  Game.prototype.text = function () { return this.rows.join('\n') + (this.rows.length ? '\n' : ''); };
  Game.prototype.tears = function () { return this.st.tears; };
  Game.prototype.activeClone = function () { return this.living(this.st.active); };
  /* arrest(id, 'busted'|'ko'): the twin of title_op arrest. BUSTED goes to the jail page, KO to the hospital page; lose busted_pct / ko_pct percent of the tears (at least 1 when any); the row moves the clone. */
  Game.prototype.arrest = function (id, kind) {
    if (kind !== 'busted' && kind !== 'ko') return { ok: false, code: 2, msg: 'kind must be busted or ko' };
    var c = this.living(id); if (!c) return { ok: false, code: 5, msg: 'no such living clone' };
    var ko = kind === 'ko', T = this.st.tears, lost = Math.floor(T * (ko ? this.D.rules.ko_pct : this.D.rules.busted_pct) / 100); if (lost < 1 && T > 0) lost = 1; if (lost > T) lost = T;
    this.append((ko ? 'KO' : 'BUSTED') + ' | ' + c.id + ' | ' + lost + ' | 0');
    return { ok: true, msg: (ko ? 'KO ' : 'BUSTED ') + c.id + ' lost ' + lost + ' tears -> ' + (ko ? 'hospital' : 'jail') };
  };

  /* verbs (title_op.c): each returns {ok, msg, code} */
  Game.prototype.newClone = function (name) {
    name = trim(name || ''); var R = this.D.rules;
    if (!name || utf8(name).length > R.name_max || /[|\x00-\x1f]/.test(name)) return { ok: false, code: 2, msg: 'bad clone name' };
    if (this.st.tears < R.clone_cost) return { ok: false, code: 4, msg: 'not enough tears' };
    if (this.st.clones.length >= 64) return { ok: false, code: 2, msg: 'too many clones' };
    var id = 'c' + (this.st.clones.length + 1);
    this.append('CLONE_NEW | ' + id + ' | ' + cut(name, 200) + ' | ' + R.clone_cost); this.append('ACTIVE | ' + id);
    return { ok: true, msg: 'CLONE ' + id + ' ' + name };
  };
  Game.prototype.pick = function (id) { if (!this.living(id)) return { ok: false, code: 5, msg: 'no such living clone' }; this.append('ACTIVE | ' + cut(id, 40)); return { ok: true, msg: 'ACTIVE ' + id }; };
  Game.prototype.place = function (id, x, y) { if (!this.living(id)) return { ok: false, code: 5 }; if (x < 0 || y < 0 || x > 9999 || y > 9999) return { ok: false, code: 2 }; this.append('POS | ' + cut(id, 15) + ' | ' + x + ' | ' + y); return { ok: true }; };
  Game.prototype.goto = function (id, page) { if (!this.living(id)) return { ok: false, code: 5 }; if (!/^[a-z0-9_]{1,39}$/.test(page)) return { ok: false, code: 2, msg: 'bad page name' }; this.append('PAGE | ' + cut(id, 15) + ' | ' + page); return { ok: true, msg: id + ' PAGE ' + page }; };
  Game.prototype.progress = function (mid, clone, openOnly) { var p = this.st.prog; for (var i = 0; i < p.length; i++) if (p[i].mid === mid && p[i].clone === clone && (!openOnly || !p[i].done)) return i; return -1; };
  Game.prototype.act = function (id, a) {
    var c = this.living(id), D = this.D, i, m, row; if (!c) return { ok: false, code: 5 };
    if (a.indexOf('fulton_') === 0) {
      var vid = a.slice(7), hit = null; for (i = 0; i < D.vehicles.length; i++) if (D.vehicles[i].id === vid && D.vehicles[i].start === 'garage') hit = D.vehicles[i];
      if (!hit) return { ok: true, msg: 'ACT ' + a + ': nothing to recover' };
      if (this.st.rec[hit.id]) return { ok: true, msg: hit.id + ' is already at the base' };
      this.append('VEHICLE_RECOVERED | ' + hit.id + ' | ' + cut(c.id, 15)); var first = 'RECOVERED ' + hit.id + ' ' + hit.name;
      var done = this.finishMission(c, a); return { ok: true, msg: first, extra: done };
    }
    var fin = this.finishMission(c, a); if (fin) return { ok: true, msg: fin };
    for (i = 0; i < D.missions.length; i++) { m = D.missions[i]; if (m.giver === a && this.progress(m.id, c.id, false) < 0) { this.append('MISSION_START | ' + m.id + ' | ' + cut(c.id, 15)); return { ok: true, msg: 'MISSION START ' + m.id + ': ' + m.title }; } }
    return { ok: true, msg: 'ACT ' + a + ': not yet' };
  };
  Game.prototype.finishMission = function (c, a) {   /* a goal ending in * matches by prefix; finishing wins over starting */
    var D = this.D;
    for (var i = 0; i < D.missions.length; i++) { var m = D.missions[i], wild = m.goal.length > 0 && m.goal.slice(-1) === '*';
      if (!(wild ? a.indexOf(m.goal.slice(0, -1)) === 0 : m.goal === a)) continue; if (this.progress(m.id, c.id, true) < 0) continue;
      this.append('MISSION_DONE | ' + m.id + ' | ' + cut(c.id, 15)); this.append('GRANT | tears | ' + m.reward); return 'MISSION DONE ' + m.id + ' +' + m.reward + ' tears'; }
    return null;
  };
  /* the stats page: vehicles AT THE BASE by type */
  Game.prototype.vehicleStats = function () {
    var D = this.D, out = [], total = 0, t, j;
    for (t = 0; t < D.vtypes.length; t++) { var list = []; for (j = 0; j < D.vehicles.length; j++) { var v = D.vehicles[j]; if (v.type === D.vtypes[t].id && (v.start === 'base' || this.st.rec[v.id])) list.push(v); }
      if (list.length) { out.push({ type: D.vtypes[t], vehicles: list }); total += list.length; } }
    return { groups: out, total: total };
  };
  Game.prototype.missionList = function (cloneId) {
    var D = this.D, out = [], i; for (i = 0; i < D.missions.length; i++) { var p = this.progress(D.missions[i].id, cloneId || '', false); out.push({ m: D.missions[i], state: p < 0 ? 'OFFERED' : (this.st.prog[p].done ? 'DONE' : 'STARTED') }); } return out;
  };
  /* the PROJECTION pages (title_op writes rooms rows, room_op builds them): rebuilt from the ledger each time */
  Game.prototype.pageRoom = function (page) {
    var D = this.D, rows = [], i, line = 0;
    if (page === 'menu_vehicles') { var s = this.vehicleStats(), cells = [];
      s.groups.forEach(function (g) { cells.push({ x: 1, y: 2 + 2 * line, kind: 'hotspot', label: g.type.cls + ': ' + cut(g.type.label, 40) + ' x' + g.vehicles.length, verb: 'stub', arg: cut(g.type.id, 23) }); line++; });
      cells.push({ x: 1, y: 2 + 2 * line, kind: 'hotspot', label: 'TOTAL ' + s.total, verb: 'stub', arg: 'total' }); cells.push({ x: 11, y: 4 + 2 * line, kind: 'hotspot', label: 'BACK', verb: 'goto', arg: 'menu_base' }); cells.push({ x: 6, y: 4 + 2 * line, kind: 'spawn', label: 'start', verb: '-', arg: '-' });
      return { w: 13, d: 8 + 2 * s.groups.length, floor: '3', cells: cells }; }
    if (page === 'menu_missions') { var cl = this.activeClone(), ml = this.missionList(cl ? cl.id : ''), cs = [];
      ml.forEach(function (e, n) { cs.push({ x: 1, y: 2 + 2 * n, kind: 'hotspot', label: '[' + e.state + '] ' + cut(e.m.title, 60), verb: 'stub', arg: cut(e.m.id, 23) }); });
      cs.push({ x: 11, y: 4 + 2 * ml.length, kind: 'hotspot', label: 'BACK', verb: 'goto', arg: 'menu_base' }); cs.push({ x: 6, y: 4 + 2 * ml.length, kind: 'spawn', label: 'start', verb: '-', arg: '-' });
      return { w: 13, d: 6 + 2 * (ml.length + 1), floor: '3', cells: cs }; }
    if (page === 'load_clone') { var self = this, lc = [], k = 0;   /* the LOAD CLONE chooser: one hotspot per living clone (verb pick) */
      this.st.clones.forEach(function (c) { if (c.dead) return; lc.push({ x: 1, y: 2 + 2 * k, kind: 'hotspot', label: cut(c.name, 60) + ' (' + c.id + ')' + (c.id === self.st.active ? ' *' : ''), verb: 'pick', arg: c.id }); k++; });
      lc.push({ x: 11, y: 4 + 2 * k, kind: 'hotspot', label: 'BACK', verb: 'goto', arg: 'menu_base' }); lc.push({ x: 6, y: 4 + 2 * k, kind: 'spawn', label: 'start', verb: '-', arg: '-' });
      return { w: 13, d: 8 + 2 * k, floor: '3', cells: lc }; }
    return D.rooms[page] || null;
  };
  Game.prototype.desk = function (page) {
    if (page === 'mothra_base' && this.files && this.files.base) {
      if (!this.base) { var hs = parseHotspots(this.files.base.hotspots); this.base = { rows: lines(this.files.base.map).filter(function (l, i, a) { return !(i === a.length - 1 && l === ''); }), hot: hs.hot, spawn: hs.spawn || { x: 0, y: 0 }, geom: parseGeomCells(this.files.base.geomcells), bglyph: '' }; }
      return this.base; }
    var room = this.pageRoom(page); if (!room) return null; var dk = buildRoom(room), gt = this.files && this.files.geom && this.files.geom[page]; if (gt) dk.geom = parseGeomCells(gt); return dk;   /* a page may have its own true-geometry collision cells (the garage cars) */
  };

  /* ---------- the key driver (title_driver.c): one key code -> the same ops, writes no fact itself ---------- */
  Game.prototype.keyAction = function (code) { var k = this.D.keys; for (var i = 0; i < k.length; i++) if (k[i].code === code) return k[i].act; return null; };
  Game.prototype.key = function (code) {
    var act = this.keyAction(code); if (!act) return { handled: false };
    return this.handle(act);
  };
  Game.prototype.handle = function (act) {
    var c = this.activeClone(), res = { handled: true, msg: '', hint: '-' }, d, s;
    if (!c) { res.msg = 'no active clone: choose NEW CLONE first'; return res; }
    var page = c.page;
    if (act === 'menu' || act === 'back') {
      var to = act === 'menu' ? 'menu_base' : (page.indexOf('menu_') === 0 ? 'mothra_base' : null);
      if (!to || to === page) { res.msg = 'nothing to go back to'; return res; }
      this.goto(c.id, to); page = to; res.msg = '-> ' + to; c = this.living(c.id);
    }
    d = this.desk(page); if (!d) { res.msg = 'no such page ' + page; return res; }
    if (!c.haspos) { this.place(c.id, d.spawn.x, d.spawn.y); }
    if (act === 'menu' || act === 'back') { res.page = page; return res; }
    s = step(d, c.px, c.py, act);
    if (s.error) { res.msg = 'outside the map'; return res; }
    if (act === 'enter') {
      if (s.act) {
        if (s.act.verb === 'pick') { this.pick(s.act.arg); var pc = this.activeClone(); if (pc.page.indexOf('menu_') === 0 || pc.page === 'load_clone') { this.goto(pc.id, 'mothra_base'); res.msg = '-> mothra_base'; } else res.msg = 'ACTIVE ' + pc.id; }
        else if (s.act.verb === 'goto') { this.goto(c.id, s.act.arg); var d2 = this.desk(s.act.arg); if (d2) this.place(c.id, d2.spawn.x, d2.spawn.y); res.msg = '-> ' + s.act.arg; }
        else { var r = this.act(c.id, s.act.arg); res.msg = r.msg; res.extra = r.extra; } }
      else res.msg = 'nothing here';
    } else {
      res.dir = act; if (s.blocked) res.msg = 'blocked'; res.hint = s.hint;
      if (s.x !== c.px || s.y !== c.py) this.place(c.id, s.x, s.y);
    }
    res.page = this.activeClone().page; return res;
  };

  root.Mothra = { Game: Game, parseData: parseData, buildRoom: buildRoom, step: step, chain: chain, fnv: fnv, lines: lines, parseHotspots: parseHotspots, parseGeomCells: parseGeomCells, fields: fields };
  if (typeof module !== 'undefined' && module.exports) module.exports = root.Mothra;
}(typeof window !== 'undefined' ? window : this));
