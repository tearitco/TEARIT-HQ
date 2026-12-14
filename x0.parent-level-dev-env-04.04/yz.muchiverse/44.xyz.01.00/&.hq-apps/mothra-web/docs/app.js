/* app.js - the shared loader of the Mothra Base web pages: fetch the published house data, build a Game, keep the ledger in this browser (localStorage) and as a file.
 * No network except the page's own static data/ files. No chain, no key, no wallet in this version (OFFLINE mode, design W5/section 4.3). */
(function (root) {
  'use strict';
  var STORE = 'mothra.ledger.v1';
  function get(url) { return new Promise(function (ok, bad) { var x = new XMLHttpRequest(); x.open('GET', url); x.onload = function () { x.status >= 200 && x.status < 300 ? ok(x.responseText) : bad(new Error(url + ' ' + x.status)); }; x.onerror = function () { bad(new Error(url + ' failed')); }; x.send(); }); }
  var NAMES = ['options.pdl', 'missions.pdl', 'vehicles.pdl', 'keys.pdl', 'rooms.pdl', 'map.txt', 'hotspots.txt', 'geom_cells.txt', 'garage_geom_cells.txt', 'garage_geometry.pdl', 'base_geometry.pdl', 'base_vehicles.pdl', 'base_biomes.pdl', 'base_layers.pdl'];
  function loadData(prefix) {
    return Promise.all(NAMES.map(function (n) { return get((prefix || '') + 'data/' + n); })).then(function (t) { var d = {}; NAMES.forEach(function (n, i) { d[n] = t[i]; }); return d; });
  }
  function makeGame(d) {
    var data = { options: d['options.pdl'], missions: d['missions.pdl'], vehicles: d['vehicles.pdl'], keys: d['keys.pdl'], rooms: d['rooms.pdl'] };
    var files = { geom: { garage: d['garage_geom_cells.txt'] }, base: { map: d['map.txt'], hotspots: d['hotspots.txt'], geomcells: d['geom_cells.txt'] } };
    var g = new Mothra.Game(data, files), saved = null; try { saved = root.localStorage.getItem(STORE); } catch (e) {}
    var status = { ok: true, restored: false };
    if (saved) { var r = g.load(saved); if (r.ok) status.restored = true; else { status = { ok: false, bad: r.bad }; g = new Mothra.Game(data, files); } }
    return { game: g, status: status, raw: d };
  }
  function save(g) { try { root.localStorage.setItem(STORE, g.text()); } catch (e) {} }
  function wipe() { try { root.localStorage.removeItem(STORE); } catch (e) {} }
  function download(name, text) { var a = document.createElement('a'); a.href = 'data:text/plain;charset=utf-8,' + encodeURIComponent(text); a.download = name; document.body.appendChild(a); a.click(); document.body.removeChild(a); }
  root.MothraApp = { loadData: loadData, makeGame: makeGame, save: save, wipe: wipe, download: download, STORE: STORE };
}(window));
