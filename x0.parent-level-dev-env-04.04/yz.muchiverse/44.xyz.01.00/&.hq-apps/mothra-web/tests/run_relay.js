/* run_relay.js (2026-12-13): the parity runner of the harness case web_mothra. Runs the SAME key relays the C driver (ops/title_driver.c) reads through docs/game.js
 * and writes the ledger text, so the two ledgers can be compared byte for byte.
 *   node run_relay.js <app_dir> <out_ledger> <clone name> <relay file> [<relay file> ...]   (an argument clone:<Name> makes another clone at that point, as title_op new_clone does)
 * Data come from the HOUSE files in <app_dir> (the same bytes the page publishes under docs/data). Relay lines are "<key> <ms>"; every line is one key. */
var fs = require('fs'), path = require('path');
var M = require(path.join(__dirname, '..', 'docs', 'game.js'));
var app = process.argv[2], out = process.argv[3], name = process.argv[4], relays = process.argv.slice(5);
function rd(f) { return fs.readFileSync(path.join(app, f), 'utf8'); }
var maps = path.join(app, 'maps');
var data = { options: rd('options.pdl'), missions: rd('missions.pdl'), vehicles: rd('vehicles.pdl'), keys: rd('keys.pdl'), rooms: fs.existsSync(path.join(app, 'rooms.pdl')) ? rd('rooms.pdl') : fs.readFileSync(path.join(__dirname, '..', 'docs', 'data', 'rooms.pdl'), 'utf8') };
var gcp = path.join(maps, 'garage', 'geom_cells.txt'); var files = { geom: { garage: fs.existsSync(gcp) ? fs.readFileSync(gcp, 'utf8') : '' }, base: { map: fs.readFileSync(path.join(maps, 'mothra_base', 'map.txt'), 'utf8'), hotspots: fs.readFileSync(path.join(maps, 'mothra_base', 'hotspots.txt'), 'utf8'), geomcells: fs.readFileSync(path.join(maps, 'mothra_base', 'geom_cells.txt'), 'utf8') } };
var g = new M.Game(data, files), r = g.newClone(name);
if (!r.ok) { console.error('new clone failed: ' + r.msg); process.exit(2); }
relays.forEach(function (f) { if (f.indexOf('arrest:') === 0) { var ap = f.split(':'); var ar = g.arrest(ap[1], ap[2]); if (!ar.ok) { console.error('arrest failed: ' + ar.msg); process.exit(2); } return; } if (f.indexOf('clone:') === 0) { var rr = g.newClone(f.slice(6)); if (!rr.ok) { console.error('new clone failed: ' + rr.msg); process.exit(2); } return; } M.lines(fs.readFileSync(f, 'utf8')).forEach(function (l) { if (!l) return; g.key(parseInt(l, 10)); }); });
fs.writeFileSync(out, g.text());
var c = g.activeClone(); console.log('tears=' + g.tears() + ' page=' + (c ? c.page : '-') + ' pos=' + (c && c.haspos ? c.px + ' ' + c.py : 'none'));
