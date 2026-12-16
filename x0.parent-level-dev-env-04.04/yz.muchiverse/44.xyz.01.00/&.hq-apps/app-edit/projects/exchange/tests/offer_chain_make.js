// offer_chain_make.js <out.txt>: writes a SCRATCH signed chain with one open offer (maker alice gives 100 TSOTS for 50 COIN) and one expired offer (not shown).
// The phone view test (harness case exchange_offers) reads it. The live chain is never written.
var fs = require('fs');
global.window = global; global.nacl = require(__dirname + '/../ops/nacl-fast.js'); require(__dirname + '/../ops/chain.js');
var C = TearChain, cfg = { zeros: 2, initial: 50 }, ts0 = 1800000000, out = process.argv[2];
if (!out) { console.error('usage: node offer_chain_make.js <out.txt>'); process.exit(2); }
var maker = C.newKey();
var text = C.mine('', 'tearit', ['SIGNING|1|offer-view-test'], ts0, cfg).line + '\n', cid = C.chainId(text), n = 1;
function add(inner) { var r = C.applyRows(text, 'steward', [C.signRow(maker.sec, cid, inner, n++)], ts0 + n, cfg); if (r.accepted.length !== 1) { console.error('refused: ' + inner + ' ' + JSON.stringify(r.rejected)); process.exit(1); } text = r.text; }
add('KEY|maker|' + maker.pub + '|' + ts0);
add('TOKEN|TSOTS|maker|1000|' + ts0);
add('MINT|TSOTS|maker|300|' + ts0 + '|m1');
add('OFFER|o1|maker|TSOTS|100|COIN|50|' + ts0);
fs.writeFileSync(out, text);
console.log('scratch chain written: offer o1 open');
