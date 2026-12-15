/* tearit-web app.js: shared by every page. All rules live in chain.js (and the wallet in wallet.js); this file keeps the chain text in the browser, signs, syncs and draws.
 * 2026-11-30 (design 16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md): owners are KEYS, not typed words. TA.act signs every row with the unlocked wallet; TA.owner() is the name your
 * key is bound to on the chain; the published chain/latest.txt is the one shared world: Sync pulls it and re-applies YOUR signed rows on top, Submit sends them to the steward (a prefilled GitHub issue).
 * Uploading a file never makes you an owner: it can only show you a world. */
var TA = (function () {
  var KEY = 'tearit_web_chain_v1', CANON = 'tearit_canon_v1', REPO = 'tearitco/tearit-web', CFG = { zeros: 2, initial: 50 };  /* web chain: block reward 50 coins (the C chain's 10500 would make every cost meaningless); the steward uses the SAME cfg */
  function $(i) { return document.getElementById(i); }
  function load() { return localStorage.getItem(KEY) || ''; }
  function save(t) { localStorage.setItem(KEY, t); }
  function ts() { return Math.floor(Date.now() / 1000); }
  function id(s) { return String(s || '').toLowerCase().replace(/[^a-z0-9_-]/g, '').slice(0, 24); }
  var cT = null, cV = null;   /* verify() of the whole chain costs one signature check per row: remember the answer for the text it was made for */
  function state() { var t = load(); if (t !== cT || !cV) { cV = TearChain.verify(t, CFG); cT = t; } return cV; }
  function owner() { var k = TearWallet.pub(), keys = state().keys || {}, want = localStorage.getItem('tearit_owner') || '', n; if (!k) return ''; if (want && keys[want] === k) return want; for (n in keys) if (keys[n] === k) return n; return ''; }
  function setOwner(o) { o = id(o); if (((state().keys || {})[o]) && state().keys[o] === TearWallet.pub()) localStorage.setItem('tearit_owner', o); }   /* only a name bound to YOUR key can be chosen */
  function curPet() { return localStorage.getItem('tearit_pet') || ''; }
  function setPet(p) { localStorage.setItem('tearit_pet', p); }
  /* mine ONE block holding rows, paid to `miner`; every row is SIGNED first. The page refuses a block the verifier refuses and says why. Returns { ok, why, tries } */
  function act(miner, rows) {
    var t = load(), v0 = state(), cid, i, signed = [];
    if (!t) return { ok: false, why: 'no world loaded yet: press Sync on the Home page' };
    if (!v0.ok) return { ok: false, why: v0.error };
    if (!v0.signed) return { ok: false, why: 'this is an old unsigned save (read only): press Sync on the Home page to join the shared signed world' };
    if (!rows.length) return { ok: false, why: 'mining belongs to the steward in the shared world (a block you mine here could never be on the shared chain): use the Faucet for coins' };
    if (!TearWallet.unlocked()) return { ok: false, why: 'your wallet is locked: unlock it on the Home page' };
    cid = TearChain.chainId(t); for (i = 0; i < rows.length; i++) signed.push(TearWallet.sign(cid, rows[i]));
    var m = TearChain.mine(t, miner, signed, ts(), CFG, 3000000); if (!m.ok) return { ok: false, why: 'mining gave up' };
    var n = t + m.line + '\n', v = TearChain.verify(n, CFG); if (!v.ok) return { ok: false, why: v.error };
    save(n); return { ok: true, tries: m.tries };
  }
  /* merge(other text): the fork rule, with the signed-chain guards inside TearChain.merge. An unsigned save that a signed chain replaces is parked under tearit_legacy_chain, never thrown away. */
  function merge(other) { var old = load(), r = TearChain.merge(old, other, CFG); if (r.ok && r.winner === 'b') { if (old && !TearChain.isSigned(old)) localStorage.setItem('tearit_legacy_chain', old); save(r.text); } return r; }
  /* ---- the shared world ---- */
  function sigKey(r) { var f = r.split('|'); return f[0] === 'SIGNED' ? f[1] + ':' + f[2] : ''; }
  /* pendingRows(): my signed rows that the last pulled published chain does not hold yet */
  function pendingRows() { var seen = {}, out = [], k; TearChain.rowList(localStorage.getItem(CANON) || '').forEach(function (r) { k = sigKey(r); if (k) seen[k] = 1; });
    TearChain.rowList(load()).forEach(function (r) { k = sigKey(r); if (k && !seen[k]) out.push(r); }); return out; }
  /* rebase(canon text): adopt the published chain and re-apply my pending signed rows on top (rows the chain now refuses, for example a name someone claimed first, are returned in `dropped`) */
  function rebase(canon) {
    var cv = TearChain.verify(canon, CFG); if (!cv.ok) return { ok: false, why: 'the published chain does not verify: ' + cv.error };
    if (!cv.signed) return { ok: false, why: 'the published chain is not a signed world yet' };
    var mine = pendingRows(), local = load(), out = { ok: true, dropped: [], kept: 0, replaced: false }, text = canon, r;
    if (local && TearChain.chainId(local) !== TearChain.chainId(canon)) { localStorage.setItem(TearChain.isSigned(local) ? 'tearit_other_world' : 'tearit_legacy_chain', local); mine = []; out.replaced = true; }
    if (mine.length) { r = TearChain.applyRows(canon, '_ranch', mine, ts(), CFG); text = r.text; out.kept = r.accepted.length; out.dropped = r.rejected; }
    localStorage.setItem(CANON, canon); save(text); out.height = TearChain.verify(text, CFG).height; return out; }
  function sync() { return fetch('chain/latest.txt?t=' + Date.now(), { cache: 'no-store' }).then(function (r) { if (!r.ok) throw new Error('no published world (' + r.status + ')'); return r.text(); }).then(rebase); }
  /* SENT rows: after the user opens the prefilled issue the rows are marked sent for 10 minutes, so Submit does not send them twice while the bot and GitHub Pages catch up (measured 2026-11-30: the bot commits a block, Pages serves it about 85 s later) */
  function sentMap() { try { return JSON.parse(localStorage.getItem('tearit_sent') || '{}'); } catch (e) { return {}; } }
  function unsentRows() { var s = sentMap(), now = Date.now(); return pendingRows().filter(function (r) { var t = s[sigKey(r)]; return !t || now - t > 600000; }); }
  function markSent(rows) { var s = sentMap(), now = Date.now(), k; for (k in s) if (now - s[k] > 3600000) delete s[k]; rows.forEach(function (r) { s[sigKey(r)] = now; }); localStorage.setItem('tearit_sent', JSON.stringify(s)); }
  function clearSent() { localStorage.removeItem('tearit_sent'); }
  /* submitLinks(): prefilled GitHub issues (labelled tx) holding at most 6 signed rows each; the steward bot verifies each row ALONE with the same chain.js and mines the good ones into the shared chain */
  function submitLinks(all) { var rows = all ? pendingRows() : unsentRows(), out = [], i, ch; for (i = 0; i < rows.length; i += 6) { ch = rows.slice(i, i + 6); out.push({ n: ch.length, url: 'https://github.com/' + REPO + '/issues/new?labels=tx&title=' + encodeURIComponent('tx: ' + ch.length + ' signed row(s)') + '&body=' + encodeURIComponent(ch.join('\n')) }); } return out; }
  /* claim(): bind the name chosen at wallet creation to my key (a signed KEY row; the shared chain keeps the first claim) */
  /* coins(wallet): the hourly Faucet row (CLAIM|wallet|ts|proof of work), signed like every row */
  function coins(w) { var t = ts(); return act('_ranch', ['CLAIM|' + w + '|' + t + '|' + TearChain.claimPow(w, t)]); }
  function claim() { var nm = localStorage.getItem('tearit_want'), pub = TearWallet.pub();
    function go() { var s = state(), r; if (!s.ok || !s.signed) return { ok: false, why: 'no signed world loaded: press Sync' }; if ((s.keys || {})[nm] === pub) { localStorage.removeItem('tearit_want'); setOwner(nm); return { ok: true }; }
      r = act('_ranch', ['KEY|' + nm + '|' + pub + '|' + ts()]); if (r.ok) { localStorage.removeItem('tearit_want'); setOwner(nm); } return r; }
    if (!nm || !pub) return Promise.resolve({ ok: true, none: true }); if (!TearWallet.unlocked()) return Promise.resolve({ ok: false, why: 'unlock your wallet first' });
    if (state().signed) return Promise.resolve(go()); return sync().then(function (sr) { return sr.ok ? go() : sr; }); }
  /* ---- CHAT through the chain (2026-11-30): a message is a signed MSG row, MSG|from|channel|text|ts. Channels: 'general', a direct-message channel dm:<a>:<b> (names sorted), or any text. EVERYTHING IS PUBLIC and permanent
   * (the chain is public): authenticity is proven (only the key that holds "from" can post as it), privacy is NOT. A message reaches the other player after Submit + the bot + Pages (about 1 to 3 minutes): slow mail, not live chat. ---- */
  function dmChannel(a, b) { var s = [id(a), id(b)].sort(); return 'dm:' + s[0] + ':' + s[1]; }
  function dmPeer(ch, me) { var p = String(ch).split(':'); return p.length === 3 && p[0] === 'dm' ? (p[1] === me ? p[2] : (p[2] === me ? p[1] : '')) : ''; }
  function pendingMsgs() { var out = {}; pendingRows().forEach(function (r) { var f = r.split('|'), inner = f.slice(4).join('|').split('|'); if (inner[0] === 'MSG' && inner.length === 5) out[inner[1] + '|' + inner[2] + '|' + inner[3] + '|' + inner[4]] = 1; }); return out; }
  /* thread(channel): the messages of one channel, oldest first, with .pending for those not on the published chain yet; in a dm channel only its two names count (anyone can write into a channel, so the others are hidden) */
  function thread(ch) { var pend = pendingMsgs(), p = String(ch).split(':'), out = [];
    (TearChain.messages(load(), ch, CFG) || []).forEach(function (m) { if (p.length === 3 && p[0] === 'dm' && m.from !== p[1] && m.from !== p[2]) return; out.push({ from: m.from, text: m.text, ts: m.ts, pending: !!pend[m.from + '|' + m.channel + '|' + m.text + '|' + m.ts] }); });
    return out; }
  /* channels(): general plus every channel with a message that is public or a dm I am in */
  function channels(me) { var seen = { general: 1 }, out = ['general'], s = state(); (s.messages || []).forEach(function (m) { if (seen[m.channel]) return; var p = m.channel.split(':'); if (p[0] === 'dm' && p.length === 3 && !dmPeer(m.channel, me)) return; seen[m.channel] = 1; out.push(m.channel); }); return out; }
  /* say(channel, text, asName): signs and mines one MSG row (from = your name unless a pet of yours is given) */
  function say(ch, text, asName) { var me = asName || owner(), t = TearChain.cleanText(text).replace(/^\s+|\s+$/g, ''); if (!me) return { ok: false, why: 'make and unlock a wallet first' }; if (!t) return { ok: false, why: 'type a message' }; if (!ch || /[|;\n]/.test(ch) || ch.length > 60) return { ok: false, why: 'bad channel name' };
    return act('_ranch', ['MSG|' + me + '|' + ch + '|' + t + '|' + ts()]); }
  function header(on) {
    var h = $('hdr'); if (!h) return;
    function a(href, label, k) { return '<a href="' + href + '"' + (on === k ? ' class="on"' : '') + '>' + label + '</a>'; }
    h.innerHTML = '<img src="img/logo.png" alt="TEAR-IT"><b>TEAR-IT RANCH</b><nav>' + a('index.html', 'Home', 'home') + a('ranch.html', 'My ranch', 'ranch') + a('market.html', 'Market', 'market') + a('store.html', 'Store', 'store') + a('auction.html', 'Auctions', 'auction') + a('arena.html', 'Arena', 'arena') + a('chat.html', 'Chat', 'chat') + a('chain.html', 'The chain', 'chain') + a('help.html', 'Help', 'help') + a('soulpen.html', 'Soul Pen', 'soulpen') + '<a href="https://github.com/tearitco/tearit-web">Source</a></nav>';
  }
  function esc(s) { return String(s).replace(/[&<>"]/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]; }); }
  function petImg(g) { return 'img/pets/' + g.speciesIx + '.png'; }
  function bar(v, max, cls) { return '<div class="bar ' + (cls || '') + '"><i style="width:' + Math.max(0, Math.min(100, Math.round(v * 100 / max))) + '%"></i></div>'; }
  function download(name, text) { var a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([text], { type: 'text/plain' })); a.download = name; document.body.appendChild(a); a.click(); a.remove(); }
  /* panel(elementId, onChange): the wallet and shared-world card (create / import / unlock / lock, claim name, Sync, Submit). onChange runs after anything that can change who you are or what is loaded. */
  function panel(elId, onChange) {
    var el = $(elId); if (!el) return;
    function say(t) { var m = $('tw_msg'); if (m) m.textContent = t; }
    function changed() { draw(); if (onChange) onChange(); }
    function fail(e) { say(e && e.message ? e.message : String(e)); }
    function draw() {
      var pub = TearWallet.pub(), s = state(), keys = s.keys || {}, names = [], n, h, pr = s.ok && s.signed ? pendingRows().length : 0, un = s.ok && s.signed ? unsentRows().length : 0;
      for (n in keys) if (pub && keys[n] === pub) names.push(n);
      h = '<small>' + (s.ok && s.signed ? 'Shared world loaded: ' + s.height + ' blocks, ' + pr + ' of your row(s) not on the published chain yet' + (pr && !un ? ' (all sent: the bot and GitHub Pages need 1 to 3 minutes, then press Sync)' : '') + '.' : (load() ? 'You have an old unsigned save (read only). Press Sync to join the shared signed world.' : 'No world loaded yet. Press Sync.')) + '</small>';
      h += '<p><button id="tw_sync" class="sec">Sync with the published world</button> <button id="tw_sub" class="sec"' + (un ? '' : ' disabled') + '>Submit my rows (GitHub)</button>' + (pr && !un ? ' <button id="tw_again" class="sec">Send them again</button>' : '') + '</p>';
      if (!pub) h += '<h3>Make your wallet</h3><label>your name<input id="tw_nm" maxlength="24" placeholder="a-z 0-9 _ -"></label><label>passphrase (8+ characters, protects your key file)<input id="tw_pw" type="password"></label><button id="tw_mk">Create wallet</button> <label class="dim">or load a key file <input type="file" id="tw_imp" style="width:auto"></label><small>A key is made in this browser and you download it as an encrypted file. <b>Keep the file safe: if you lose it, you lose this wallet and its pets.</b> Nobody can restore it.</small>';
      else if (!TearWallet.unlocked()) h += '<h3>Your wallet is locked</h3><small>key <code>' + pub.slice(0, 12) + '...</code>' + (names.length ? ', name ' + esc(names.join(', ')) : '') + '</small><label>passphrase<input id="tw_pw" type="password"></label><button id="tw_un">Unlock</button>';
      else h += '<h3>Your wallet</h3><small>key <code>' + pub.slice(0, 12) + '...</code> &middot; ' + (names.length ? 'name <b>' + esc(names.join(', ')) + '</b>' : (localStorage.getItem('tearit_want') ? 'name <b>' + esc(localStorage.getItem('tearit_want')) + '</b> not claimed yet' : 'no name yet')) + '</small><p>' + (localStorage.getItem('tearit_want') ? '<button id="tw_claim">Claim my name</button> ' : '') + '<button id="tw_dl" class="sec">Download key file</button> <button id="tw_lk" class="sec">Lock</button></p>';
      h += '<div id="tw_msg"></div>'; el.innerHTML = h; bind();
    }
    function bind() {
      var b = function (i, f) { var e = $(i); if (e) e.onclick = f; };
      b('tw_sync', function () { say('syncing...'); sync().then(function (r) { if (!r.ok) return say(r.why); say('synced: ' + r.height + ' blocks' + (r.replaced ? '; your old save was kept aside and replaced by the shared world' : '') + (r.kept ? '; ' + r.kept + ' of your row(s) re-applied' : '') + (r.dropped.length ? '; REFUSED now: ' + r.dropped.map(function (d) { return d.why; }).join(', ') : '')); changed(); }).catch(fail); });
      b('tw_again', function () { clearSent(); changed(); });
      b('tw_sub', function () { var l = submitLinks(), m = $('tw_msg'); markSent(unsentRows()); m.innerHTML = l.map(function (x, i) { return '<div><a target="_blank" rel="noopener" href="' + x.url + '">Open GitHub issue ' + (i + 1) + ' (' + x.n + ' row' + (x.n > 1 ? 's' : '') + ')</a></div>'; }).join('') + '<small>Press "Submit new issue" on GitHub. The steward bot checks each signed row and adds the good ones to the shared chain; press Sync a minute later.</small>'; });
      b('tw_mk', function () { var nm = id($('tw_nm').value); if (!nm || nm.charAt(0) === '_') return say('choose a name with a-z 0-9 - only'); localStorage.setItem('tearit_want', nm);
        TearWallet.create($('tw_pw').value).then(function (r) { download('tearit-wallet-' + nm + '.json', r.file); say('wallet made. Your encrypted key file was downloaded: keep it safe.'); return claim(); }).then(function (r) { if (r && !r.ok) say('wallet made and key file downloaded. Name not claimed yet: ' + r.why); changed(); }).catch(function (e) { localStorage.removeItem('tearit_want'); fail(e); }); });
      b('tw_un', function () { TearWallet.unlock($('tw_pw').value).then(function () { return claim(); }).then(function () { changed(); }).catch(fail); });
      b('tw_claim', function () { claim().then(function (r) { say(r.ok ? 'name claimed locally: press Submit to put it on the shared chain' : r.why); changed(); }).catch(fail); });
      b('tw_dl', function () { download('tearit-wallet.json', TearWallet.exportText()); });
      b('tw_lk', function () { TearWallet.lock(); changed(); });
      var f = $('tw_imp'); if (f) f.onchange = function (e) { var pw = $('tw_pw').value; if (!pw) { say('type the key file passphrase first, then choose the file'); e.target.value = ''; return; } var rd = new FileReader(); rd.onload = function () { TearWallet.importFile(String(rd.result), pw).then(function () { say('key loaded'); changed(); }).catch(fail); }; rd.readAsText(e.target.files[0]); };
    }
    draw();
  }
  return { $: $, load: load, save: save, ts: ts, id: id, owner: owner, setOwner: setOwner, curPet: curPet, setPet: setPet, state: state, act: act, merge: merge, header: header, esc: esc, petImg: petImg, bar: bar, download: download, CFG: CFG,
           coins: coins, sync: sync, rebase: rebase, pendingRows: pendingRows, unsentRows: unsentRows, markSent: markSent, clearSent: clearSent, submitLinks: submitLinks, dmChannel: dmChannel, dmPeer: dmPeer, thread: thread, channels: channels, say: say, claim: claim, panel: panel };
})();
