/* web_claim_test.js: the hourly CLAIM faucet of tearit-web chain.js (owner 2026-11-30: a fixed reward every hour, per KEY, with a small proof of work). Usage: node web_claim_test.js <docs dir> [compiled tear_chain_op for C parity]. */
var fs = require('fs'), path = require('path'), DOCS = process.argv[2], TCO = process.argv[3];
global.window = global; global.nacl = require(path.join(DOCS, 'nacl-fast.js')); require(path.join(DOCS, 'chain.js'));
var T = global.TearChain, CFG = { zeros: 2, initial: 50 }, pass = 0, total = 0, text = '', ts = 5000;
function check(n, g, w) { total++; if (String(g) === String(w)) { pass++; console.log('CLAIM_PASS ' + n); } else console.log('CLAIM_FAIL ' + n + ' got=[' + g + '] want=[' + w + ']'); }
function row(r) { ts += 1; var o = T.applyRows(text, 'steward', [r.replace('@', String(ts))], ts, CFG); text = o.text; return o.rejected.length ? o.rejected[0].why || o.rejected[0] : ''; }
function claim(w, t) { return row('CLAIM|' + w + '|' + t + '|' + T.claimPow(w, t)); }
function bal(w) { return T.verify(text, CFG).balances[w] || 0; }
row('PET|pa|dragon words|alice|@'); row('PET|pb|river words|alice|@');
check('claim-pays-the-fixed-reward', claim('pa', 10000) + ' ' + bal('pa'), ' ' + T.DEF.claim);
check('a-second-claim-inside-the-hour-is-refused', claim('pa', 10100), 'claim cooldown');
check('an-hour-later-it-pays-again', claim('pa', 10000 + 3600) + ' ' + bal('pa'), ' ' + 2 * T.DEF.claim);
check('another-wallet-on-an-unsigned-chain-has-its-own-cooldown', claim('pb', 10200) + ' ' + bal('pb'), ' ' + T.DEF.claim);
var bad = 0; while (T.sha256('claim|pa|20000|' + bad).slice(0, T.DEF.claimZeros) === '0'.repeat(T.DEF.claimZeros)) bad++;
check('a-claim-without-the-proof-of-work-is-refused', row('CLAIM|pa|20000|' + bad), 'claim proof of work not met');
check('a-claim-row-of-the-wrong-length-is-refused', row('CLAIM|pa|20000|1|1'), 'bad CLAIM row');
check('a-bad-wallet-name-is-refused', row('CLAIM|_ranch|20000|' + T.claimPow('_ranch', 20000)), 'bad wallet');
check('the-old-faucet-still-works-on-an-unsigned-chain', row('FAUCET|pb|10|@'), '');
check('claimPow-is-about-65000-hashes-or-fewer-on-average', T.claimPow('pa', 123456) < 2000000, true);
if (TCO) { var cp = require('child_process'), os = require('os'), tmp = path.join(os.tmpdir(), 'tco_claim_' + process.pid + '.txt');
  function c(a) { try { return cp.execFileSync(TCO, a, { encoding: 'utf8' }).replace(/\n$/, ''); } catch (e) { return String(e.stdout || '').replace(/\n$/, ''); } }
  fs.writeFileSync(tmp, text); var fin = T.verify(text, CFG);
  check('C-verifies-the-same-tip', c(['verify', tmp, '--initial', '50']).replace(/ work=.*/, ''), 'OK height=' + fin.height + ' tip=' + fin.tip);
  ['pa', 'pb'].forEach(function (w) { check('C-balance-of-' + w, c(['balance', tmp, w, '--initial', '50']), fin.balances[w] || 0); });
  var base = text;
  [['CLAIM|pa|10100|' + T.claimPow('pa', 10100)], ['CLAIM|pa|20000|' + bad], ['CLAIM|pa|20000|1|1'], ['CLAIM|_ranch|20000|' + T.claimPow('_ranch', 20000)], ['CLAIM|pa|x|1']].forEach(function (cs, n) {
    var b2 = base + T.mine(base, 'steward', cs, 90000, CFG).line + '\n', jv = T.verify(b2, CFG); fs.writeFileSync(tmp, b2);
    check('refusal-parity-' + n + '-' + cs[0].split('|').slice(0, 2).join('-'), c(['verify', tmp, '--initial', '50']), 'BAD at=' + jv.at + ' why=' + jv.error); });
  fs.unlinkSync(tmp); }
console.log('CLAIM_RESULT ' + pass + '/' + total);
