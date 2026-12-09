/* web_wallet_test.js (2026-11-30): the REAL page code (nacl-fast.js, chain.js, wallet.js, app.js) run in node with one fake "browser" per player (own localStorage, sessionStorage, Web Crypto from node)
 * against ONE published chain, with the steward rule (TearChain.applyRows) between them. Usage: node web_wallet_test.js <path to tearit-web/docs>. Prints WALLET_OK / WALLET_FAIL lines and WALLET_RESULT n/n.
 * Players: alice and bob (two browsers), carol (a third browser that loads alice's key FILE), dave (a browser holding an OLD UNSIGNED save). */
var fs = require('fs'), vm = require('vm'), path = require('path'), DOCS = process.argv[2], pass = 0, total = 0, SEED = 1700000000;
function check(n, got, want) { total++; if (got === want) { pass++; console.log('WALLET_OK ' + n); } else console.log('WALLET_FAIL ' + n + ' got=[' + got + '] want=[' + want + ']'); }
function store() { var m = {}; return { getItem: function (k) { return Object.prototype.hasOwnProperty.call(m, k) ? m[k] : null; }, setItem: function (k, v) { m[k] = String(v); }, removeItem: function (k) { delete m[k]; }, dump: m }; }
var PUBLISHED = '';   /* the shared chain/latest.txt */
function browser() {
  var win = { localStorage: store(), sessionStorage: store(), crypto: require('crypto').webcrypto, TextEncoder: TextEncoder, console: console,
    document: { getElementById: function () { return null; }, createElement: function () { return {}; } },
    fetch: function () { return Promise.resolve({ ok: true, text: function () { return Promise.resolve(PUBLISHED); } }); }, Date: Date, Math: Math, JSON: JSON, Uint8Array: Uint8Array, Float64Array: Float64Array, Int32Array: Int32Array, Array: Array, Object: Object, String: String, parseInt: parseInt, encodeURIComponent: encodeURIComponent };
  win.window = win; win.self = win; win.localStorage = win.localStorage;
  var ctx = vm.createContext(win);
  ['nacl-fast.js', 'chain.js', 'wallet.js', 'app.js'].forEach(function (f) { vm.runInContext(fs.readFileSync(path.join(DOCS, f), 'utf8'), ctx, { filename: f }); });
  vm.runInContext('this.TA = TA; this.TearWallet = TearWallet; this.TearChain = TearChain;', ctx);
  return win;
}
/* the steward: tries the submitted rows ALONE on the published chain and mines the good ones into one block (same applyRows as steward.js, same cfg) */
function steward(rows) { var T = TearChain, r = T.applyRows(PUBLISHED, 'steward', rows, SEED++, { zeros: 2, initial: 50 }); if (r.mined) PUBLISHED = r.text; return r; }
var TearChain; (function () { var g = { window: null }; g.window = g; g.nacl = null; var ctx = vm.createContext({ console: console, Uint8Array: Uint8Array, Float64Array: Float64Array, Int32Array: Int32Array, Math: Math, JSON: JSON, Array: Array, Object: Object, String: String, parseInt: parseInt, Date: Date, crypto: require('crypto').webcrypto }); ctx.window = ctx; ctx.self = ctx; vm.runInContext(fs.readFileSync(path.join(DOCS, 'nacl-fast.js'), 'utf8'), ctx); vm.runInContext(fs.readFileSync(path.join(DOCS, 'chain.js'), 'utf8'), ctx); TearChain = ctx.TearChain; })();
function rowsOfPending(b) { return b.TA.pendingRows(); }
function submitAll(b) { return steward(rowsOfPending(b)); }
async function main() {
  var g = TearChain.mine('', 'tearit', ['SIGNING|1|wallet-test-world'], SEED, { zeros: 2, initial: 50 }); PUBLISHED = g.line + '\n';
  var A = browser(), B = browser(), keyFileA;
  // --- alice: wallet, sync, claim a name, hatch
  check('no-wallet-no-owner', A.TA.owner(), '');
  check('CONTROL weak-passphrase-refused', await A.TearWallet.create('short').then(function () { return 'made'; }, function (e) { return e.message; }), 'passphrase must be at least 8 characters');
  A.localStorage.setItem('tearit_want', 'alice'); var made = await A.TearWallet.create('correct horse battery'); keyFileA = made.file;
  check('wallet-made-and-unlocked', A.TearWallet.unlocked() + ' ' + /^[0-9a-f]{64}$/.test(A.TearWallet.pub()), 'true true');
  check('private-key-is-only-stored-encrypted', JSON.stringify(A.localStorage.dump).indexOf(A.sessionStorage.getItem('tearit_sec')) < 0, true);
  check('act-with-no-world-says-sync', A.TA.act('_ranch', []).why, 'no world loaded yet: press Sync on the Home page');
  var cr = await A.TA.claim(); check('claim-syncs-then-binds-name', cr.ok + ' ' + A.TA.owner(), 'true alice');
  check('local-mining-is-refused-in-the-shared-world', A.TA.act('_ranch', []).why.indexOf('mining belongs to the steward') === 0, true);
  check('hatch-signed', A.TA.act('_ranch', ['PET|rex|red dragon words|alice|' + A.TA.ts()]).ok, true);
  check('two-rows-pending', A.TA.pendingRows().length, 2);
  var links = A.TA.submitLinks(); check('submit-link-holds-the-rows-and-no-secret', links.length + ' ' + (decodeURIComponent(links[0].url).indexOf('SIGNED|' + A.TearWallet.pub()) > 0) + ' ' + (links[0].url.indexOf(A.sessionStorage.getItem('tearit_sec')) < 0), '1 true true');
  var sa = submitAll(A); check('steward-accepts-alices-rows', sa.accepted.length + ' ' + sa.rejected.length, '2 0');
  var sy = await A.TA.sync(); check('alice-sync-clears-pending', sy.ok + ' ' + A.TA.pendingRows().length + ' ' + sy.height, 'true 0 2');
  // --- bob joins the same world
  var bm = await B.TearWallet.create('another long phrase'); B.localStorage.setItem('tearit_want', 'bob'); var bc = await B.TA.claim(); check('bob-claims-bob', bc.ok + ' ' + B.TA.owner(), 'true bob');
  var bs = await B.TA.sync(); check('bob-sees-alices-pet-from-the-shared-chain', Object.keys(B.TA.state().pets).join(','), 'rex');
  check('bobs-pending-row-survived-the-rebase', B.TA.pendingRows().length, 1);
  // --- THE BUG REPORT: bob tries alice's pet through the page's own act()
  check('ATTACK-bob-moves-alices-pet', B.TA.act('_ranch', ['TRANSFER|rex|bob|alice|' + B.TA.ts()]).why, 'the signer does not hold alice');
  check('ATTACK-bob-spends-alices-pet-coins', B.TA.act('_ranch', ['TX|rex|bob|1|' + B.TA.ts() + '|x']).why, 'the signer does not hold rex');
  // --- upload takeover: bob loads alice's chain file (the whole text, as an upload does)
  var up = B.TA.merge(PUBLISHED); check('upload-of-same-world-does-not-make-bob-the-owner-of-rex', B.TA.owner() + ' ' + B.TA.state().pets.rex.owner, 'bob alice');
  check('after-upload-bob-still-cannot-move-rex', B.TA.act('_ranch', ['TRANSFER|rex|bob|alice|' + B.TA.ts()]).ok, false);
  // --- name race: both want "zed"; alice submits first
  A.localStorage.setItem('tearit_want', 'zed'); await A.TA.claim(); B.localStorage.setItem('tearit_want', 'zed'); await B.TA.claim();
  submitAll(A); var bs2 = await B.TA.sync(); check('race-loser-gets-a-refusal-not-the-name', bs2.dropped.map(function (d) { return d.why; }).join(',') + ' ' + (B.TA.state().keys.zed === A.TearWallet.pub()), 'name already taken true');
  // --- bob submits, alice sees bob's pet
  check('bob-hatches', B.TA.act('_ranch', ['PET|fido|blue river words|bob|' + B.TA.ts()]).ok, true); submitAll(B); await A.TA.sync(); check('alice-sees-bobs-pet', Object.keys(A.TA.state().pets).sort().join(','), 'fido,rex');
  // --- CHAT through the chain: a direct message alice -> bob, spoofing, a stranger in the channel, "sent" tracking
  var ch = A.TA.dmChannel('alice', 'bob'); check('dm-channel-name-is-the-same-for-both-ends', ch + ' ' + (ch === B.TA.dmChannel('bob', 'alice')), 'dm:alice:bob true');
  check('alice-says-hello-to-bob', A.TA.say(ch, 'hello bob', 'alice').ok, true);
  check('the-message-shows-as-pending-on-alices-copy', JSON.stringify(A.TA.thread(ch).map(function (m) { return [m.from, m.text, m.pending]; })), '[["alice","hello bob",true]]');
  A.TA.markSent(A.TA.unsentRows()); check('sent-rows-are-not-offered-again-but-stay-pending', A.TA.unsentRows().length + ' ' + (A.TA.pendingRows().length > 0) + ' ' + A.TA.submitLinks().length + ' ' + (A.TA.submitLinks(true).length >= 1), '0 true 0 true');
  A.TA.clearSent(); check('send-them-again-offers-them-again', A.TA.unsentRows().length > 0, true);
  submitAll(A); await A.TA.sync(); await B.TA.sync();
  check('bob-reads-it-from-the-shared-chain-and-it-is-not-pending', JSON.stringify(B.TA.thread(ch).map(function (m) { return [m.from, m.text, m.pending]; })), '[["alice","hello bob",false]]');
  check('the-dm-is-in-bobs-channel-list', B.TA.channels('bob').indexOf(ch) >= 0, true);
  check('CONTROL a-third-player-does-not-see-the-dm-in-the-channel-list', B.TA.channels('mal').indexOf(ch) < 0, true);
  check('ATTACK-bob-cannot-post-as-alice', B.TA.say(ch, 'i am alice', 'alice').why, 'the signer does not hold alice');
  var M = browser(); await M.TearWallet.create('mallory long phrase'); M.localStorage.setItem('tearit_want', 'mal'); await M.TA.claim(); submitAll(M); await M.TA.sync();
  check('a-stranger-can-write-into-the-channel-but-it-is-signed-as-the-stranger', M.TA.say(ch, 'psst, buy my coin').ok, true); submitAll(M); await A.TA.sync();
  check('the-stranger-line-is-on-the-chain-but-hidden-from-the-dm-thread', TearChain.messages(A.TA.load(), ch, A.TA.CFG).length + ' ' + A.TA.thread(ch).length, '2 1');
  check('say-with-no-text-or-a-bad-channel-is-refused', A.TA.say(ch, '   ').why + ' / ' + A.TA.say('a|b', 'x').why, 'type a message / bad channel name');
  // --- locked wallet, wrong passphrase, key file import (carol's browser)
  A.TearWallet.lock(); check('locked-wallet-cannot-act', A.TA.act('_ranch', ['FEED|rex|bread|alice|' + A.TA.ts()]).why, 'your wallet is locked: unlock it on the Home page');
  check('CONTROL wrong-passphrase-refused', await A.TearWallet.unlock('not the passphrase').then(function () { return 'unlocked'; }, function (e) { return e.message; }), 'wrong passphrase or damaged key file');
  check('right-passphrase-unlocks', await A.TearWallet.unlock('correct horse battery').then(function (p) { return p === A.TearWallet.pub(); }), true);
  var C = browser(); var tam = JSON.parse(keyFileA); tam.pub = tam.pub.replace(/^./, tam.pub[0] === '0' ? '1' : '0');
  check('CONTROL tampered-key-file-refused', await C.TearWallet.importFile(JSON.stringify(tam), 'correct horse battery').then(function () { return 'loaded'; }, function (e) { return e.message; }), 'wrong passphrase or damaged key file');
  check('key-file-loads-in-a-fresh-browser', await C.TearWallet.importFile(keyFileA, 'correct horse battery').then(function (p) { return p === A.TearWallet.pub(); }), true);
  await C.TA.sync(); check('same-key-same-name-in-the-new-browser', C.TA.owner(), 'alice');
  check('carol-signs-for-alice-after-sync', C.TA.act('_ranch', ['FAUCET|alice|1000|' + C.TA.ts()]).ok, true);
  // --- an old unsigned save
  var D = browser(); var old = TearChain.mine('', 'olduser', [], SEED, { zeros: 2 }).line + '\n'; D.localStorage.setItem('tearit_web_chain_v1', old);
  await D.TearWallet.create('yet another phrase'); check('old-unsigned-save-is-read-only', D.TA.act('_ranch', []).why, 'this is an old unsigned save (read only): press Sync on the Home page to join the shared signed world');
  var ds = await D.TA.sync(); check('sync-replaces-it-and-parks-the-old-save', ds.replaced + ' ' + (D.localStorage.getItem('tearit_legacy_chain') === old), 'true true');
  /* the hourly CLAIM faucet is per KEY: a second pet of the same owner cannot claim inside the hour, and the claim is signed like every row */
  var b0 = A.TA.state().balances.rex || 0, r1 = A.TA.coins('rex'); check('alice-claims-the-hourly-coins', r1.ok + ' ' + ((A.TA.state().balances.rex || 0) - b0), 'true ' + TearChain.DEF.claim);
  check('alice-hatches-a-second-pet', A.TA.act('_ranch', ['PET|rex2|green forest words|alice|' + A.TA.ts()]).ok, true);
  check('the-same-key-cannot-claim-again-for-another-pet', A.TA.coins('rex2').why, 'claim cooldown');
  check('bob-another-key-can-claim-the-same-hour', B.TA.coins('fido').ok, true);
  console.log('WALLET_RESULT ' + pass + '/' + total);
}
main().catch(function (e) { console.log('WALLET_FAIL exception ' + (e && e.stack || e)); console.log('WALLET_RESULT ' + pass + '/' + total); });
