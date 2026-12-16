// verify_chain.js: read-only exchange view. Verifies a chain file with the page's own chain.js (same bytes, copied and checked by cmp in the harness) and writes the view.
// usage: node verify_chain.js <chain.txt> <rates.txt> <view.txt>      view lines: status|ok|refused, height|N, tip|H, balance|W|AMT, offer|ID|MAKER|GIVE|LEFT|GET|GETAMT|EXPIRES, rate|FROM|TO|PER
var fs = require('fs'), path = require('path');
var dir = __dirname;
global.window = global; global.nacl = require(path.join(dir, 'nacl-fast.js')); require(path.join(dir, 'chain.js'));
var chainFile = process.argv[2], ratesFile = process.argv[3], outFile = process.argv[4];
var lines = [], text = null, v = null, why = '';
try { text = fs.readFileSync(chainFile, 'utf8'); } catch (e) { why = 'no chain file'; }
if (text !== null) {
  try { v = TearChain.verify(text, { zeros: 2, initial: 50 }); } catch (e) { why = 'verify threw: ' + e.message; }
  if (v && !v.ok) why = 'verify refused' + (v.why ? ': ' + v.why : (v.error ? ': ' + v.error : ''));
}
if (!v || !v.ok) {
  lines.push('status|refused|' + (why || 'not verified'));
} else {
  lines.push('status|ok');
  lines.push('height|' + v.height);
  lines.push('tip|' + String(v.tip).slice(0, 16));
  Object.keys(v.balances).sort().forEach(function (w) { lines.push('balance|' + w + '|' + v.balances[w]); });
  /* open offers from the page's own offers view (expired ones are already left out there) */
  (v.offers || []).forEach(function (o) { lines.push('offer|' + o.id + '|' + o.maker + '|' + o.give + '|' + o.left + '|' + o.get + '|' + o.getAmt + '|' + o.expires); });
  try {
    fs.readFileSync(ratesFile, 'utf8').split('\n').forEach(function (l) {
      var p = l.split('|'); if (p[0] === 'RATE' && p.length >= 5) lines.push('rate|' + p[1] + '|' + p[2] + '|' + p[3]);
    });
  } catch (e) { lines.push('rate|none|none|0'); }
}
fs.writeFileSync(outFile, lines.join('\n') + '\n');
process.exit(0);
