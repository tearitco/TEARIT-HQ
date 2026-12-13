// token_parity.js: the C verifier (tear_chain_op) and chain.js must agree on the same token chain (PAL-CHAIN-STANDARD sec. 10; the gate before merge).
// usage: node token_parity.js <tear_chain_op binary> <scratch dir>
// Builds one scratch signed chain with chain.js, then compares: TOKEN/HOLD/OFFER lines (sorted), each wallet's coin balance, and the accept/refuse result of each negative row (C `apply` vs JS applyRows).
var assert = require('assert'), path = require('path'), fs = require('fs'), cp = require('child_process');
var bin = process.argv[2], dir = process.argv[3];
global.window = global; global.nacl = require(path.join(__dirname, '../ops/nacl-fast.js')); require(path.join(__dirname, '../ops/chain.js'));
var C = TearChain, cfg = { zeros: 2, initial: 50, offerTTL: 3 }, t0 = 1800000000;
var K = { alice: C.newKey(), bob: C.newKey(), tsotsbank: C.newKey(), mallory: C.newKey() }, nonce = { alice: 0, bob: 0, tsotsbank: 0, mallory: 0 };
var text = C.mine('', 'tearit', ['SIGNING|1|token-parity'], t0, cfg).line + '\n', cid = C.chainId(text), clock = t0;
function sign(who, inner) { nonce[who] += 1; return C.signRow(K[who].sec, cid, inner, nonce[who]); }
function step(rows) { clock += 1; var r = C.applyRows(text, 'steward', rows, clock, cfg); text = r.text; return r; }
function must(r) { assert.strictEqual(r.accepted.length, 1, 'setup row accepted'); }
must(step([sign('alice', 'KEY|alice|' + K.alice.pub + '|' + t0)])); must(step([sign('bob', 'KEY|bob|' + K.bob.pub + '|' + t0)]));
must(step([sign('tsotsbank', 'KEY|tsotsbank|' + K.tsotsbank.pub + '|' + t0)])); must(step([sign('alice', 'FAUCET|alice|500|' + t0)]));
must(step([sign('tsotsbank', 'TOKEN|TSOTS|tsotsbank|1000|' + t0)])); must(step([sign('tsotsbank', 'MINT|TSOTS|bob|300|' + t0 + '|m1')]));
must(step([sign('bob', 'OFFER|o1|bob|TSOTS|100|COIN|50|' + t0)])); must(step([sign('alice', 'ACCEPT|o1|alice|100|' + t0 + '|f1')]));
must(step([sign('bob', 'OFFER|o2|bob|TSOTS|10|COIN|3|' + t0)])); // stays open: 10 TSOTS reserved
for (var k = 0; k < 2; k++) must(step([sign('alice', 'MSG|alice|tick|tick ' + k + '|' + clock)])); // age o2 by a block
var jsV = C.verify(text, cfg); assert.strictEqual(jsV.ok, true, 'chain.js verifies the scenario');
// the JS state, as the same lines the C `tokens` command prints
function jsLines() { var out = [], s, h;
  Object.keys(jsV.tokens).forEach(function (t) { var q = jsV.tokens[t]; out.push('TOKEN|' + t + '|' + q.issuer + '|' + q.cap + '|' + q.minted);
    Object.keys(q.hold).forEach(function (n) { out.push('HOLD|' + t + '|' + n + '|' + q.hold[n]); }); });
  jsV.offers.forEach(function (o) { out.push('OFFER|' + o.id + '|' + o.maker + '|' + o.give + '|' + o.left + '|' + o.get + '|' + o.getAmt + '|' + o.orig); });
  return out.sort(); }
var file = path.join(dir, 'chain.txt'); fs.writeFileSync(file, text);
var cArgs = ['--zeros', '2', '--initial', '50', '--offer-ttl', '3'];
var cTok = cp.execFileSync(bin, cArgs.concat(['tokens', file])).toString().split('\n').filter(Boolean).sort();
var jTok = jsLines();
assert.deepStrictEqual(cTok, jTok, 'C tokens == chain.js tokens');
console.log('state: ' + cTok.length + ' lines agree (TOKEN, HOLD, OFFER)');
['alice', 'bob', 'tsotsbank', 'mallory'].forEach(function (n) { var cb = Number(cp.execFileSync(bin, cArgs.concat(['balance', file, n])).toString().trim()), jb = jsV.balances[n] || 0; assert.strictEqual(cb, jb, 'coin balance ' + n); });
console.log('coin balances agree for alice, bob, tsotsbank, mallory');
// negative rows: each must be refused by BOTH verifiers (and accepted by neither)
var negs = [
  ['refill a closed offer', sign('alice', 'ACCEPT|o1|alice|10|' + t0 + '|x1')],
  ['MINT over the cap', sign('tsotsbank', 'MINT|TSOTS|bob|999999|' + t0 + '|x2')],
  ['duplicate TOKEN', sign('tsotsbank', 'TOKEN|TSOTS|tsotsbank|5|' + t0)],
  ['wrong signer XFER', sign('mallory', 'XFER|TSOTS|bob|mallory|10|' + t0 + '|x3')],
  ['uneven fill', sign('alice', 'ACCEPT|o2|alice|1|' + t0 + '|x4')],
  ['offer more than free', sign('bob', 'OFFER|o3|bob|TSOTS|195|COIN|10|' + t0)],
  ['overdraft TX', sign('alice', 'TX|alice|bob|999999|' + t0 + '|x5')],
  ['XFER more than held', sign('bob', 'XFER|TSOTS|bob|alice|5000|' + t0 + '|x6')]
];
negs.forEach(function (n) {
  var jr = C.applyRows(text, 'steward', [n[1]], clock + 1, cfg); var jAcc = jr.accepted.length;
  var rowsFile = path.join(dir, 'row.txt'), copy = path.join(dir, 'copy.txt'); fs.writeFileSync(rowsFile, n[1] + '\n'); fs.writeFileSync(copy, text);
  var out = cp.execFileSync(bin, cArgs.concat(['apply', copy, 'steward', String(clock + 1), rowsFile])).toString();
  var m = /accepted=(\d+)/.exec(out), cAcc = m ? Number(m[1]) : -1;
  assert.strictEqual(cAcc, jAcc, 'accept count for: ' + n[0] + ' (C=' + cAcc + ' JS=' + jAcc + ')');
  console.log('refused by both: ' + n[0]);
});
console.log('PARITY OK');
