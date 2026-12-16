/* tearit-web wallet.js (2026-11-30, design 16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md section 2.4): the browser wallet.
 * An Ed25519 key is made in this page (nacl-fast through TearChain.newKey). The PRIVATE key is kept in localStorage ONLY in encrypted form (PBKDF2-SHA256, 210000 rounds, then AES-256-GCM, Web Crypto)
 * and is offered as a downloadable key file; the passphrase is never stored. Unlocking puts the secret in sessionStorage (this tab only, gone when the tab closes) so the synchronous page code can sign.
 * The key never goes into a row, an issue, a URL or the chain: rows carry the PUBLIC key and a signature (TearChain.signRow). Losing the file loses the wallet (stated on the page). */
var TearWallet = (function () {
  var FILE = 'tearit_keyfile', SESS = 'tearit_sec', NON = 'tearit_nonce', ITER = 210000;
  function enc(s) { return new TextEncoder().encode(s); }
  function b2h(a) { var s = '', i; a = new Uint8Array(a); for (i = 0; i < a.length; i++) s += (a[i] < 16 ? '0' : '') + a[i].toString(16); return s; }
  function h2b(h) { var o = new Uint8Array(h.length / 2), i; for (i = 0; i < o.length; i++) o[i] = parseInt(h.substr(i * 2, 2), 16); return o; }
  function aes(pass, salt, usage) {
    return crypto.subtle.importKey('raw', enc(pass), 'PBKDF2', false, ['deriveKey']).then(function (k) {
      return crypto.subtle.deriveKey({ name: 'PBKDF2', salt: salt, iterations: ITER, hash: 'SHA-256' }, k, { name: 'AES-GCM', length: 256 }, false, usage); }); }
  /* seal(secHex, pass) -> Promise<key file object>: { v:1, kdf, pub, salt, iv, ct } (all hex); the public key rides along in the clear so the page can show who you are while locked */
  function seal(secHex, pass) {
    var salt = crypto.getRandomValues(new Uint8Array(16)), iv = crypto.getRandomValues(new Uint8Array(12)), pub = secHex.slice(64);
    return aes(pass, salt, ['encrypt']).then(function (k) { return crypto.subtle.encrypt({ name: 'AES-GCM', iv: iv, additionalData: enc(pub) }, k, h2b(secHex)); })
      .then(function (ct) { return { v: 1, kdf: 'PBKDF2-SHA256-' + ITER, pub: pub, salt: b2h(salt), iv: b2h(iv), ct: b2h(ct) }; }); }
  /* open(fileObject, pass) -> Promise<secHex>; a wrong passphrase or a changed file rejects with 'wrong passphrase or damaged key file' (the public key is authenticated data) */
  function open(f, pass) {
    if (!f || f.v !== 1 || !/^[0-9a-f]{64}$/.test(f.pub || '') || !f.salt || !f.iv || !f.ct) return Promise.reject(new Error('not a TEAR-IT key file'));
    return aes(pass, h2b(f.salt), ['decrypt']).then(function (k) { return crypto.subtle.decrypt({ name: 'AES-GCM', iv: h2b(f.iv), additionalData: enc(f.pub) }, k, h2b(f.ct)); })
      .then(function (pt) { var sec = b2h(pt); if (sec.length !== 128 || sec.slice(64) !== f.pub) throw new Error('key file does not match its public key'); return sec; },
            function () { throw new Error('wrong passphrase or damaged key file'); }); }
  function stored() { try { return JSON.parse(localStorage.getItem(FILE) || 'null'); } catch (e) { return null; } }
  function pub() { var f = stored(); return f ? f.pub : ''; }
  function unlocked() { return !!sessionStorage.getItem(SESS); }
  function lock() { sessionStorage.removeItem(SESS); }
  /* create(pass) -> Promise<{ pub, file }>: makes the key, stores the encrypted file, leaves the wallet unlocked */
  function create(pass) {
    if (String(pass || '').length < 8) return Promise.reject(new Error('passphrase must be at least 8 characters'));
    if (stored()) return Promise.reject(new Error('this browser already has a wallet: download its key file, then remove it first'));
    var k = TearChain.newKey(); return seal(k.sec, pass).then(function (f) { localStorage.setItem(FILE, JSON.stringify(f)); sessionStorage.setItem(SESS, k.sec); return { pub: f.pub, file: JSON.stringify(f) }; }); }
  function unlock(pass) { var f = stored(); if (!f) return Promise.reject(new Error('no wallet in this browser')); return open(f, pass).then(function (sec) { sessionStorage.setItem(SESS, sec); return f.pub; }); }
  /* importFile(text, pass): puts a downloaded key file in this browser (replacing none: refuses when another wallet is there) and unlocks it */
  function importFile(text, pass) { var f; try { f = JSON.parse(text); } catch (e) { return Promise.reject(new Error('not a TEAR-IT key file')); }
    var cur = stored(); if (cur && cur.pub !== f.pub) return Promise.reject(new Error('another wallet is already here: download its key file first, then remove it'));
    return open(f, pass).then(function (sec) { localStorage.setItem(FILE, JSON.stringify(f)); sessionStorage.setItem(SESS, sec); return f.pub; }); }
  function exportText() { return localStorage.getItem(FILE) || ''; }
  /* removeWallet(): deletes the encrypted key from THIS browser (the page asks the user to confirm and to have downloaded the file) */
  function removeWallet() { localStorage.removeItem(FILE); sessionStorage.removeItem(SESS); }
  /* nonce: milliseconds, bumped above the last one used here, so two rows never share a nonce (one nonce is usable once per key on a chain) */
  function nonce() { var n = Math.max(Date.now(), (+localStorage.getItem(NON) || 0) + 1); localStorage.setItem(NON, String(n)); return String(n); }
  /* sign(chainId, innerRow) -> the SIGNED wrapper row; throws when locked */
  function sign(cid, inner) { var s = sessionStorage.getItem(SESS); if (!s) throw new Error('wallet is locked'); return TearChain.signRow(s, cid, inner, nonce()); }
  return { create: create, unlock: unlock, lock: lock, importFile: importFile, exportText: exportText, removeWallet: removeWallet, pub: pub, unlocked: unlocked, sign: sign, seal: seal, open: open };
})();
