/* web_auction_test.js: the AUCTION rules of tearit-web chain.js (owner 2026-11-30). Usage: node web_auction_test.js <docs dir> [compiled tear_chain_op for C parity]. Prints AUCTION_PASS/FAIL lines and AUCTION_RESULT n/m. */
var fs = require('fs'), path = require('path'), DOCS = process.argv[2];
global.window = global; global.nacl = require(path.join(DOCS, 'nacl-fast.js')); require(path.join(DOCS, 'chain.js'));
var T = global.TearChain, CFG = { zeros: 2, initial: 50 }, pass = 0, total = 0, text = '', ts = 1000;
function check(name, got, want) { total++; if (String(got) === String(want)) { pass++; console.log('AUCTION_PASS ' + name); } else console.log('AUCTION_FAIL ' + name + ' got=[' + got + '] want=[' + want + ']'); }
function row(r) { ts += 1; var o = T.applyRows(text, 'steward', [r.replace('@', String(ts))], ts, CFG); text = o.text; return o.rejected.length ? o.rejected[0].why || o.rejected[0] : ''; }
function st() { return T.verify(text, CFG); }
function height() { return st().height; }
function fill(n) { for (var i = 0; i < n; i++) row('MSG|alice|general|filler ' + i + '|@'); }
function faucet(w) { return row('FAUCET|' + w + '|1000|@'); }
check('setup-pets', ['PET|pa|dragon words|alice|@', 'PET|pb|river words|bob|@', 'PET|pc|forest words|carol|@', 'PET|pc2|lake words|carol|@'].map(row).join(''), '');
faucet('pb'); faucet('pc'); faucet('pa'); faucet('pc2');
var h0, s, snapA = '';
check('alice-lists-pa-for-auction', row('AUCTION|au1|pa|100|125|4|pa|alice|@'), ''); h0 = height() - 1;
check('the-auction-is-open-with-the-right-end', st().auctions.au1.open + ' ' + (st().auctions.au1.end - h0), 'true 4');
check('a-second-auction-of-the-same-pet-is-refused', row('AUCTION|au9|pa|100|0|4|pa|alice|@'), 'pa is already up for auction');
check('a-stranger-cannot-auction-alices-pet', row('AUCTION|au8|pa|100|0|4|pb|bob|@'), 'not the owner of pa');
check('an-auctioned-pet-cannot-be-transferred', row('TRANSFER|pa|bob|alice|@'), 'pa is up for auction');
check('an-auctioned-pet-cannot-be-listed', row('LIST|pa|50|pa|alice|@'), 'pa is up for auction');
check('an-auctioned-pet-cannot-join-an-arena', (row('ARENA|ax|1v1|alice|@'), row('JOIN|ax|pa|alice|@')), 'pa is up for auction');
check('the-seller-cannot-bid', row('BID|au1|120|pa|alice|@'), 'you cannot bid on your own pet');
check('a-bid-under-the-start-price-is-refused', row('BID|au1|99|pb|bob|@'), 'the bid is under the start price 100');
check('a-bid-above-the-balance-is-refused', row('BID|au1|5000|pb|bob|@'), 'not enough coins in pb');
check('bob-bids-120', row('BID|au1|120|pb|bob|@'), '');
snapA = text;
check('the-bid-is-escrowed', st().balances.pb, 1000 - 120);
check('a-bid-that-does-not-beat-the-high-bid-is-refused', row('BID|au1|120|pc|carol|@'), 'the bid must beat 120');
check('carol-outbids-with-130', row('BID|au1|130|pc|carol|@'), '');
check('bob-is-refunded-at-once', st().balances.pb + ' ' + st().balances.pc, '1000 ' + (1000 - 130));
check('still-alices-before-the-end-block', st().pets.pa.owner + ' ' + st().auctions.au1.open, 'alice true');
while (height() - 1 < h0 + 4) fill(1);
s = st();
check('settled-at-the-end-block-pet-goes-to-the-high-bidder', s.pets.pa.owner + ' ' + s.auctions.au1.open + ' ' + s.auctions.au1.result, 'carol false sold to carol');
check('the-payee-gets-the-bid-minus-the-5-percent-rake', s.balances.pa + ' ' + s.balances._ranch, (1000 + 130 - 6) + ' 6');
check('a-pet-whose-auction-is-over-is-free-again', row('LIST|pa|50|pc|carol|@'), '');
check('a-bid-on-a-finished-auction-is-refused', row('BID|au1|500|pb|bob|@'), 'that auction is over');
/* reserve not met: the bid is refunded and the pet stays */
row('AUCTION|au2|pb|10|500|3|pb|bob|@'); h0 = height() - 1; row('BID|au2|200|pc2|carol|@'); var before = st().balances.pc2;
while (height() - 1 < h0 + 3) fill(1); s = st();
check('below-the-reserve-the-pet-stays-and-the-bid-is-refunded', s.pets.pb.owner + ' ' + s.auctions.au2.result + ' ' + (s.balances.pc2 - before), 'bob reserve not met 200');
/* no bids */
row('AUCTION|au3|pc2|10|0|2|pc2|carol|@'); h0 = height() - 1; while (height() - 1 < h0 + 2) fill(1);
check('no-bids-the-pet-stays', st().pets.pc2.owner + ' ' + st().auctions.au3.result + ' ' + st().pets.pc2.auction, 'carol no bids ');
/* input checks */
check('blocks-out-of-range-refused', row('AUCTION|au4|pc2|10|0|1|pc2|carol|@'), 'blocks must be 2 to 500');
check('payee-must-be-the-sellers-pet', row('AUCTION|au5|pc2|10|0|5|pb|carol|@'), 'the payee must be one of your pets');
check('bad-start-price', row('AUCTION|au6|pc2|0|0|5|pc2|carol|@'), 'bad start price');
check('unknown-auction', row('BID|nope|5|pb|bob|@'), 'no such auction');
/* the whole chain replays to the same state (the ledger is the only authority) */
var a = st(), b = T.verify(text, CFG);
check('replay-is-identical', JSON.stringify(a.auctions) === JSON.stringify(b.auctions) && a.tip === b.tip, true);
/* sabotage: a chain with a bid row hand-edited into a block fails or changes the balances */
var tampered = text.replace('BID|au1|130|pc|carol', 'BID|au1|131|pc|carol'), tv = T.verify(tampered, CFG);
check('a-hand-edited-bid-breaks-the-chain', tv.ok, false);
/* PARITY with the C twin (tear_chain_op verify/balance): only when TCO_BIN names the compiled op. Same chain, same tip and balances; and every refusal in a mined block gives the same block and reason on both sides. */
var TCO = process.argv[3] || process.env.TCO_BIN; if (TCO) { var cp = require('child_process'), os = require('os'), tmp = path.join(os.tmpdir(), 'tco_auction_' + process.pid + '.txt');
  function c(args) { try { return cp.execFileSync(TCO, args, { encoding: 'utf8' }).replace(/\n$/, ''); } catch (e) { return String(e.stdout || '').replace(/\n$/, ''); } }
  fs.writeFileSync(tmp, text); var fin2 = st();
  check('C-verifies-the-same-tip', c(['verify', tmp, '--initial', '50']).replace(/ work=.*/, ''), 'OK height=' + fin2.height + ' tip=' + fin2.tip);
  ['pa', 'pb', 'pc', 'pc2', '_ranch'].forEach(function (w) { check('C-balance-of-' + w, c(['balance', tmp, w, '--initial', '50']), fin2.balances[w] || 0); });
  check('C-auction-results', c(['auctions', tmp, '--initial', '50']).split('\n').map(function (l) { return l.split('|')[0] + ':' + l.split('|')[6]; }).join(' '), 'au1:sold to carol au2:reserve not met au3:no bids');
  [[snapA, 'TRANSFER|pa|bob|alice|@'], [snapA, 'LIST|pa|50|pa|alice|@'], [snapA, 'BID|au1|120|pc|carol|@'], [snapA, 'BID|au1|99|pc|carol|@'], [snapA, 'BID|au1|9999|pc|carol|@'], [snapA, 'BID|au1|130|pa|alice|@'],
   [snapA, 'AUCTION|au1|pc|5|0|3|pc|carol|@'], [snapA, 'AUCTION|aux|pa|5|0|3|pa|alice|@'], [snapA, 'AUCTION|aux|pc|5|0|1|pc|carol|@'], [snapA, 'AUCTION|aux|pc|5|0|9|pb|carol|@'], [snapA, 'AUCTION|aux|pc|0|0|9|pc|carol|@'],
   [snapA, 'AUCTION|aux|pb|5|0|9|pb|carol|@'], [snapA, 'BID|nope|5|pc|carol|@'], [text, 'BID|au1|500|pb|bob|@']].forEach(function (cs, n) {
    var bad = cs[0] + T.mine(cs[0], 'steward', [cs[1].replace('@', '5000')], 5000, CFG).line + '\n', jv = T.verify(bad, CFG); fs.writeFileSync(tmp, bad);
    check('refusal-parity-' + n + '-' + cs[1].split('|').slice(0, 2).join('-'), c(['verify', tmp, '--initial', '50']), 'BAD at=' + jv.at + ' why=' + jv.error); });
  fs.unlinkSync(tmp); }
if (process.env.AUCTION_DUMP) { fs.writeFileSync(process.env.AUCTION_DUMP, text); var fin = st(); fs.writeFileSync(process.env.AUCTION_DUMP + '.expect', 'tip=' + fin.tip + ' height=' + fin.height + '\n' + Object.keys(fin.balances).sort().map(function (k) { return k + '=' + fin.balances[k]; }).join('\n') + '\n'); }
console.log('AUCTION_RESULT ' + pass + '/' + total);
