/* check_ledger.js: load a ledger text with docs/game.js and print what title_op replay prints ("tears=N clones=N active=cX") or "LEDGER TAMPERED at row N".
 *   node check_ledger.js <app_dir> <ledger file> */
var fs = require('fs'), path = require('path'); var M = require(path.join(__dirname, '..', 'docs', 'game.js'));
var app = process.argv[2];
function rd(f) { return fs.readFileSync(path.join(app, f), 'utf8'); }
var g = new M.Game({ options: rd('options.pdl'), missions: rd('missions.pdl'), vehicles: rd('vehicles.pdl'), keys: rd('keys.pdl'), rooms: '' }, null);
var r = g.load(fs.readFileSync(process.argv[3], 'utf8'));
if (!r.ok) { console.log('LEDGER TAMPERED at row ' + r.bad); process.exit(3); }
var living = g.st.clones.filter(function (c) { return !c.dead; }).length;
console.log('tears=' + g.tears() + ' clones=' + living + ' active=' + g.st.active);
