/* steward.js: the GitHub-side bot of the tearit web chain (run by .github/workflows/steward.yml on a labelled issue).
 * It runs the SAME verifier as the page (docs/chain.js, TearChain.applyRows): every submitted row is tried alone, accepted rows are mined into one block,
 * docs/chain/latest.txt is rewritten. Usage: node steward.js <issue-body-file> <miner-name> ; prints a one-line JSON verdict. Exit 0 always when it ran (a rejection is a verdict, not an error). */
var fs = require('fs'); global.window = global; global.nacl = require('./docs/nacl-fast.js'); require('./docs/chain.js');   /* nacl: signature checks on a chain whose block 0 says SIGNING|1|<salt> */
if (process.argv[2] === '--new-world') {   /* node steward.js --new-world <salt> : writes a NEW SIGNED GENESIS to docs/chain/latest.txt (refuses when the file already holds a block unless --force). The salt makes the chain id unique. */
  var salt = String(process.argv[3] || ''), gp = 'docs/chain/latest.txt';
  if (!/^[a-z0-9_-]{4,40}$/.test(salt)) { console.log(JSON.stringify({ made: false, why: 'salt must be 4 to 40 of a-z 0-9 _ -' })); process.exit(0); }
  if (fs.existsSync(gp) && fs.readFileSync(gp, 'utf8').trim() && process.argv[4] !== '--force') { console.log(JSON.stringify({ made: false, why: 'latest.txt already holds a chain (add --force to replace it)' })); process.exit(0); }
  var g = TearChain.mine('', 'tearit', ['SIGNING|1|' + salt], Math.floor(Date.now() / 1000), { zeros: 2, initial: 50 }); fs.writeFileSync(gp, g.line + '\n');
  console.log(JSON.stringify({ made: true, chain_id: TearChain.chainId(g.line + '\n'), salt: salt })); process.exit(0); }
var body = fs.readFileSync(process.argv[2], 'utf8'), miner = (process.argv[3] || 'steward').replace(/[^a-z0-9_-]/gi, '') || 'steward';
var rows = body.split('\n').map(function (l) { return l.trim(); }).filter(function (l) { return TearChain.VERBS.indexOf(l.split('|')[0]) >= 0; }).slice(0, 20);
var path = 'docs/chain/latest.txt', cur = fs.existsSync(path) ? fs.readFileSync(path, 'utf8') : '';
var r = TearChain.applyRows(cur, miner, rows, Math.floor(Date.now() / 1000), { zeros: 2, initial: 50 });
if (r.mined) fs.writeFileSync(path, r.text);
console.log(JSON.stringify({ mined: r.mined, accepted: r.accepted.length, rejected: r.rejected, height: TearChain.verify(r.text, { zeros: 2, initial: 50 }).height }));
