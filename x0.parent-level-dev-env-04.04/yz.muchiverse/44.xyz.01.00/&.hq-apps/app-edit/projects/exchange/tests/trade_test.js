// trade-test.js: a trade is a signed TX row on a signed chain. Scratch chain only; the live chain is never written.
var assert = require('assert');
global.window = global; global.nacl = require('../ops/nacl-fast.js'); require('../ops/chain.js');
var C = TearChain, cfg = { zeros: 2, initial: 50 }, ts0 = 1800000000;
var alice = C.newKey(), mallory = C.newKey();
var g = C.mine('', 'tearit', ['SIGNING|1|trade-test'], ts0, cfg);
var text = g.line + '\n', cid = C.chainId(text);
function step(rows, ts) { var r = C.applyRows(text, 'steward', rows, ts, cfg); text = r.text; return r; }
// 1. bind the name alice to her key (signed by that key)
var r1 = step([C.signRow(alice.sec, cid, 'KEY|alice|' + alice.pub + '|' + ts0, 1)], ts0 + 1);
assert.strictEqual(r1.accepted.length, 1, 'KEY accepted');
// 2. fund alice by faucet (signed by alice, on her own wallet)
var r2 = step([C.signRow(alice.sec, cid, 'FAUCET|alice|500|' + (ts0 + 2), 2)], ts0 + 2);
assert.strictEqual(r2.accepted.length, 1, 'FAUCET accepted');
// 3. the trade: alice sends 100 to bob, signed by alice
var trade = C.signRow(alice.sec, cid, 'TX|alice|bob|100|' + (ts0 + 3) + '|t1', 3);
var r3 = step([trade], ts0 + 3);
assert.strictEqual(r3.accepted.length, 1, 'signed TX accepted');
var v = C.verify(text, cfg);
assert.strictEqual(v.ok, true, 'chain verifies after the trade');
assert.strictEqual(v.balances.alice, 400, 'alice 500 - 100');
assert.strictEqual(v.balances.bob, 100, 'bob got 100');
console.log('positive: trade accepted, alice 400, bob 100, chain ok, height', v.height);
// 4. negative: alice tries to spend more than she has
var r4 = step([C.signRow(alice.sec, cid, 'TX|alice|bob|999999|' + (ts0 + 4) + '|t2', 4)], ts0 + 4);
assert.strictEqual(r4.accepted.length, 0, 'overdraft refused');
console.log('negative 1: overdraft refused:', r4.rejected[0] ? r4.rejected[0].why || JSON.stringify(r4.rejected[0]) : 'refused');
// 5. negative: mallory signs a TX that spends alice's coins
var r5 = step([C.signRow(mallory.sec, cid, 'TX|alice|mallory|50|' + (ts0 + 5) + '|t3', 1)], ts0 + 5);
assert.strictEqual(r5.accepted.length, 0, 'a row signed by the wrong key refused');
console.log('negative 2: wrong-key trade refused');
// 6. the frozen record: the verified chain still holds the balances
var v2 = C.verify(text, cfg);
assert.strictEqual(v2.balances.alice, 400, 'refused rows left no trace');
console.log('negative controls passed; balances unchanged: alice', v2.balances.alice, 'bob', v2.balances.bob);
