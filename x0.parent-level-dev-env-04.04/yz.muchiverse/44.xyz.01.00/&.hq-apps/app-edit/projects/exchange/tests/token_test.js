// token_test.js: PAL-CHAIN-STANDARD sec. 10 on a SCRATCH signed chain (TOKEN, MINT, XFER, OFFER, FILL, CANCEL). The live chain is never written.
// Offers expire after 3 blocks in this test (cfg.offerTTL); the real default is 200 (chain.js DEF).
var assert = require('assert');
var path = require('path');
global.window = global; global.nacl = require(path.join(__dirname, '../ops/nacl-fast.js')); require(path.join(__dirname, '../ops/chain.js'));
var C = TearChain, cfg = { zeros: 2, initial: 50, offerTTL: 3 }, t0 = 1800000000;
var K = { alice: C.newKey(), bob: C.newKey(), tsotsbank: C.newKey(), mallory: C.newKey() };
var nonce = { alice: 0, bob: 0, tsotsbank: 0, mallory: 0 };
var text = C.mine('', 'tearit', ['SIGNING|1|token-test'], t0, cfg).line + '\n', cid = C.chainId(text), clock = t0;
function sign(who, inner) { nonce[who] += 1; return C.signRow(K[who].sec, cid, inner, nonce[who]); }
function step(rows) { clock += 1; var r = C.applyRows(text, 'steward', rows, clock, cfg); text = r.text; return r; }
function ok(r, what) { if (r.accepted.length !== rows_n(r)) { console.log('REJECTED', what, JSON.stringify(r.rejected)); } assert.strictEqual(r.accepted.length, rows_n(r), what + ' should be accepted'); }
function rows_n(r) { return r.accepted.length + r.rejected.length; }
function refused(r, what) { assert.strictEqual(r.accepted.length, 0, what + ' should be refused'); return r.rejected[0] ? (r.rejected[0].why || 'refused') : 'refused'; }
// setup: three names, the coin, and the token
ok(step([sign('alice', 'KEY|alice|' + K.alice.pub + '|' + t0)]), 'KEY alice');
ok(step([sign('bob', 'KEY|bob|' + K.bob.pub + '|' + t0)]), 'KEY bob');
ok(step([sign('tsotsbank', 'KEY|tsotsbank|' + K.tsotsbank.pub + '|' + t0)]), 'KEY tsotsbank');
ok(step([sign('alice', 'FAUCET|alice|500|' + t0)]), 'FAUCET alice 500 coin');
ok(step([sign('tsotsbank', 'TOKEN|TSOTS|tsotsbank|1000|' + t0)]), 'TOKEN TSOTS cap 1000');
ok(step([sign('tsotsbank', 'MINT|TSOTS|bob|300|' + t0 + '|m1')]), 'MINT 300 TSOTS to bob');
// happy path: bob offers 100 TSOTS for 50 coin; alice fills all of it
var offer = sign('bob', 'OFFER|o1|bob|TSOTS|100|COIN|50|' + t0);
ok(step([offer]), 'OFFER o1');
ok(step([sign('alice', 'ACCEPT|o1|alice|100|' + t0 + '|f1')]), 'FILL o1 (all)');
var v = C.verify(text, cfg);
assert.strictEqual(v.ok, true, 'chain verifies');
assert.strictEqual(v.balances.alice, 450, 'alice paid 50 coin');
assert.strictEqual(v.balances.bob, 50, 'bob received 50 coin');
assert.strictEqual(v.tokens.TSOTS.hold.alice, 100, 'alice received 100 TSOTS');
assert.strictEqual(v.tokens.TSOTS.hold.bob, 200, 'bob keeps 200 TSOTS');
assert.strictEqual(v.tokens.TSOTS.minted, 300, 'minted 300');
assert.strictEqual(v.offers.length, 0, 'o1 is closed');
console.log('positive: fill ok; alice 450 coin + 100 TSOTS, bob 50 coin + 200 TSOTS, minted 300');
// refusals
console.log('negative 1: refill a closed offer:', refused(step([sign('alice', 'ACCEPT|o1|alice|10|' + t0 + '|f2')]), 'refill'));
console.log('negative 2: MINT over the cap:', refused(step([sign('tsotsbank', 'MINT|TSOTS|bob|999999|' + t0 + '|m2')]), 'over cap'));
console.log('negative 3: a duplicate TOKEN symbol:', refused(step([sign('tsotsbank', 'TOKEN|TSOTS|tsotsbank|5|' + t0)]), 'duplicate token'));
console.log('negative 4: mallory moves bob\'s TSOTS:', refused(step([sign('mallory', 'XFER|TSOTS|bob|mallory|10|' + t0 + '|x1')]), 'wrong signer'));
// partial fill that does not divide: bob offers 10 TSOTS for 3 coin; alice fills 1 (1*3/10 is not whole)
ok(step([sign('bob', 'OFFER|o2|bob|TSOTS|10|COIN|3|' + t0)]), 'OFFER o2');
console.log('negative 5: fill that does not divide:', refused(step([sign('alice', 'ACCEPT|o2|alice|1|' + t0 + '|f3')]), 'uneven fill'));
// reserve: bob has 200 TSOTS, 10 reserved by o2, so 190 are free
console.log('negative 6: offer more than is free (195 of 190):', refused(step([sign('bob', 'OFFER|o3|bob|TSOTS|195|COIN|10|' + t0)]), 'reserve'));
// expiry: o2 was made at block h, expires at h + 3; after 4 more blocks a fill is refused and the reserve is released
for (var k = 0; k < 4; k++) ok(step([sign('alice', 'MSG|alice|tick|tick ' + k + '|' + clock)]), 'tick block ' + k);
console.log('negative 7: fill after expiry:', refused(step([sign('alice', 'ACCEPT|o2|alice|1|' + t0 + '|f4')]), 'expired'));
var v2 = C.verify(text, cfg);
assert.strictEqual(v2.offers.length, 0, 'an expired offer is no longer open');
ok(step([sign('bob', 'OFFER|o4|bob|TSOTS|200|COIN|10|' + t0)]), 'OFFER o4 for all free TSOTS after expiry released the reserve');
var v3 = C.verify(text, cfg);
assert.strictEqual(v3.ok, true, 'chain still verifies');
assert.strictEqual(v3.balances.alice, 450, 'no coin moved in the refusals');
assert.strictEqual(v3.tokens.TSOTS.hold.bob, 200, 'no TSOTS moved in the refusals');
console.log('negative controls passed; balances unchanged: alice 450 coin, bob 50 coin, bob 200 TSOTS');
