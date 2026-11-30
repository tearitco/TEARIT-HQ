/* web_live_proof.js (2026-11-30): TWO PLAYERS through the REAL published site and the REAL steward bot. A developer tool, NOT a harness case (it uses the network and leaves rows on the public chain).
 * Usage:  GH_TOKEN=<any GitHub token that may open issues> node web_live_proof.js [base url] [owner/repo]     (defaults: https://tearitco.github.io/tearit-web  tearitco/tearit-web; needs the `gh` CLI)
 * It downloads the PUBLISHED nacl-fast.js, chain.js, wallet.js and app.js from the site and runs them as two fake browsers (alice and bob, own storage, own wallet, Web Crypto from node). The only thing it does for a human is the
 * "Submit new issue" press on GitHub: it opens the same prefilled issue with `gh issue create --label tx` and waits for the bot. Proves: wallet, name claim, Sync from the live CDN copy, signed rows accepted by the live bot,
 * the other player SEES the pet (multiplayer without sneakernet), a PvP Challenge across players, and the original attack (move someone else's pet; unsigned rows) REFUSED by the live bot. Names are zz-prefixed test names. */
var vm = require('vm'), cp = require('child_process'), fs = require('fs'), os = require('os'), path = require('path');
var DOCS = null, ARGS = process.argv.slice(2).filter(function (a, i, all) { if (a === '--docs') { DOCS = all[i + 1]; return false; } return all[i - 1] !== '--docs'; });
var BASE = (ARGS[0] || 'https://tearitco.github.io/tearit-web').replace(/\/$/, ''), REPO = ARGS[1] || 'tearitco/tearit-web', pass = 0, total = 0, SRC = {};   /* --docs <dir>: load the CLIENT code from a local docs folder (the chain and the bot stay live): use it to test code that is not published yet */
function check(n, got, want) { total++; if (got === want) { pass++; console.log('PROOF_OK ' + n); } else console.log('PROOF_FAIL ' + n + ' got=[' + got + '] want=[' + want + ']'); }
function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }
function store() { var m = {}; return { getItem: function (k) { return Object.prototype.hasOwnProperty.call(m, k) ? m[k] : null; }, setItem: function (k, v) { m[k] = String(v); }, removeItem: function (k) { delete m[k]; } }; }
async function get(u) { var r = await fetch(BASE + '/' + u + '?x=' + Date.now(), { cache: 'no-store' }); if (!r.ok) throw new Error(u + ' ' + r.status); return r.text(); }
function browser() {
  var win = { localStorage: store(), sessionStorage: store(), crypto: require('crypto').webcrypto, TextEncoder: TextEncoder, console: console, document: { getElementById: function () { return null; }, createElement: function () { return {}; } },
    fetch: function (u) { return fetch(BASE + '/' + String(u).replace(/^\//, '') + '?x=' + Date.now(), { cache: 'no-store' }); }, Date: Date, Math: Math, JSON: JSON, Uint8Array: Uint8Array, Float64Array: Float64Array, Int32Array: Int32Array, Array: Array, Object: Object, String: String, parseInt: parseInt, encodeURIComponent: encodeURIComponent };
  win.window = win; win.self = win; var ctx = vm.createContext(win);
  ['nacl-fast.js', 'chain.js', 'wallet.js', 'app.js'].forEach(function (f) { vm.runInContext(SRC[f], ctx, { filename: 'LIVE/' + f }); });
  vm.runInContext('this.TA = TA; this.TearWallet = TearWallet; this.TearChain = TearChain;', ctx); return win;
}
function gh(args) { return cp.execFileSync('gh', args, { encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }).trim(); }
/* until(): poll a condition (a Sync) every 10 s; GitHub Pages serves the bot's new block about 85 s after the bot commits it, so a player must wait and Sync again */
async function until(label, fn, maxMs) { var t0 = Date.now(); while (Date.now() - t0 < maxMs) { if (await fn()) { var s = Math.round((Date.now() - t0) / 1000); console.log('  ' + label + ': after ' + s + ' s'); return s; } await wait(10000); } console.log('  ' + label + ': NOT after ' + Math.round(maxMs / 1000) + ' s'); return -1; }
/* the press on "Submit new issue": the same rows, the same label; returns the bot's verdict */
async function submit(rows, title) {
  var f = path.join(os.tmpdir(), 'live_proof_' + Date.now() + '.txt'); fs.writeFileSync(f, rows.join('\n') + '\n');
  var url = gh(['issue', 'create', '-R', REPO, '--title', title, '--label', 'tx', '--body-file', f]).split('\n').pop(), num = url.split('/').pop(); fs.unlinkSync(f); console.log('  issue ' + url);
  for (var i = 0; i < 40; i++) { await wait(10000); var j = JSON.parse(gh(['issue', 'view', num, '-R', REPO, '--json', 'state,comments'])), v = ''; j.comments.forEach(function (c) { var m = /steward verdict: (\{.*\})/.exec(c.body); if (m) v = m[1]; }); if (j.state === 'CLOSED' && v) return JSON.parse(v); }
  throw new Error('the bot did not answer issue ' + num);
}
async function main() {
  for (var f of ['nacl-fast.js', 'chain.js', 'wallet.js', 'app.js']) SRC[f] = DOCS ? fs.readFileSync(path.join(DOCS, f), 'utf8') : await get(f);
  var stamp = Date.now().toString(36).slice(-5), nA = 'zza' + stamp, nB = 'zzb' + stamp, pA = 'zzpa' + stamp, pB = 'zzpb' + stamp, A = browser(), B = browser(), v, lag, MAX = 480000;
  console.log('client code from ' + (DOCS ? 'LOCAL ' + DOCS : 'the PUBLISHED site') + '; base ' + BASE + ' repo ' + REPO + ' names ' + nA + ' ' + nB + ' (the app.js under test has chat: ' + (SRC['app.js'].indexOf('function say(') >= 0) + ')');
  check('the-published-world-is-signed', String((await get('chain/latest.txt')).indexOf('SIGNING|1|') > 0), 'true');
  /* ---- player A */
  await A.TearWallet.create('proof passphrase A'); A.localStorage.setItem('tearit_want', nA); var c = await A.TA.claim(); check('A-claims-name-after-an-automatic-sync', c.ok + ' ' + A.TA.owner(), 'true ' + nA);
  check('A-hatches', A.TA.act('_ranch', ['PET|' + pA + '|red dragon words|' + nA + '|' + A.TA.ts()]).ok, true);
  v = await submit(A.TA.unsentRows(), 'live proof: ' + nA + ' name and pet'); A.TA.markSent(A.TA.unsentRows()); check('bot-accepts-As-two-signed-rows', v.accepted + ' ' + v.rejected.length, '2 0');
  check('A-sees-its-rows-on-the-published-copy-once-Pages-catches-up', (await until('A Sync', async function () { await A.TA.sync(); return A.TA.pendingRows().length === 0; }, MAX)) >= 0, true);
  /* ---- player B (another browser, another key) */
  await B.TearWallet.create('proof passphrase B'); B.localStorage.setItem('tearit_want', nB); await B.TA.sync();
  check('B-SEES-As-pet-from-the-live-chain-with-no-file-swapping', String(!!B.TA.state().pets[pA] && B.TA.state().pets[pA].owner === nA), 'true'); c = await B.TA.claim(); check('B-claims-name', c.ok + ' ' + B.TA.owner(), 'true ' + nB);
  check('B-hatches', B.TA.act('_ranch', ['PET|' + pB + '|blue river words|' + nB + '|' + B.TA.ts()]).ok, true);
  v = await submit(B.TA.unsentRows(), 'live proof: ' + nB + ' name and pet'); B.TA.markSent(B.TA.unsentRows()); check('bot-accepts-Bs-two-signed-rows', v.accepted + ' ' + v.rejected.length, '2 0');
  check('B-sees-its-rows-on-the-published-copy', (await until('B Sync', async function () { await B.TA.sync(); return B.TA.pendingRows().length === 0; }, MAX)) >= 0, true);
  /* ---- PvP across players: B challenges A's pet */
  check('B-challenges-As-pet', B.TA.act('_ranch', ['CHALLENGE|' + pB + '|' + pA + '|' + nB + '|' + B.TA.ts()]).ok, true);
  v = await submit(B.TA.unsentRows(), 'live proof: ' + nB + ' challenges ' + pA); B.TA.markSent(B.TA.unsentRows()); check('bot-accepts-the-challenge', v.accepted + ' ' + v.rejected.length, '1 0');
  check('A-SEES-the-fight-on-its-own-pet', (await until('A Sync', async function () { await A.TA.sync(); var p = A.TA.state().pets[pA]; return p && p.pvpW + p.pvpL === 1; }, MAX)) >= 0, true);
  /* ---- CHAT through the chain: A writes B a direct message */
  var ch = A.TA.dmChannel(nA, nB); check('A-sends-a-direct-message', A.TA.say(ch, 'hello from ' + nA + ' through the chain').ok, true);
  v = await submit(A.TA.unsentRows(), 'live proof: ' + nA + ' direct message to ' + nB); A.TA.markSent(A.TA.unsentRows()); check('bot-accepts-the-message', v.accepted + ' ' + v.rejected.length, '1 0');
  check('B-READS-the-direct-message-from-the-live-chain', (await until('B Sync', async function () { await B.TA.sync(); return B.TA.thread(ch).length === 1; }, MAX)) >= 0 && B.TA.thread(ch)[0].from === nA && B.TA.channels(nB).indexOf(ch) >= 0, true);
  /* ---- the ARENA across players: A opens a 1v1 and joins, B joins, A fights; both see the same winner and the coins settle (entry 20 each, rake 10 percent, the winner takes the rest) */
  var arena = 'arz' + stamp, ts0 = A.TA.ts();
  check('A-funds-its-pet-opens-an-arena-and-joins', [A.TA.coins(pA).ok, A.TA.act('_ranch', ['ARENA|' + arena + '|1v1|' + nA + '|' + ts0]).ok, A.TA.act('_ranch', ['JOIN|' + arena + '|' + pA + '|' + nA + '|' + ts0]).ok].join(' '), 'true true true');
  v = await submit(A.TA.unsentRows(), 'live proof: ' + nA + ' opens arena ' + arena + ' and joins'); A.TA.markSent(A.TA.unsentRows()); check('bot-accepts-the-arena-rows', v.accepted + ' ' + v.rejected.length, '3 0');
  check('B-SEES-the-arena-that-A-opened', (await until('B Sync', async function () { await B.TA.sync(); return !!(B.TA.state().arenas && B.TA.state().arenas[arena]); }, MAX)) >= 0, true);
  check('B-funds-its-pet-and-joins-As-arena', [B.TA.coins(pB).ok, B.TA.act('_ranch', ['JOIN|' + arena + '|' + pB + '|' + nB + '|' + B.TA.ts()]).ok].join(' '), 'true true');
  v = await submit(B.TA.unsentRows(), 'live proof: ' + nB + ' joins arena ' + arena); B.TA.markSent(B.TA.unsentRows()); check('bot-accepts-the-join', v.accepted + ' ' + v.rejected.length, '2 0');
  check('A-SEES-B-in-the-arena', (await until('A Sync', async function () { await A.TA.sync(); var ar = A.TA.state().arenas[arena]; return ar && ar.members.length === 2; }, MAX)) >= 0, true);
  check('A-presses-FIGHT', A.TA.act('_ranch', ['FIGHT|' + arena + '|' + nA + '|' + A.TA.ts()]).ok, true);
  v = await submit(A.TA.unsentRows(), 'live proof: ' + nA + ' starts the fight in ' + arena); A.TA.markSent(A.TA.unsentRows()); check('bot-accepts-the-fight', v.accepted + ' ' + v.rejected.length, '1 0');
  check('B-SEES-the-result', (await until('B Sync', async function () { await B.TA.sync(); var ar = B.TA.state().arenas[arena]; return ar && !ar.open; }, MAX)) >= 0, true);
  var ar2 = B.TA.state().arenas[arena], win = ar2.winners[0], lose = win === pA ? pB : pA, bl = B.TA.state().balances;
  check('one-winner-takes-the-pot-minus-the-rake', ar2.winners.length + ' ' + ar2.pot + ' ' + (bl[win] - bl[lose]), '1 0 36');
  console.log('  arena ' + arena + ': winner ' + win + ', scores ' + ar2.scores.join(' vs '));
  /* ---- the STORE and an AUCTION across players: A buys food in the store (same signed row as the ranch buttons), hatches a second pet and auctions it for 2 blocks; B bids; a later block (A's chat line) settles it */
  var pq0 = pA, pq = 'zzq' + stamp, auc = 'auc' + stamp, before0 = 0;
  check('the-same-key-cannot-claim-twice-in-an-hour', A.TA.coins(pq0).why, 'claim cooldown');
  check('A-buys-bread-in-the-store-and-opens-an-auction', [A.TA.act('_ranch', ['FEED|' + pA + '|bread|' + nA + '|' + A.TA.ts()]).ok, A.TA.act('_ranch', ['PET|' + pq + '|golden auction words|' + nA + '|' + A.TA.ts()]).ok, A.TA.act('_ranch', ['AUCTION|' + auc + '|' + pq + '|50|55|2|' + pq + '|' + nA + '|' + A.TA.ts()]).ok].join(' '), 'true true true');
  v = await submit(A.TA.unsentRows(), 'live proof: ' + nA + ' store purchase and auction ' + auc); A.TA.markSent(A.TA.unsentRows()); check('bot-accepts-the-store-and-auction-rows', v.accepted + ' ' + v.rejected.length, '3 0');
  check('B-SEES-the-open-auction', (await until('B Sync', async function () { await B.TA.sync(); var x = B.TA.state().auctions && B.TA.state().auctions[auc]; return x && x.open; }, MAX)) >= 0, true);
  before0 = B.TA.state().balances[pB];
  check('B-bids-60', B.TA.act('_ranch', ['BID|' + auc + '|60|' + pB + '|' + nB + '|' + B.TA.ts()]).ok, true);
  check('the-page-refuses-A-bidding-on-its-own-pet', A.TA.act('_ranch', ['BID|' + auc + '|99|' + pA + '|' + nA + '|' + A.TA.ts()]).why, 'you cannot bid on your own pet');
  v = await submit(B.TA.unsentRows(), 'live proof: ' + nB + ' bids on ' + auc); B.TA.markSent(B.TA.unsentRows()); check('bot-accepts-the-bid', v.accepted + ' ' + v.rejected.length, '1 0');
  check('A-SEES-the-bid', (await until('A Sync', async function () { await A.TA.sync(); return A.TA.state().auctions[auc].hiOwner === nB; }, MAX)) >= 0, true);
  check('A-adds-the-block-that-ends-the-auction-with-a-chat-line', A.TA.say('general', 'auction ' + auc + ' should end now').ok, true);
  v = await submit(A.TA.unsentRows(), 'live proof: ' + nA + ' chat line (the block that ends ' + auc + ')'); A.TA.markSent(A.TA.unsentRows()); check('bot-accepts-the-chat-line', v.accepted + ' ' + v.rejected.length, '1 0');
  check('B-SEES-the-auction-settle-and-OWNS-the-pet', (await until('B Sync', async function () { await B.TA.sync(); var x = B.TA.state().auctions[auc]; return x && !x.open; }, MAX)) >= 0 && B.TA.state().pets[pq].owner === nB, true);
  check('result-and-coins', B.TA.state().auctions[auc].result + ' ' + B.TA.state().balances[pq] + ' ' + (before0 - B.TA.state().balances[pB]), 'sold to ' + nB + ' 57 60');
  /* ---- the original attack, against the LIVE bot */
  check('the-page-itself-refuses-to-move-As-pet-for-B', B.TA.act('_ranch', ['TRANSFER|' + pA + '|' + nB + '|' + nA + '|' + B.TA.ts()]).why, 'the signer does not hold ' + nA);
  check('the-page-refuses-B-posting-as-A', B.TA.say(ch, 'i am ' + nA, nA).why, 'the signer does not hold ' + nA);
  var cid = B.TearChain.chainId(B.TA.load()), forged = B.TearWallet.sign(cid, 'TRANSFER|' + pA + '|' + nB + '|' + nA + '|' + B.TA.ts()), unsigned = 'TRANSFER|' + pA + '|' + nB + '|' + nA + '|' + B.TA.ts();
  v = await submit([forged, unsigned], 'live proof: forged and unsigned TRANSFER of ' + pA + ' (must be refused)');
  check('LIVE-bot-refuses-the-forged-and-the-unsigned-row', v.accepted + ' ' + v.rejected.map(function (r) { return r.why; }).join(' / '), '0 the signer does not hold ' + nA + ' / unsigned row on a signed chain');
  await A.TA.sync(); await B.TA.sync();
  check('As-pet-still-belongs-to-A-on-the-live-chain', A.TA.state().pets[pA].owner, nA);
  check('both-players-hold-the-identical-chain', (await until('tips equal', async function () { await A.TA.sync(); await B.TA.sync(); return A.TA.state().tip === B.TA.state().tip; }, MAX)) >= 0, true);
  console.log('final live chain: height ' + A.TA.state().height + ' tip ' + A.TA.state().tip.slice(0, 16) + '; pets ' + Object.keys(A.TA.state().pets).length);
  console.log('PROOF_RESULT ' + pass + '/' + total);
}
main().catch(function (e) { console.log('PROOF_FAIL exception ' + (e && e.stack || e)); console.log('PROOF_RESULT ' + pass + '/' + total); });
