/* tear_word_gen (2026-12-08): makes fixtures/tear_word_chain.txt, a REAL zeros=2 chain with TEACH rows and THREE hangman word duels (different pets, different vocabularies, unequal Elo after the first), mined by chain.js, and prints the JS truth the parity case pins:
   node fixtures/tear_word_gen.js fixtures/tear_word_chain.txt
   The C op tear_chain_op must verify the same file and give the same balances and word state (harness case tear_word_parity). */
global.window = global; require(__dirname + '/../../../../&.hq-apps/tearit-web/docs/chain.js');
var T = TearChain, cfg = { zeros: 2 }, ch = '', ts = 2000, fs = require('fs');
function add(rows) { var m = T.mine(ch, 'minr', rows, ts++, cfg); if (!m.ok) { console.error('MINE FAIL', m.error); process.exit(1); } var t = ch + m.line + '\n', v = T.verify(t, cfg); if (!v.ok) { console.error('REFUSED', v.error, rows.join(' ; ')); process.exit(1); } ch = t; return v; }
add([]); add(['FAUCET|ann|1000|1', 'FAUCET|bob|1000|2', 'FAUCET|cat|1000|3']);
add(['PET|rex|alpha beta|ann|4', 'PET|tia|gamma delta|bob|5', 'PET|kai|eps zeta|cat|6', 'FAUCET|rex|900|7', 'FAUCET|tia|900|8', 'FAUCET|kai|900|9']);
add(['TEACH|rex|the|ann|10', 'TEACH|rex|and|ann|10', 'TEACH|rex|lord|ann|10', 'TEACH|rex|said|ann|10', 'TEACH|rex|set|ann|10', 'TEACH|rex|out|ann|10', 'TEACH|rex|had|ann|10', 'TEACH|rex|you|ann|10', 'TEACH|rex|king|ann|10', 'TEACH|rex|wide|ann|10']);
add(['TEACH|kai|the|cat|11', 'TEACH|kai|that|cat|11', 'TEACH|kai|they|cat|11', 'TEACH|kai|people|cat|11']);
var ids = ['d1', 'd2', 'd3'], pairs = [['rex', 'ann', 'tia', 'bob'], ['kai', 'cat', 'rex', 'ann'], ['tia', 'bob', 'kai', 'cat']], v, k;
for (k = 0; k < 3; k++) { var p = pairs[k];
  add(['ARENA|' + ids[k] + '|hang|' + p[1] + '|20']); add(['JOIN|' + ids[k] + '|' + p[0] + '|' + p[1] + '|21', 'JOIN|' + ids[k] + '|' + p[2] + '|' + p[3] + '|22']);
  add([]); add([]); add([]); v = add(['FIGHT|' + ids[k] + '|' + p[1] + '|23']); }
fs.writeFileSync(process.argv[2], ch);
var out = ['TIP ' + v.tip, 'HEIGHT ' + v.height];
['ann', 'bob', 'cat', 'rex', 'tia', 'kai', '_ranch'].forEach(function (n) { out.push('BAL ' + n + ' ' + (v.balances[n] || 0)); });
['rex', 'tia', 'kai'].forEach(function (n) { var q = v.pets[n], ws = Object.keys(q.words).sort().map(function (w) { return w + ':' + q.words[w]; }).join(','); out.push('WS ' + n + '|' + q.welo + '|' + q.wW + '-' + q.wL + '|' + ws); });
['d1', 'd2', 'd3'].forEach(function (d) { out.push('DUEL ' + d + ' ' + v.arenas[d].duel.phrase + ' winner=' + v.arenas[d].winners[0] + ' pts=' + v.arenas[d].duel.pts.join('-') + ' gain=' + v.arenas[d].duel.gain); });
console.log(out.join('\n'));
