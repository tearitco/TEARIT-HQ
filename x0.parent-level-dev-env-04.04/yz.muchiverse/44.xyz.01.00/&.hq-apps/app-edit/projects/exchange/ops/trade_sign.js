// trade_sign.js: sign one chain row with a house key file made by sig_op (passphrase-encrypted PKCS#8).
// Usage:  SIG_PASSPHRASE=... node trade_sign.js <key_file> <chain_id> <nonce> <inner_row>
// Prints one SIGNED row on stdout (exit 0), or a reason on stderr (exit 1). The passphrase is read ONLY from the
// environment (sig_op does the same); it is never put on a command line, printed, logged or written to a file.
// The signed bytes are the chain's own rule: sig_op signs context "chain:<cid>" + NUL + canon(cid, inner, nonce),
// which is the message chain.js checks (sigMsg). Ed25519 is deterministic, so the same key and row give the same row.
var cp = require('child_process'), path = require('path');
global.window = global; global.nacl = require('./nacl-fast.js');
var TearChain = require('./chain.js').TearChain || global.TearChain;
var SIG_OP = path.join(__dirname, '../../../../../&.widgits/_shared-lib/ops/+x/sig_op.+x');
function fail(m) { process.stderr.write('trade_sign: ' + m + '\n'); process.exit(1); }
var a = process.argv.slice(2);
if (a.length !== 4) fail('usage: SIG_PASSPHRASE=... node trade_sign.js <key_file> <chain_id> <nonce> <inner_row>');
var key = a[0], cid = a[1], nonce = a[2], inner = a[3];
if (!/^[0-9a-f]{64}$/.test(cid)) fail('chain id must be 64 hex characters');
if (!/^[0-9]+$/.test(nonce)) fail('nonce must be a whole number');
if (!inner || inner.indexOf('|') < 0) fail('inner row must be a verb and fields separated by |');
if (inner.indexOf('SIGNED') === 0 || inner.indexOf('SIGNING') === 0) fail('a signed row cannot wrap SIGNED or SIGNING');
if (!process.env.SIG_PASSPHRASE) fail('SIG_PASSPHRASE is not set (environment only)');
var pub = cp.execFileSync(SIG_OP, ['pubkey', key], { env: process.env, encoding: 'utf8' }).trim();
var canon = TearChain.canon(cid, inner, nonce);
var sig = cp.execFileSync(SIG_OP, ['sign', key, 'chain:' + cid, canon], { env: process.env, encoding: 'utf8' }).trim();
if (!/^[0-9a-f]{128}$/.test(sig) || !/^[0-9a-f]{64}$/.test(pub)) fail('sig_op gave no signature');
process.stdout.write('SIGNED|' + pub + '|' + nonce + '|' + sig + '|' + inner + '\n');
