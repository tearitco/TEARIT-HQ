// sigop_trade_test.js: a trade signed by the PHONE's signer (ops/trade_sign.js + sig_op key file) is accepted by the chain.
// Scratch chain and scratch key only. The passphrase is a test value and is passed by environment only.
var assert = require('assert'), cp = require('child_process'), fs = require('fs'), os = require('os'), path = require('path');
global.window = global; global.nacl = require('../ops/nacl-fast.js'); require('../ops/chain.js');
var C = TearChain, cfg = { zeros: 2, initial: 50 }, ts0 = 1800000000;
var SIG_OP = path.join(__dirname, '../../../../../&.widgits/_shared-lib/ops/+x/sig_op.+x');
var SIGNER = path.join(__dirname, '../ops/trade_sign.js');
var base = process.env.CLAUDE_JOB_DIR ? path.join(process.env.CLAUDE_JOB_DIR, 'tmp') : os.tmpdir();
var dir = fs.mkdtempSync(path.join(base, 'sigop-trade-'));
var PASS = 'scratch-test-only-passphrase';
function run(file, args, pass) { var env = Object.assign({}, process.env); if (pass === undefined) env.SIG_PASSPHRASE = PASS; else env.SIG_PASSPHRASE = pass; return cp.spawnSync(process.execPath, [file].concat(args), { env: env, encoding: 'utf8' }); }
// 1. a key made by sig_op, mode 0600, the public half printed
var key = path.join(dir, 'alice.key');
var kg = cp.spawnSync(SIG_OP, ['keygen', key], { env: Object.assign({}, process.env, { SIG_PASSPHRASE: PASS }), encoding: 'utf8' });
assert.strictEqual(kg.status, 0, 'keygen ok');
assert.strictEqual((fs.statSync(key).mode & 0o777).toString(8), '600', 'key file is 0600');
var pub = cp.spawnSync(SIG_OP, ['pubkey', key], { env: Object.assign({}, process.env, { SIG_PASSPHRASE: PASS }), encoding: 'utf8' }).stdout.trim();
assert.ok(/^[0-9a-f]{64}$/.test(pub), 'public key is 64 hex');
console.log('key: 0600, public', pub.slice(0, 12) + '...');
// 2. a chain: SIGNING, then bind alice to her key, fund her, then the trade is signed by the phone signer
var g = C.mine('', 'tearit', ['SIGNING|1|sigop-trade-test'], ts0, cfg);
var text = g.line + '\n', cid = C.chainId(text);
function signed(inner, nonce) { var r = run(SIGNER, [key, cid, String(nonce), inner]); assert.strictEqual(r.status, 0, 'signer ok: ' + r.stderr); return r.stdout.trim(); }
function step(rows, ts) { var r = C.applyRows(text, 'steward', rows, ts, cfg); text = r.text; return r; }
assert.strictEqual(step([signed('KEY|alice|' + pub + '|' + ts0, 1)], ts0 + 1).accepted.length, 1, 'KEY accepted');
assert.strictEqual(step([signed('FAUCET|alice|500|' + (ts0 + 2), 2)], ts0 + 2).accepted.length, 1, 'FAUCET accepted');
var trade = signed('TX|alice|bob|100|' + (ts0 + 3) + '|t1', 3);
assert.strictEqual(step([trade], ts0 + 3).accepted.length, 1, 'phone-signed TX accepted');
var v = C.verify(text, cfg);
assert.strictEqual(v.ok, true, 'chain verifies');
assert.strictEqual(v.balances.alice, 400, 'alice 500 - 100');
assert.strictEqual(v.balances.bob, 100, 'bob got 100');
console.log('positive: phone-signed trade accepted; alice 400, bob 100; chain ok, height', v.height);
// 3. negative: the wrong passphrase makes no row at all
var bad = run(SIGNER, [key, cid, '4', 'TX|alice|bob|5|' + (ts0 + 4) + '|t2'], 'not-the-passphrase');
assert.notStrictEqual(bad.status, 0, 'wrong passphrase refused');
assert.strictEqual(bad.stdout, '', 'no row printed');
console.log('negative 1: wrong passphrase -> exit ' + bad.status + ', no row');
// 4. negative: a row whose signature is for other bytes is refused by the chain
var fresh = signed('TX|alice|bob|100|' + (ts0 + 5) + '|t4', 5); var parts = fresh.split('|'); parts[3] = (parts[3][0] === '0' ? '1' : '0') + parts[3].slice(1); var forged = parts.join('|');
var rf = step([forged], ts0 + 5);
assert.strictEqual(rf.accepted.length, 0, 'tampered signature refused'); assert.ok(/bad signature/.test(JSON.stringify(rf.rejected)), 'refused for the signature, not the balance: ' + JSON.stringify(rf.rejected));
console.log('negative 2: row with a flipped signature refused by the chain (bad signature)');
// 5. negative: the passphrase must not appear in any output
assert.ok(trade.indexOf(PASS) < 0 && bad.stderr.indexOf(PASS) < 0, 'passphrase never printed');
// 6. the balances are unchanged by the refused rows
var v2 = C.verify(text, cfg);
assert.strictEqual(v2.balances.alice, 400, 'refused rows left no trace');
fs.rmSync(dir, { recursive: true, force: true });
console.log('sig-op trade test passed: alice', v2.balances.alice, 'bob', v2.balances.bob);
