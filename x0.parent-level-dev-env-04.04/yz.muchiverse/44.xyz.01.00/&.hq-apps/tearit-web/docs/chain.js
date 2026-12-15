/*nbjs-script-boundary*/
/* tearit-web chain.js: the browser side of the pal-chain AND the ranch rules (experimental web chain, owner 2026-11-24: "keep it experimental, signing can wait"; pets are wallets, Monster Rancher style).
 * ONE pure ES5 file (no DOM, no modules) so the same bytes run in the page, in a Web Worker and in the house's JS runner (harness case web_chain).
 * Block line (same as 041.pal-chain/chain_miner.c): BLOCK|index|prev_hash|nonce|hash|timestamp|miner|tx_list ; hash = SHA-256 of "index|prev|nonce|tx_list".
 * Rows inside tx_list: TX|from|to|amount|ts|id  (balance checked)  MSG|from|channel|text|ts  (social row)  FAUCET|wallet|amount|ts  (web-chain rule: <=1000, 3600 s apart per wallet).
 * Fork rule (merge): both copies are fully verified; the valid chain with the most cumulative work wins (work per block = 16^zeros); a tie keeps the first argument.
 * NOT here: signatures (later), peer-to-peer, the steward bot. */
(function (root) {
  var K = [0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2];
  function utf8(s) { var o = [], i, c; for (i = 0; i < s.length; i++) { c = s.charCodeAt(i);
      if (c < 128) o.push(c); else if (c < 2048) o.push(192 | (c >> 6), 128 | (c & 63));
      else if (c >= 0xd800 && c < 0xdc00 && i + 1 < s.length) { c = 0x10000 + ((c & 0x3ff) << 10) + (s.charCodeAt(++i) & 0x3ff); o.push(240 | (c >> 18), 128 | ((c >> 12) & 63), 128 | ((c >> 6) & 63), 128 | (c & 63)); }
      else o.push(224 | (c >> 12), 128 | ((c >> 6) & 63), 128 | (c & 63)); } return o; }
  function sha256(str) {
    var m = utf8(str), l = m.length, i, j, w = [], H = [0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19];
    m.push(0x80); while (m.length % 64 !== 56) m.push(0);
    var hi = Math.floor(l / 0x20000000), lo = (l << 3) >>> 0;
    m.push((hi >>> 24) & 255, (hi >>> 16) & 255, (hi >>> 8) & 255, hi & 255, (lo >>> 24) & 255, (lo >>> 16) & 255, (lo >>> 8) & 255, lo & 255);
    function rr(x, n) { return (x >>> n) | (x << (32 - n)); }
    for (i = 0; i < m.length; i += 64) {
      for (j = 0; j < 16; j++) w[j] = ((m[i + 4 * j] << 24) | (m[i + 4 * j + 1] << 16) | (m[i + 4 * j + 2] << 8) | m[i + 4 * j + 3]) | 0;
      for (j = 16; j < 64; j++) { var s0 = rr(w[j - 15], 7) ^ rr(w[j - 15], 18) ^ (w[j - 15] >>> 3), s1 = rr(w[j - 2], 17) ^ rr(w[j - 2], 19) ^ (w[j - 2] >>> 10); w[j] = (w[j - 16] + s0 + w[j - 7] + s1) | 0; }
      var a = H[0], b = H[1], c = H[2], d = H[3], e = H[4], f = H[5], g = H[6], h = H[7];
      for (j = 0; j < 64; j++) { var S1 = rr(e, 6) ^ rr(e, 11) ^ rr(e, 25), ch = (e & f) ^ (~e & g), t1 = (h + S1 + ch + K[j] + w[j]) | 0, S0 = rr(a, 2) ^ rr(a, 13) ^ rr(a, 22), mj = (a & b) ^ (a & c) ^ (b & c), t2 = (S0 + mj) | 0;
        h = g; g = f; f = e; e = (d + t1) | 0; d = c; c = b; b = a; a = (t1 + t2) | 0; }
      H[0] = (H[0] + a) | 0; H[1] = (H[1] + b) | 0; H[2] = (H[2] + c) | 0; H[3] = (H[3] + d) | 0; H[4] = (H[4] + e) | 0; H[5] = (H[5] + f) | 0; H[6] = (H[6] + g) | 0; H[7] = (H[7] + h) | 0;
    }
    var out = ''; for (i = 0; i < 8; i++) out += ('00000000' + (H[i] >>> 0).toString(16)).slice(-8); return out;
  }
  var ZERO = new Array(65).join('0');
  var DEF = { zeros: 2, initial: 10500, halving: 1000, supply: 21000000, faucetMax: 1000, faucetGap: 3600, claim: 100, claimZeros: 4, faucetEnd: 40, offerTTL: 200 };
  function cfgOf(c) { var o = {}, k; for (k in DEF) o[k] = (c && c[k] !== undefined) ? c[k] : DEF[k]; return o; }
  function reward(i, c) { c = cfgOf(c); var e = Math.floor(i / c.halving); return e > 40 ? 0 : Math.floor(c.initial / Math.pow(2, e)); }
  function meets(h, z) { for (var i = 0; i < z; i++) if (h.charAt(i) !== '0') return false; return true; }
  /* ---- THE RANCH: data, not code. Every number of the game lives in this one table (the pet rules below only read it). Placeholder art/names: our own art comes later. ---- */
  var RANCH = {
    species: ['Fire', 'Water', 'Earth', 'Wind', 'Light', 'Dark', 'Lightning', 'Ice', 'Cosmic', 'Celestial'],
    stats: ['LIF', 'POW', 'INT', 'SKI', 'SPD', 'DEF'],
    foods: { bread: { cost: 5, fat: 5, stat: '', n: 0 }, meat: { cost: 20, fat: 15, stat: 'POW', n: 1 }, fruit: { cost: 12, fat: 10, stat: 'INT', n: 1 }, tonic: { cost: 50, fat: 30, stat: 'LIF', n: 2 } },
    drills: { sprint: { stat: 'SPD', cost: 10, gain: 3, fat: 12 }, lift: { stat: 'POW', cost: 10, gain: 3, fat: 12 }, study: { stat: 'INT', cost: 10, gain: 3, fat: 8 }, spar: { stat: 'SKI', cost: 15, gain: 3, fat: 15 }, guard: { stat: 'DEF', cost: 10, gain: 3, fat: 10 }, jog: { stat: 'LIF', cost: 10, gain: 2, fat: 6 } },
    ranks: ['E', 'D', 'C', 'B', 'A', 'S'],  /* ranked AI ladder (Monster Rancher style): you must have beaten the rank below to enter a rank */
    rank: { E: { entry: 10, prize: 60, rival: 90 }, D: { entry: 20, prize: 130, rival: 125 }, C: { entry: 40, prize: 280, rival: 160 }, B: { entry: 80, prize: 600, rival: 200 }, A: { entry: 160, prize: 1300, rival: 245 }, S: { entry: 320, prize: 3000, rival: 295 } },
    items: { dumbbell: { cost: 30, n: 2 }, charm: { cost: 40, n: 20 }, elixir: { cost: 60, n: 0 } },
    facilities: { gym: { base: 100, max: 3 }, barn: { base: 80, max: 3 } },
    restFat: 40, barnRest: 10, tiredHalf: 60, tiredMax: 100, statCap: 99, compFat: 20, roll: 40, ai: ['Gruff', 'Mira', 'Tobo', 'Vexa', 'Bram', 'Lune', 'Oko', 'Pip', 'Rask', 'Sable', 'Tamsin', 'Yuki'], maxPets: 16, maxActive: 6, auction: { rake: 5, minBlocks: 2, maxBlocks: 500 }, arena: { modes: { '1v1': { min: 2, max: 2 }, '2v2': { min: 4, max: 4 }, ffa: { min: 3, max: 8 }, hang: { min: 2, max: 2 } }, entry: 20, rake: 10, aiBase: 90, aiSpan: 40 }, cols: 12, rows: 8, blocked: [[1, 1], [10, 1]]  /* the ranch grid (hai-style: positions are rows); the gym stands on (1,1) and the barn on (10,1); at most maxActive pets are out at once, the rest are frozen in storage */
  };
  var VERBS = ['TX', 'MSG', 'FAUCET', 'CLAIM', 'SIGNED', 'KEY', 'SIGNING', 'PET', 'FEED', 'TRAIN', 'REST', 'COMPETE', 'UPGRADE', 'FREEZE', 'THAW', 'TRANSFER', 'LIST', 'UNLIST', 'BUY', 'BUYITEM', 'USEITEM', 'GIVEITEM', 'CHALLENGE', 'MOVE', 'ARENA', 'JOIN', 'LEAVE', 'FIGHT', 'FILL', 'WOPT', 'AUCTION', 'BID', 'TEACH', 'TOKEN', 'MINT', 'XFER', 'OFFER', 'ACCEPT', 'CANCEL'];
  /* ---- the WORD DUEL (owner 2026-12-08, D230 and D231, design 16.game/TEAR-IT-WORD-DUEL-HANGMAN-WHEEL-PVP-DESIGN-2026-12-08.md): pets are taught words (TEACH|pet|word|owner|ts, costs coins, a weight is a property of the pet) and play HANGMAN against each other
   * in an arena of mode 'hang'. The whole match is a pure function of rows: the phrase comes from the hash of a block AFTER both pets joined (so nobody can teach for it), the pets' words are the SNAPSHOT taken at JOIN, and every guess is a rule (never a model). ---- */
  var WORD = { lives: 6, maxTurns: 80, teachCost: 5, maxWords: 40, base: 10, hit: 2, cap: 99, k: 32, start: 1000, wait: 2, freq: 'etaoinshrdlcumwfgypbvkjxqz', solve: [40, 55, 70], retry: 10, elo: [500, 571, 640, 703, 760, 808, 849, 882, 909] };
  var BANK = ['p01|Lo had obtained Zoar, and the sun had risen.', 'p02|So Esau set out that day and returned to Seir.', 'p03|O Lord, I have been waiting for your salvation.', 'p04|Three times a year, you must keep your loyalty to me.', 'p05|The east side of the court was fifty cubits wide.', 'p06|If she is a woman, you must estimate her at thirty shekels.', 'p07|The Israelites set out and camped in Abor.', 'p08|Set out from Magishilu and camped in Tahar.', 'p09|The Lord our God made a covenant with us in Mount Horeb.', 'p10|One is King Hepher, and the other is King Hepher.', 'p11|He was even more afraid of David and was often his enemy.', 'p12|During his lifetime, Ravana was always at war with Jaraboam.', 'p13|Axian, the sixth son, and David, the seventh son.', 'p14|Some of the priests used spices to make anointing oil.', 'p15|The king sent for the elders of Judah and Jerusalem.', 'p16|What you know, I also know, and it is not inferior to you.', 'p17|I now open my mouth and speak with my tongue.', 'p18|He will guide the meek with justice and teach them his ways.', 'p19|I use linen as clothes, which makes them laugh and talk.', 'p20|The young lion roared to catch food and asked God for food.', 'p21|I value all your commands, so I will not be ashamed.', 'p22|I lived with him for a long time who hated harmony.', 'p23|This will heal your navel and nourish your bones.', 'p24|Rebuke in person is better than love behind the scenes.', 'p25|Make your weak hands strong and your feeble knees firm.', 'p26|You have made us filth and dregs among all peoples.', 'p27|Therefore a finger appeared from God to write this text.', 'p28|So the devil left Jesus, and angels came to wait on Him.', 'p29|Therefore, listen to the parable of the sower.', 'p30|Five of them are foolish and five are wise.', 'p31|The people begged Jesus to leave their country.', 'p32|But he threw away the linen and fled naked.', 'p33|Judah, son of Jacob, and Judah Iscariot, the traitor.', 'p34|When he heard this, he was very sad, for he was very rich.', 'p35|This man went to Pilate and asked for the body of Jesus.', 'p36|I do not accept the glory from others.', 'p37|There, many believed in Jesus.', 'p38|Peter did not admit it. Immediately the rooster crows.', 'p39|The Lord was with them, and many believed and turned to Him.', 'p40|He will repay each one according to his deeds.', 'p41|If anyone loves God, this person is known to God.', 'p42|But whoever boasts, let him boast in the Lord.', 'p43|Whenever I pray for you all, it is always with joy.', 'p44|Brothers, please pray for us.', 'p45|You do not like burnt offerings and sin offerings.'];   /* id|text: the rows of &.hq-apps/tearit-web/data/wordbank.pdl, judged against the bible-verses dep by the harness case word_duel */
  function wordsOf(t) { var a = String(t).toLowerCase().replace(/[^a-z ]/g, ' ').split(' '), o = [], i; for (i = 0; i < a.length; i++) if (a[i]) o.push(a[i]); return o; }
  function eloGain(ra, rb) { var d = Math.abs(ra - rb), i = Math.min(7, Math.floor(d / 50)), e = d >= 400 ? WORD.elo[8] : WORD.elo[i] + Math.floor((WORD.elo[i + 1] - WORD.elo[i]) * (d % 50) / 50); var ew = ra >= rb ? e : 1000 - e; return Math.floor((WORD.k * (1000 - ew) + 500) / 1000); }  /* the winner (rating ra) gains this, the loser loses the same */
  function duel(phrase, pa, pb, id) {
    var P = [pa, pb], ws = wordsOf(phrase), lives = [WORD.lives, WORD.lives], pts = [0, 0], got = {}, bad = {}, log = [], hits = [{}, {}], tried = [-100, -100], total = 0, shown = 0, t, w, i, j, c, who, winner = -1, frac, ok, best, sc, ch, pat, v, hid, l, sg, voice;
    for (i = 0; i < ws.length; i++) total += ws[i].length;
    function revealed() { var n = 0, a, b; for (a = 0; a < ws.length; a++) for (b = 0; b < ws[a].length; b++) if (got[ws[a].charAt(b)]) n++; return n; }
    function patOf(wd) { var s = '', b; for (b = 0; b < wd.length; b++) s += got[wd.charAt(b)] ? wd.charAt(b) : '_'; return s; }
    function pick(q, snap) { var s = {}, by = {}, a, b, k2, pt, vv, ok2, hl, x, bestL = '', bestS = 0;
      for (a = 0; a < ws.length; a++) { pt = patOf(ws[a]); if (pt.indexOf('_') < 0) continue;
        for (k2 in snap) { vv = k2; if (vv.length !== pt.length) continue; ok2 = true; hl = {};
          for (b = 0; b < vv.length; b++) { x = vv.charAt(b); if (pt.charAt(b) === '_') { if (got[x] || bad[x]) { ok2 = false; break; } hl[x] = 1; } else if (pt.charAt(b) !== x) { ok2 = false; break; } }
          if (ok2) for (x in hl) { s[x] = (s[x] || 0) + snap[vv]; (by[x] = by[x] || {})[vv] = 1; } } }
      for (a = 0; a < WORD.freq.length; a++) { x = WORD.freq.charAt(a); if (got[x] || bad[x]) continue; if (bestL === '' || (s[x] || 0) > bestS) { bestL = x; bestS = s[x] || 0; } }
      return { letter: bestL, score: bestS, by: by[bestL] || {} }; }
    for (t = 0; t < WORD.maxTurns && winner < 0; t++) { who = t % 2; sg = P[who].snap; voice = parseInt(sha256(P[who].seed + '|' + P[who].name + '|voice').substr(0, 2), 16) % 3;
      frac = Math.floor(revealed() * 100 / total);
      if (frac >= WORD.solve[voice] && frac - tried[who] >= WORD.retry) { ok = true; for (i = 0; i < ws.length; i++) if (patOf(ws[i]).indexOf('_') >= 0 && !sg[ws[i]]) ok = false; tried[who] = frac;
        log.push({ t: t, who: who, act: 'solve', ok: ok, frac: frac });
        if (ok) { winner = who; for (i = 0; i < ws.length; i++) if (sg[ws[i]]) hits[who][ws[i]] = 1; break; }
        lives[who]--; if (lives[who] <= 0) winner = 1 - who; continue; }
      best = pick(P[who], sg); ch = best.letter; c = 0; for (i = 0; i < ws.length; i++) for (j = 0; j < ws[i].length; j++) if (ws[i].charAt(j) === ch) c++;
      if (c > 0) { got[ch] = 1; pts[who] += c; for (v in best.by) hits[who][v] = 1; log.push({ t: t, who: who, act: 'letter', letter: ch, n: c, because: Object.keys(best.by).sort() }); if (revealed() === total) winner = who; }
      else { bad[ch] = 1; lives[who]--; log.push({ t: t, who: who, act: 'letter', letter: ch, n: 0, because: Object.keys(best.by).sort() }); if (lives[who] <= 0) winner = 1 - who; } }
    if (winner < 0) { winner = pts[0] !== pts[1] ? (pts[0] > pts[1] ? 0 : 1) : (parseInt(sha256(id + '|' + P[0].name + '|' + P[1].name + '|tie').substr(0, 2), 16) % 2); }
    return { winner: winner, pts: pts, lives: lives, log: log, hits: hits, phrase: phrase };
  }
  var RLEN = { TEACH: 5, FEED: 5, TRAIN: 5, REST: 4, COMPETE: 5, UPGRADE: 5, FREEZE: 4, THAW: 4, TRANSFER: 5, LIST: 6, UNLIST: 4, BUY: 5, BUYITEM: 5, USEITEM: 5, GIVEITEM: 6, CHALLENGE: 5, MOVE: 6, ARENA: 5, JOIN: 5, LEAVE: 5, FIGHT: 4, FILL: 4, WOPT: 6, AUCTION: 9, BID: 6 };
  function isVerb(v) { for (var i = 0; i < VERBS.length; i++) if (VERBS[i] === v) return true; return false; }
  function okId(s) { return /^[a-z0-9_-]{1,24}$/.test(s); }
  /* ---- SIGNED ROWS (owner 2026-11-30, design 16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md): a chain whose block 0 holds the row SIGNING|1|<world salt> accepts only
   *   SIGNED|<pubkey 64 hex>|<nonce>|<sig 128 hex>|<inner row>        (Ed25519 through tweetnacl-fast, global nacl; the house signer is sig_op: same primitive and same context)
   *   KEY|name|pubkey|ts   (inner row, signed by that key: the name is bound to the key, first claim wins; a name is a CLAIM, the signature is the authority)
   * signed bytes = "chain:<block 0 hash>" 0x00 "<VERB>|<chain id>|<rest of the inner row>|<nonce>"; one nonce is usable once per key. The signer must hold the ACTOR of the row: the owner field (second-last)
   * of every ranch row, or the "from" wallet of TX / MSG / FAUCET (a pet wallet is held by its owner's key). A chain without SIGNING|1 is LEGACY and unchanged. ---- */
  function NACL() { return root.nacl || null; }
  function hex2b(h) { var o = [], i; if (typeof h !== 'string' || h.length % 2 || /[^0-9a-f]/.test(h)) return null; for (i = 0; i < h.length; i += 2) o.push(parseInt(h.substr(i, 2), 16)); return o; }
  function b2hex(a) { var s = '', i; for (i = 0; i < a.length; i++) s += (a[i] < 16 ? '0' : '') + a[i].toString(16); return s; }
  function canon(cid, inner, nonce) { var i = inner.indexOf('|'); return inner.slice(0, i) + '|' + cid + '|' + inner.slice(i + 1) + '|' + nonce; }
  function sigMsg(cid, inner, nonce) { return new Uint8Array(utf8('chain:' + cid + '\u0000' + canon(cid, inner, nonce))); }
  function sigOk(pubHex, sigHex, cid, inner, nonce) { var N = NACL(), p = hex2b(pubHex), s = hex2b(sigHex); if (!N || !p || p.length !== 32 || !s || s.length !== 64 || inner.indexOf('|') < 0) return false;
    try { return N.sign.detached.verify(sigMsg(cid, inner, nonce), new Uint8Array(s), new Uint8Array(p)); } catch (e) { return false; } }
  var SIGNROW = /^SIGNING\|1\|[a-z0-9_-]{4,40}$/;   /* the last field is the WORLD SALT: block hashes do not cover miner or time, so without it two genesis blocks with the same rows would be the same chain id */
  function policyOf(P) { var r, k; if (!P.blocks || !P.blocks.length) return false; r = splitRows(P.blocks[0].txl); for (k = 0; k < r.length; k++) if (k === 0 && SIGNROW.test(r[k])) return true; return false; }
  /* genes(seed, name): the same words always hatch the same pet (SHA-256 of "seed|name"; bytes pick species, six stats of 10..30, lifespan 120..180 weeks, look) */
  function genes(seed, name) {
    var h = sha256(String(seed) + '|' + name), b = [], i, st = {};
    for (i = 0; i < 32; i++) b.push(parseInt(h.substr(i * 2, 2), 16));
    for (i = 0; i < 6; i++) st[RANCH.stats[i]] = 10 + b[i] % 21;
    return { species: RANCH.species[b[6] % RANCH.species.length], speciesIx: b[6] % RANCH.species.length, stats: st, life: 120 + b[7] % 61, hue: Math.round(b[8] * 360 / 256), sx: b[12] % RANCH.cols, sy: b[13] % RANCH.rows, eyes: b[9] % 4, horns: b[10] % 3, spots: b[11] % 4, hash: h };
  }
  function power(p) { return p.stats.POW + p.stats.INT + p.stats.SKI + p.stats.SPD + p.stats.DEF; }
  function splitRows(txl) { var out = [], parts = String(txl).split(';'), i, r; for (i = 0; i < parts.length; i++) { r = parts[i].replace(/^\s+|\s+$/g, ''); if (r) out.push(r); } return out; }
  function cleanText(s) { return String(s).replace(/[|;\r\n]/g, ' ').slice(0, 280); }
  function parse(text) { var lines = String(text).split('\n'), out = [], i, p;
    for (i = 0; i < lines.length; i++) { if (!lines[i]) continue; p = lines[i].split('|'); if (p[0] !== 'BLOCK' || p.length < 8) return { error: 'line ' + (i + 1) + ' is not a BLOCK row' };
      out.push({ index: +p[1], prev: p[2], nonce: p[3], hash: p[4], ts: +p[5], miner: p[6], txl: p.slice(7).join('|') }); }
    return { blocks: out }; }
  /* verify(text, cfg) -> { ok, height, work, balances, messages, pets, error, at } ; every rule the C chain enforces on receipt, plus MSG, FAUCET and the RANCH rows. */
  function verify(text, cfg) {
    var c = cfgOf(cfg), P = parse(text), bal = {}, msgs = [], last = {}, pets = {}, arenas = {}, auctions = {}, aorder = [], claimed = {}, minted = 0, work = 0, i, b, rows, j, f, r, why, keys = Object.create(null), used = Object.create(null), signed = false, cid = '', sg = '', inner, w, tok = Object.create(null), offs = Object.create(null);
    function ownerKey(wl) { var p = pets[wl]; return keys[p ? p.owner : wl]; }
    /* tokens, PAL-CHAIN-STANDARD sec. 10: holdings are the coin (bal) or a token (tok[sym].hold); a reserve is an open offer's remaining give amount, until it expires */
    function holdOf(sym, name) { return sym === 'COIN' ? (bal[name] || 0) : ((tok[sym] && tok[sym].hold[name]) || 0); }
    function moveOf(sym, name, d) { if (sym === 'COIN') bal[name] = (bal[name] || 0) + d; else tok[sym].hold[name] = (tok[sym].hold[name] || 0) + d; }
    function availOf(name, sym, at) { var k, o, r = 0; for (k in offs) { o = offs[k]; if (o.open && o.maker === name && o.give === sym && at <= o.expires) r += o.left; } return holdOf(sym, name) - r; }
    function tokenView() { var out = {}, t; for (t in tok) out[t] = { issuer: tok[t].issuer, cap: tok[t].cap, minted: tok[t].minted, hold: tok[t].hold }; return out; }
    function offerView() { var out = [], k, last = P.blocks.length - 1; for (k in offs) if (offs[k].open && last <= offs[k].expires) out.push({ id: k, maker: offs[k].maker, give: offs[k].give, left: offs[k].left, get: offs[k].get, getAmt: offs[k].getAmt, orig: offs[k].orig, expires: offs[k].expires }); return out; }
    function fail(at, w) { return { ok: false, error: w, at: at, height: i, balances: bal, messages: msgs, pets: pets, arenas: arenas, work: work, keys: keys, signed: signed }; }
    /* wallet options of one pet (rows WOPT): cap = most it may spend at once, reserve = coins it must keep, sale = 0 locks it from sale */
    function walletRule(name, amt) { var p = pets[name], o = p && p.opts; if (!o) return ''; if (o.cap > 0 && amt > o.cap) return 'cap: ' + name + ' may spend at most ' + o.cap + ' coins at a time'; if (o.reserve > 0 && (bal[name] || 0) - amt < o.reserve) return 'reserve: ' + name + ' must keep ' + o.reserve + ' coins'; return ''; }
    function spend(name, amt) { if ((bal[name] || 0) < amt) return 'not enough coins in ' + name; var wr = walletRule(name, amt); if (wr) return wr; bal[name] = (bal[name] || 0) - amt; bal._ranch = (bal._ranch || 0) + amt; return ''; }
    function week(p) { p.age++; if (p.age >= p.life) p.retired = true; }
    function spend2(name, amt) { if ((bal[name] || 0) < amt) return 'not enough coins in ' + name; var wr = walletRule(name, amt); if (wr) return wr; bal[name] -= amt; return ''; }
    function addStat(p, s, n) { p.stats[s] = Math.min(RANCH.statCap, p.stats[s] + n); }
    function active(o) { var k, n = 0; for (k in pets) if (pets[k].owner === o && !pets[k].frozen) n++; return n; }
    function cellFree(x, y, self) { var k, bl = RANCH.blocked; if (x < 0 || y < 0 || x >= RANCH.cols || y >= RANCH.rows) return false; for (k = 0; k < bl.length; k++) if (bl[k][0] === x && bl[k][1] === y) return false; for (k in pets) if (pets[k] !== self && !pets[k].frozen && pets[k].x === x && pets[k].y === y) return false; return true; }
    function place(p) { var i, x, y; for (i = 0; i < RANCH.cols * RANCH.rows; i++) { x = (p.g.sx + i) % RANCH.cols; y = (p.g.sy + Math.floor((p.g.sx + i) / RANCH.cols)) % RANCH.rows; if (cellFree(x, y, p)) { p.x = x; p.y = y; return; } } p.x = 0; p.y = 0; }
    /* ---- the ARENA: 1v1, 2v2 and free-for-all battles with pets or default entities (AI). Rows: ARENA|id|mode|owner|ts  JOIN|arena|pet|owner|ts  LEAVE|arena|pet|owner|ts  FILL|arena|owner|ts  FIGHT|arena|owner|ts.
     * Entry fees go into the arena's pot, the house keeps a rake, the rest is paid out by the result (deterministic: power - tired/2 + a roll from the pet's seed). A default entity that wins pays its share to the house pool. ---- */
    var curBlock = 0;
    /* hangFight: the word duel of arena `a`. The phrase is bank[hash(chain id | arena | hash of block joinBlock+wait)], so it did not exist when either pet joined; the words are the snapshots taken at JOIN. Returns [1,0] or [0,1] (the winner's index) or a refusal. */
    function hangFight(a, id) { var sel = a.joinBlock + WORD.wait, m0 = a.members[0], m1 = a.members[1], p0 = pets[m0.name], p1 = pets[m1.name], r, k, ph, wp, lp, g, who, w, q;
      if (curBlock <= sel) return 'the phrase is chosen from block ' + sel + ': fight in a later block';
      k = parseInt(sha256(P.blocks[0].hash + '|' + id + '|' + P.blocks[sel].hash).substr(0, 8), 16) % BANK.length; ph = BANK[k].split('|')[1];
      r = duel(ph, { name: p0.name, seed: p0.seed, snap: m0.snap }, { name: p1.name, seed: p1.seed, snap: m1.snap }, id); r.bank = BANK[k].split('|')[0];
      wp = r.winner === 0 ? p0 : p1; lp = r.winner === 0 ? p1 : p0; g = eloGain(wp.welo, lp.welo); wp.welo += g; lp.welo -= g; wp.wW++; lp.wL++; r.gain = g;
      for (who = 0; who < 2; who++) { q = who === 0 ? p0 : p1; for (w in r.hits[who]) if (q.words[w]) q.words[w] = Math.min(WORD.cap, q.words[w] + WORD.hit); }
      a.duel = r; return r.winner === 1 ? [0, 1] : [1, 0]; }
    function arenaRow(f) {
      var v = f[0], id = f[1], a, md, p, q, i, k, m, sc, ord, net, rake, wins, shares, why;
      if (v === 'ARENA') { if (f.length !== 5) return 'bad ARENA row'; if (!okId(id) || id.charAt(0) === '_') return 'bad arena name'; if (arenas[id]) return 'arena name already used'; if (!RANCH.arena.modes[f[2]]) return 'unknown mode'; if (!okId(f[3])) return 'bad owner';
        arenas[id] = { id: id, mode: f[2], owner: f[3], members: [], pot: 0, open: true, winners: [], scores: [] }; return ''; }
      a = arenas[id]; if (!a) return 'no such arena'; if (f.length !== RLEN[v]) return 'bad ' + v + ' row'; if (!a.open) return 'that arena is closed'; md = RANCH.arena.modes[a.mode];
      function inArena(pn) { for (var j = 0; j < a.members.length; j++) if (a.members[j].name === pn) return true; return false; }
      function owns() { var j, o = f[f.length - 2]; if (o === a.owner) return true; for (j = 0; j < a.members.length; j++) if (!a.members[j].ai && pets[a.members[j].name].owner === o) return true; return false; }
      if (v === 'JOIN') { p = pets[f[2]]; if (!p) return 'no such pet'; if (f[3] !== p.owner) return 'not the owner of ' + p.name; if (p.auction) return p.name + ' is up for auction'; if (p.frozen) return p.name + ' is frozen'; if (p.retired) return p.name + ' has retired'; if (p.fat >= RANCH.tiredMax) return p.name + ' is too tired';
        for (k in arenas) if (arenas[k].open) for (i = 0; i < arenas[k].members.length; i++) if (arenas[k].members[i].name === p.name) return p.name + ' is already in an arena';
        if (a.members.length >= md.max) return 'the arena is full'; why = spend2(p.name, RANCH.arena.entry); if (why) return why; a.pot += RANCH.arena.entry; a.members.push({ name: p.name, ai: false, snap: JSON.parse(JSON.stringify(p.words)) }); a.joinBlock = curBlock; return ''; }
      if (v === 'LEAVE') { p = pets[f[2]]; if (!p) return 'no such pet'; if (f[3] !== p.owner) return 'not the owner of ' + p.name; if (!inArena(p.name)) return p.name + ' is not in that arena'; for (i = 0; i < a.members.length; i++) if (a.members[i].name === p.name) a.members.splice(i, 1); a.pot -= RANCH.arena.entry; bal[p.name] = (bal[p.name] || 0) + RANCH.arena.entry; return ''; }
      if (v === 'FILL') { if (f[2] !== a.owner) return 'only the arena owner can fill it'; if (a.mode === 'hang') return 'a word duel needs two real pets'; var want = Math.max(md.min, 2); if (a.members.length >= want) return 'the arena is already full enough'; var n0 = 0; for (i = 0; i < a.members.length; i++) if (a.members[i].ai) n0++;
        while (a.members.length < want) { n0++; var an = 'ai-' + n0, h = sha256('ai|' + id + '|' + an); a.members.push({ name: an, ai: true, power: RANCH.arena.aiBase + parseInt(h.substr(0, 2), 16) % RANCH.arena.aiSpan }); } return ''; }
      /* FIGHT */ if (!owns()) return 'you are not in that arena'; var reals = 0; for (i = 0; i < a.members.length; i++) if (!a.members[i].ai) reals++; if (!reals) return 'no pets in the arena';
      if (a.mode === 'ffa' ? a.members.length < md.min : a.members.length !== md.max) return 'the arena needs ' + (a.mode === 'ffa' ? 'at least ' + md.min : md.max) + ' fighters';
      sc = []; if (a.mode === 'hang') { sc = hangFight(a, id); if (typeof sc === 'string') return sc; } else for (i = 0; i < a.members.length; i++) { m = a.members[i]; if (m.ai) sc.push(m.power + parseInt(sha256('ai|' + id + '|' + m.name + '|roll').substr(0, 2), 16) % RANCH.roll);
        else { q = pets[m.name]; sc.push(power(q) - Math.floor(q.fat / 2) + parseInt(sha256(q.seed + '|' + id + '|' + m.name + '|arena').substr(0, 2), 16) % RANCH.roll); } }
      rake = Math.floor(a.pot * RANCH.arena.rake / 100); net = a.pot - rake; bal._ranch = (bal._ranch || 0) + rake; shares = []; wins = [];
      if (a.mode === '1v1' || a.mode === 'hang') { k = sc[1] > sc[0] ? 1 : 0; wins = [k]; shares = [net]; }
      else if (a.mode === '2v2') { k = (sc[1] + sc[3]) > (sc[0] + sc[2]) ? 1 : 0; wins = [k, k + 2]; shares = [Math.floor(net / 2) + (net % 2), Math.floor(net / 2)]; }
      else { ord = []; for (i = 0; i < sc.length; i++) ord.push(i); ord.sort(function (x, y) { return sc[y] - sc[x] || x - y; }); wins = ord.slice(0, 3); var s1 = Math.floor(net * 50 / 100), s2 = Math.floor(net * 30 / 100), s3 = Math.floor(net * 20 / 100); shares = [s1 + (net - s1 - s2 - s3), s2, s3]; if (wins.length < 3) { shares = [net - (wins.length > 1 ? s2 : 0)]; if (wins.length > 1) shares = [net - s2, s2]; } }
      a.winners = []; for (i = 0; i < wins.length; i++) { m = a.members[wins[i]]; a.winners.push(m.name); if (m.ai) bal._ranch = (bal._ranch || 0) + shares[i]; else { bal[m.name] = (bal[m.name] || 0) + shares[i]; pets[m.name].arenaW++; } }
      for (i = 0; i < a.members.length; i++) { m = a.members[i]; if (!m.ai) { q = pets[m.name]; if (a.winners.indexOf(m.name) < 0) q.arenaL++; q.fat = Math.min(RANCH.tiredMax, q.fat + RANCH.compFat); week(q); } }
      a.scores = sc; a.pot = 0; a.open = false; return '';
    }
    /* ---- the AUCTION (owner 2026-11-30): a pet is sold to the highest bid after a number of BLOCKS (time is block height, so every replayer settles the same way).
     * AUCTION|id|pet|start|reserve|blocks|payee pet|owner|ts   BID|id|amount|bidding pet|owner|ts
     * A bid is taken from the bidding pet at once (escrow); the previous high bid goes back to its pet. When the block that ends the auction is verified the high bid is paid (the house keeps RANCH.auction.rake percent)
     * and the pet changes owner, or, below the reserve (or when the winner has no room), the bid is refunded and the pet stays. ---- */
    function auctionRow(f) {
      var v = f[0], A = RANCH.auction, id = f[1], a, p, q, n, k, pr, bd, cnt, hi;
      function whole(s, lo, hi2) { var x = +s; return /^[0-9]{1,9}$/.test(s) && x >= lo && x <= hi2; }
      if (v === 'AUCTION') { if (f.length !== 9) return 'bad AUCTION row'; if (!okId(id) || id.charAt(0) === '_') return 'bad auction name'; if (auctions[id]) return 'auction name already used';
        p = pets[f[2]]; if (!p) return 'no such pet'; if (p.owner !== f[7]) return 'not the owner of ' + p.name; if (p.retired) return p.name + ' has retired'; if (p.opts.sale === 0) return p.name + ' is locked from sale'; if (p.price > 0) return p.name + ' is on the market: take it off first'; if (p.auction) return p.name + ' is already up for auction';
        for (k in arenas) if (arenas[k].open) for (n = 0; n < arenas[k].members.length; n++) if (arenas[k].members[n].name === p.name) return p.name + ' is in an arena';
        if (!whole(f[3], 1, 1000000)) return 'bad start price'; if (!whole(f[4], 0, 1000000)) return 'bad reserve'; if (!whole(f[5], A.minBlocks, A.maxBlocks)) return 'blocks must be ' + A.minBlocks + ' to ' + A.maxBlocks; q = pets[f[6]]; if (!q || q.owner !== p.owner) return 'the payee must be one of your pets';
        auctions[id] = { id: id, pet: p.name, seller: p.owner, payee: q.name, start: +f[3], reserve: +f[4], opened: i, end: i + (+f[5]), open: true, hi: 0, hiPet: '', hiOwner: '', bids: 0, result: '' }; aorder.push(id); p.auction = id; return ''; }
      a = auctions[id]; if (!a) return 'no such auction'; if (f.length !== 6) return 'bad BID row'; if (!a.open) return 'that auction is over'; bd = pets[f[3]]; if (!bd) return 'no such bidding pet'; if (bd.owner !== f[4]) return 'not the owner of ' + bd.name;
      if (f[4] === a.seller) return 'you cannot bid on your own pet'; if (!whole(f[2], 1, 1000000000)) return 'bad bid'; pr = +f[2]; if (pr < a.start) return 'the bid is under the start price ' + a.start; if (a.hi && pr <= a.hi) return 'the bid must beat ' + a.hi;
      cnt = 0; for (k in pets) if (pets[k].owner === f[4]) cnt++; if (cnt >= RANCH.maxPets) return 'too many pets for ' + f[4];
      hi = (a.hiPet === bd.name ? a.hi : 0); if ((bal[bd.name] || 0) + hi < pr) return 'not enough coins in ' + bd.name; if (walletRule(bd.name, pr - hi)) return walletRule(bd.name, pr - hi);
      if (a.hiPet) bal[a.hiPet] = (bal[a.hiPet] || 0) + a.hi; bal[bd.name] -= pr; a.hi = pr; a.hiPet = bd.name; a.hiOwner = f[4]; a.bids++; return ''; }
    function settleAuctions(h) {
      var n, a, p, rake, cnt, k;
      for (n = 0; n < aorder.length; n++) { a = auctions[aorder[n]]; if (!a.open || a.end > h) continue; a.open = false; p = pets[a.pet]; p.auction = '';
        if (!a.hiPet) { a.result = 'no bids'; continue; }
        cnt = 0; for (k in pets) if (pets[k].owner === a.hiOwner) cnt++;
        if (a.hi < a.reserve) { bal[a.hiPet] = (bal[a.hiPet] || 0) + a.hi; a.result = 'reserve not met'; continue; }
        if (cnt >= RANCH.maxPets) { bal[a.hiPet] = (bal[a.hiPet] || 0) + a.hi; a.result = 'winner has no room'; continue; }
        rake = Math.floor(a.hi * RANCH.auction.rake / 100); bal._ranch = (bal._ranch || 0) + rake; bal[a.payee] = (bal[a.payee] || 0) + a.hi - rake;
        p.owner = a.hiOwner; p.price = 0; p.payee = ''; if (!p.frozen && active(a.hiOwner) > RANCH.maxActive) p.frozen = true; a.result = 'sold to ' + a.hiOwner; } }
    /* one ranch row: returns '' when allowed (and applied) else the reason. f = fields of the row. Row shapes (owner is always the second-last field, ts the last):
     *   PET|name|seed words|owner|ts            FEED|pet|food|owner|ts     TRAIN|pet|drill|owner|ts     REST|pet|owner|ts      COMPETE|pet|rank|owner|ts   UPGRADE|pet|facility|owner|ts
     *   FREEZE|pet|owner|ts  THAW|pet|owner|ts  TRANSFER|pet|newowner|owner|ts
     *   LIST|pet|price|payee pet|owner|ts       UNLIST|pet|owner|ts        BUY|pet|payer pet|buyer owner|ts  (the payer pays the price to the payee, the pet changes owner)
     *   BUYITEM|pet|item|owner|ts   USEITEM|pet|item|owner|ts   GIVEITEM|pet|item|to pet|owner|ts      CHALLENGE|pet|other pet|owner|ts */
    function ranch(f) {
      if (f[0] === 'AUCTION' || f[0] === 'BID') return auctionRow(f);
      if (f[0] === 'ARENA' || f[0] === 'JOIN' || f[0] === 'LEAVE' || f[0] === 'FIGHT' || f[0] === 'FILL') return arenaRow(f);
      var v = f[0], p, g, nm = f[1], len = RLEN[v], d, e, why, cost, sc, rv, prize, q, k, cnt;
      if (v === 'PET') {
        if (f.length !== 5) return 'bad PET row'; if (!okId(nm) || nm.charAt(0) === '_') return 'bad pet name'; if (pets[nm] || keys[nm]) return 'name already used';
        if (!f[2] || f[2].length > 40) return 'bad seed words'; if (!okId(f[3])) return 'bad owner';
        cnt = 0; for (k in pets) if (pets[k].owner === f[3]) cnt++; if (cnt >= RANCH.maxPets) return 'too many pets for ' + f[3]; if (active(f[3]) >= RANCH.maxActive) return 'six pets are already out: freeze one first';
        g = genes(f[2], nm); pets[nm] = { name: nm, owner: f[3], seed: f[2], species: g.species, g: g, stats: JSON.parse(JSON.stringify(g.stats)), age: 0, life: g.life, fat: 0, frozen: false, retired: false, fac: { gym: 0, barn: 0 }, wins: 0, cups: 0, best: -1, items: {}, buffT: 0, buffF: 0, price: 0, payee: '', pvpW: 0, pvpL: 0, arenaW: 0, arenaL: 0, words: {}, welo: WORD.start, wW: 0, wL: 0, opts: { cap: 0, reserve: 0, sale: 1 }, x: 0, y: 0 }; place(pets[nm]); return '';
      }
      p = pets[nm]; if (!p) return 'no such pet'; if (f.length !== len) return 'bad ' + v + ' row';
      if (p.auction && (v === 'TRANSFER' || v === 'LIST' || v === 'BUY')) return nm + ' is up for auction';
      if (v === 'BUY') { q = pets[f[2]]; if (!(p.price > 0)) return nm + ' is not for sale'; if (!q) return 'no such paying pet'; if (q.owner !== f[3]) return 'the paying pet is not yours'; if (p.owner === f[3]) return 'you already own ' + nm; if (!p.frozen && active(f[3]) >= RANCH.maxActive) return 'six pets are already out: freeze one first';
        if ((bal[f[2]] || 0) < p.price) return 'not enough coins in ' + f[2]; if (walletRule(f[2], p.price)) return walletRule(f[2], p.price); bal[f[2]] -= p.price; bal[p.payee] = (bal[p.payee] || 0) + p.price; p.owner = f[3]; p.price = 0; p.payee = ''; return ''; }
      if (f[len - 2] !== p.owner) return 'not the owner of ' + nm;
      if (v === 'TEACH') { var tw = f[2]; if (!/^[a-z]{2,12}$/.test(tw)) return 'a word is 2 to 12 letters, a to z'; if (p.words[tw]) return nm + ' already knows ' + tw; if (Object.keys(p.words).length >= WORD.maxWords) return nm + ' already knows enough words'; if (p.frozen || p.retired) return nm + ' cannot learn now';
        why = spend(nm, WORD.teachCost); if (why) return why; p.words[tw] = WORD.base; return ''; }
      if (v === 'THAW') { if (!p.frozen) return 'not frozen'; if (active(p.owner) >= RANCH.maxActive) return 'six pets are already out: freeze one first'; p.frozen = false; if (!cellFree(p.x, p.y, p)) place(p); return ''; }
      if (v === 'FREEZE') { if (p.frozen) return 'already frozen'; p.frozen = true; return ''; }
      if (v === 'TRANSFER') { if (!okId(f[2])) return 'bad new owner'; if (!p.frozen && active(f[2]) >= RANCH.maxActive) return f[2] + ' already has six pets out'; p.owner = f[2]; p.price = 0; p.payee = ''; return ''; }
      if (v === 'WOPT') { var wn = f[2], wv = f[3]; if (wn !== 'cap' && wn !== 'reserve' && wn !== 'sale') return 'unknown option'; if (!/^[0-9]{1,6}$/.test(wv)) return 'bad option value'; var nv = +wv; if (nv > 100000 || (wn === 'sale' && nv > 1)) return 'bad option value'; p.opts[wn] = nv; if (wn === 'sale' && nv === 0) { p.price = 0; p.payee = ''; } return ''; }
      if (v === 'LIST') { if (p.opts.sale === 0) return nm + ' is locked from sale'; var pr = +f[2]; if (!(pr > 0) || Math.floor(pr) !== pr || pr > 1000000) return 'bad price'; q = pets[f[3]]; if (!q || q.owner !== p.owner) return 'the payee must be one of your pets'; p.price = pr; p.payee = f[3]; return ''; }
      if (v === 'UNLIST') { if (!(p.price > 0)) return 'not listed'; p.price = 0; p.payee = ''; return ''; }
      if (v === 'GIVEITEM') { q = pets[f[3]]; if (!q) return 'no such pet to give to'; if (!RANCH.items[f[2]]) return 'unknown item'; if (!(p.items[f[2]] > 0)) return nm + ' has no ' + f[2]; p.items[f[2]]--; q.items[f[2]] = (q.items[f[2]] || 0) + 1; return ''; }
      if (p.frozen) return nm + ' is frozen'; if (p.retired) return nm + ' has retired';
      if (v === 'MOVE') { var mx = +f[2], my = +f[3]; if (Math.floor(mx) !== mx || Math.floor(my) !== my) return 'bad cell'; if (!cellFree(mx, my, p)) return 'that cell is not free'; p.x = mx; p.y = my; return ''; }
      if (v === 'FEED') { d = RANCH.foods[f[2]]; if (!d) return 'unknown food'; why = spend(nm, d.cost); if (why) return why; p.fat = Math.max(0, p.fat - d.fat); if (d.stat) addStat(p, d.stat, d.n); week(p); return ''; }
      if (v === 'REST') { p.fat = Math.max(0, p.fat - RANCH.restFat - p.fac.barn * RANCH.barnRest); week(p); return ''; }
      if (v === 'TRAIN') { d = RANCH.drills[f[2]]; if (!d) return 'unknown drill'; if (p.fat >= RANCH.tiredMax) return nm + ' is too tired'; why = spend(nm, d.cost); if (why) return why;
        var gain = p.fat >= RANCH.tiredHalf ? Math.floor(d.gain / 2) : d.gain + p.fac.gym + (p.buffT ? RANCH.items.dumbbell.n : 0); p.buffT = 0; addStat(p, d.stat, gain); p.fat = Math.min(RANCH.tiredMax, p.fat + d.fat); week(p); return ''; }
      if (v === 'UPGRADE') { var fcl = RANCH.facilities[f[2]]; if (!fcl) return 'unknown facility'; if (p.fac[f[2]] >= fcl.max) return 'already at the top level'; cost = fcl.base * (p.fac[f[2]] + 1); why = spend(nm, cost); if (why) return why; p.fac[f[2]]++; return ''; }
      if (v === 'BUYITEM') { d = RANCH.items[f[2]]; if (!d) return 'unknown item'; why = spend(nm, d.cost); if (why) return why; p.items[f[2]] = (p.items[f[2]] || 0) + 1; return ''; }
      if (v === 'USEITEM') { d = RANCH.items[f[2]]; if (!d) return 'unknown item'; if (!(p.items[f[2]] > 0)) return nm + ' has no ' + f[2]; p.items[f[2]]--; if (f[2] === 'dumbbell') p.buffT = 1; else if (f[2] === 'charm') p.buffF = 1; else if (f[2] === 'elixir') p.fat = 0; return ''; }
      if (v === 'COMPETE') { var ri = RANCH.ranks.indexOf(f[2]); if (ri < 0) return 'unknown rank'; e = RANCH.rank[f[2]]; if (p.fat >= RANCH.tiredMax) return nm + ' is too tired'; if (p.best < ri - 1) return nm + ' must beat rank ' + RANCH.ranks[ri - 1] + ' first'; why = spend(nm, e.entry); if (why) return why;
        rv = parseInt(sha256(p.seed + '|' + nm + '|' + f[2] + '|' + p.age).substr(0, 2), 16) % RANCH.roll; sc = power(p) - Math.floor(p.fat / 2) + rv + (p.buffF ? RANCH.items.charm.n : 0); p.buffF = 0; p.cups++;
        if (sc >= e.rival) { prize = Math.min(e.prize, bal._ranch || 0); bal._ranch -= prize; bal[nm] = (bal[nm] || 0) + prize; p.wins++; if (ri > p.best) p.best = ri; }
        p.fat = Math.min(RANCH.tiredMax, p.fat + RANCH.compFat); week(p); return ''; }
      if (v === 'CHALLENGE') { q = pets[f[2]]; if (!q) return 'no such opponent'; if (q === p) return 'a pet cannot challenge itself'; if (q.frozen || q.retired) return f[2] + ' cannot fight now'; if (p.fat >= RANCH.tiredMax) return nm + ' is too tired';
        var ra = parseInt(sha256(p.seed + '|' + nm + '|' + f[2] + '|' + p.age).substr(0, 2), 16) % RANCH.roll, rb = parseInt(sha256(q.seed + '|' + f[2] + '|' + nm + '|' + q.age).substr(0, 2), 16) % RANCH.roll;
        if (power(p) - Math.floor(p.fat / 2) + ra >= power(q) - Math.floor(q.fat / 2) + rb) { p.pvpW++; q.pvpL++; } else { p.pvpL++; q.pvpW++; } p.fat = Math.min(RANCH.tiredMax, p.fat + RANCH.compFat); week(p); return ''; }
      return 'unknown row';
    }
    if (P.error) return { ok: false, error: P.error, at: 0, height: 0, balances: bal, messages: msgs, pets: pets, work: 0 };
    signed = policyOf(P); cid = signed ? P.blocks[0].hash : '';
    for (i = 0; i < P.blocks.length; i++) { b = P.blocks[i]; curBlock = i;
      if (b.index !== i) return fail(i, 'index ' + b.index + ' expected ' + i);
      if (b.prev !== (i === 0 ? ZERO : P.blocks[i - 1].hash)) return fail(i, 'prev_hash does not match the tip');
      if (sha256(i + '|' + b.prev + '|' + b.nonce + '|' + b.txl) !== b.hash) return fail(i, 'hash does not recompute');
      if (!meets(b.hash, c.zeros)) return fail(i, 'difficulty not met');
      rows = splitRows(b.txl);
      for (j = 0; j < rows.length; j++) { f = rows[j].split('|'); sg = '';
        if (f[0] === 'SIGNING') { if (i !== 0 || j !== 0 || !SIGNROW.test(rows[j])) return fail(i, 'SIGNING is only the first row of block 0, as SIGNING|1|<world salt>'); continue; }
        if (signed && i === 0) return fail(i, 'block 0 of a signed chain holds only the SIGNING row');
        if (!signed && (f[0] === 'SIGNED' || f[0] === 'KEY')) return fail(i, 'signing is not enabled on this chain');
        if (signed) {
          if (f[0] !== 'SIGNED') return fail(i, 'unsigned row on a signed chain');
          if (f.length < 6 || !/^[0-9]{1,16}$/.test(f[2])) return fail(i, 'bad SIGNED row');
          sg = f[1]; if (used[sg + ':' + f[2]]) return fail(i, 'nonce already used');
          inner = f.slice(4).join('|'); if (!sigOk(sg, f[3], cid, inner, f[2])) return fail(i, 'bad signature');
          used[sg + ':' + f[2]] = 1; f = inner.split('|');
          if (f[0] === 'SIGNED' || f[0] === 'SIGNING') return fail(i, 'a signed row cannot wrap ' + f[0]); }
        if (!isVerb(f[0])) return fail(i, 'unknown row ' + f[0]);
        if (signed && f[0] !== 'KEY') { w = (f[0] === 'TX' || f[0] === 'MSG' || f[0] === 'FAUCET' || f[0] === 'CLAIM') ? f[1] : (f[0] === 'TOKEN' || f[0] === 'XFER' || f[0] === 'OFFER' || f[0] === 'ACCEPT' || f[0] === 'CANCEL') ? f[2] : (f[0] === 'MINT') ? (tok[f[1]] ? tok[f[1]].issuer : '') : f[f.length - 2]; if (!w || ownerKey(w) !== sg) return fail(i, 'the signer does not hold ' + w); }
        if (f[0] === 'KEY') { if (f.length !== 4) return fail(i, 'bad KEY row'); if (!okId(f[1]) || f[1].charAt(0) === '_') return fail(i, 'bad name'); if (f[2] !== sg) return fail(i, 'a KEY row must be signed by the key it binds'); if (keys[f[1]] || pets[f[1]]) return fail(i, 'name already taken'); keys[f[1]] = sg; }
        else if (f[0] === 'TX') { var amt = +f[3]; if (!(amt > 0) || Math.floor(amt) !== amt) return fail(i, 'bad amount'); if (availOf(f[1], 'COIN', i) < amt) return fail(i, 'insufficient balance for ' + f[1]); bal[f[1]] -= amt; bal[f[2]] = (bal[f[2]] || 0) + amt; }
        else if (f[0] === 'CLAIM') { var ct = f[2]; if (f.length !== 4) return fail(i, 'bad CLAIM row'); if (!okId(f[1]) || f[1].charAt(0) === '_') return fail(i, 'bad wallet'); if (!/^[0-9]{1,12}$/.test(ct) || !/^[0-9]{1,12}$/.test(f[3])) return fail(i, 'bad CLAIM row');
          if (!meets(sha256('claim|' + f[1] + '|' + ct + '|' + f[3]), c.claimZeros)) return fail(i, 'claim proof of work not met'); var ck = signed ? sg : f[1]; if (claimed[ck] !== undefined && +ct - claimed[ck] < c.faucetGap) return fail(i, 'claim cooldown'); claimed[ck] = +ct; bal[f[1]] = (bal[f[1]] || 0) + c.claim; }
        else if (f[0] === 'FAUCET') { if (signed && i >= c.faucetEnd) return fail(i, 'the faucet is closed: use CLAIM'); var fa = +f[2], ft = +f[3]; if (!(fa > 0) || fa > c.faucetMax) return fail(i, 'faucet amount over the cap'); if (last[f[1]] !== undefined && ft - last[f[1]] < c.faucetGap) return fail(i, 'faucet cooldown'); last[f[1]] = ft; bal[f[1]] = (bal[f[1]] || 0) + fa; }
        else if (f[0] === 'MSG') { if (f.length !== 5) return fail(i, 'bad MSG row'); msgs.push({ block: i, from: f[1], channel: f[2], text: f[3], ts: +f[4] }); }
        else if (f[0] === 'TOKEN') { if (!signed) return fail(i, 'token rows need a signed chain'); if (f.length !== 5 || !/^[A-Z]{3,8}$/.test(f[1]) || f[1] === 'COIN' || !okId(f[2]) || !/^[0-9]{1,15}$/.test(f[3]) || +f[3] <= 0) return fail(i, 'bad TOKEN row'); if (tok[f[1]]) return fail(i, 'token ' + f[1] + ' already exists'); tok[f[1]] = { issuer: f[2], cap: +f[3], minted: 0, hold: Object.create(null) }; }
        else if (f[0] === 'MINT') { if (!signed) return fail(i, 'token rows need a signed chain'); var mt = tok[f[1]], ma = +f[3]; if (f.length !== 6 || !mt || !okId(f[2]) || !(ma > 0) || Math.floor(ma) !== ma) return fail(i, 'bad MINT row'); if (mt.minted + ma > mt.cap) return fail(i, 'over the cap of ' + f[1]); mt.minted += ma; moveOf(f[1], f[2], ma); }
        else if (f[0] === 'XFER') { if (!signed) return fail(i, 'token rows need a signed chain'); var xa = +f[4]; if (f.length !== 7 || !tok[f[1]] || !okId(f[3]) || !(xa > 0) || Math.floor(xa) !== xa) return fail(i, 'bad XFER row'); if (availOf(f[2], f[1], i) < xa) return fail(i, 'insufficient ' + f[1] + ' for ' + f[2]); moveOf(f[1], f[2], -xa); moveOf(f[1], f[3], xa); }
        else if (f[0] === 'OFFER') { if (!signed) return fail(i, 'token rows need a signed chain'); var og = +f[4], ot = +f[6]; if (f.length !== 8 || !okId(f[1]) || offs[f[1]]) return fail(i, 'bad OFFER row or id taken'); if (!(og > 0) || Math.floor(og) !== og || !(ot > 0) || Math.floor(ot) !== ot) return fail(i, 'bad OFFER amount'); if (f[3] === f[5] || !(f[3] === 'COIN' || tok[f[3]]) || !(f[5] === 'COIN' || tok[f[5]])) return fail(i, 'bad OFFER tokens'); if (availOf(f[2], f[3], i) < og) return fail(i, f[2] + ' does not hold ' + og + ' ' + f[3] + ' free to offer'); offs[f[1]] = { maker: f[2], give: f[3], orig: og, left: og, get: f[5], getAmt: ot, expires: i + c.offerTTL, open: true }; }
        else if (f[0] === 'ACCEPT') { if (!signed) return fail(i, 'token rows need a signed chain'); var fo = offs[f[1]], fa = +f[3]; if (f.length !== 6 || !fo || !fo.open) return fail(i, 'no open offer ' + f[1]); if (i > fo.expires) return fail(i, 'offer ' + f[1] + ' has expired'); if (!(fa > 0) || Math.floor(fa) !== fa || fa > fo.left) return fail(i, 'bad fill amount'); if (f[2] === fo.maker) return fail(i, 'you cannot fill your own offer'); var num = fa * fo.getAmt; if (num % fo.orig !== 0) return fail(i, 'fill does not divide evenly'); var cost = num / fo.orig; if (availOf(f[2], fo.get, i) < cost) return fail(i, f[2] + ' lacks ' + cost + ' ' + fo.get); moveOf(fo.get, f[2], -cost); moveOf(fo.get, fo.maker, cost); moveOf(fo.give, fo.maker, -fa); moveOf(fo.give, f[2], fa); fo.left -= fa; if (fo.left === 0) fo.open = false; }
        else if (f[0] === 'CANCEL') { if (!signed) return fail(i, 'token rows need a signed chain'); var co = offs[f[1]]; if (f.length !== 4 || !co || !co.open || co.maker !== f[2]) return fail(i, 'no open offer of yours with id ' + f[1]); co.open = false; }
        else { why = ranch(f); if (why) return fail(i, why); } }
      settleAuctions(i);
      r = reward(i, c); if (minted + r > c.supply) r = c.supply - minted; minted += r; bal[b.miner] = (bal[b.miner] || 0) + r; work += Math.pow(16, c.zeros); }
    return { ok: true, height: P.blocks.length, work: work, keys: keys, signed: signed, chain: cid, balances: bal, tokens: tokenView(), offers: offerView(), messages: msgs, pets: pets, arenas: arenas, auctions: auctions, tip: P.blocks.length ? P.blocks[P.blocks.length - 1].hash : ZERO }; }
  /* claimPow(wallet, ts): the nonce that makes a CLAIM row cost a little real work (about 65000 hashes, a second in a browser) so scripted claiming is not free */
  function claimPow(w, ts) { var n = 0; while (!meets(sha256('claim|' + w + '|' + ts + '|' + n), DEF.claimZeros)) n++; return n; }
  function lineOf(b) { return 'BLOCK|' + b.index + '|' + b.prev + '|' + b.nonce + '|' + b.hash + '|' + b.ts + '|' + b.miner + '|' + b.txl; }
  /* mine(text, miner, rows, ts, cfg, maxTries) -> { ok, line, tries } : rows are strings ; ts is passed in so tests are deterministic. */
  function mine(text, miner, rows, ts, cfg, maxTries) { var c = cfgOf(cfg), P = parse(text), n = P.blocks ? P.blocks.length : 0, prev = n ? P.blocks[n - 1].hash : ZERO, txl = rows.join(';'), nonce = 0, h;
    maxTries = maxTries || 5000000; for (; nonce < maxTries; nonce++) { h = sha256(n + '|' + prev + '|' + nonce + '|' + txl); if (meets(h, c.zeros)) return { ok: true, tries: nonce + 1, line: lineOf({ index: n, prev: prev, nonce: nonce, hash: h, ts: ts, miner: miner, txl: txl }) }; }
    return { ok: false, tries: nonce }; }
  /* merge(a, b, cfg): the fork rule. Returns { ok, text, winner:'a'|'b', reason }. A copy that fails verify never wins; both bad -> ok false. */
  function merge(a, b, cfg) { var va = verify(a, cfg), vb = verify(b, cfg);
    if (!va.ok && !vb.ok) return { ok: false, reason: 'neither copy verifies' };
    if (!vb.ok) return { ok: true, text: a, winner: 'a', reason: 'b rejected: ' + vb.error };
    if (!va.ok) return { ok: true, text: b, winner: 'b', reason: 'a rejected: ' + va.error };
    var Pa = parse(a), Pb = parse(b), sa = policyOf(Pa), sb = policyOf(Pb), na = Pa.blocks && Pa.blocks.length, nb = Pb.blocks && Pb.blocks.length;
    if (na && sa) { if (!sb) return { ok: true, text: a, winner: 'a', reason: 'b rejected: an unsigned chain can never replace a signed one' }; if (nb && Pb.blocks[0].hash !== Pa.blocks[0].hash) return { ok: true, text: a, winner: 'a', reason: 'b rejected: a different world (other block 0)' }; }
    else if (na && sb) return { ok: true, text: b, winner: 'b', reason: 'a signed chain replaces an unsigned save (keep the old text yourself)' };
    return vb.work > va.work ? { ok: true, text: b, winner: 'b', reason: 'more work' } : { ok: true, text: a, winner: 'a', reason: va.work === vb.work ? 'tie keeps a' : 'more work' }; }
  /* applyRows(text, miner, rows, ts, cfg): the STEWARD rule. Each submitted row is tried ALONE on top of the chain (one bad row never blocks the others); accepted rows are mined into ONE block. */
  function applyRows(text, miner, rows, ts, cfg) {
    var good = [], bad = [], i, cur = text, m, v;
    for (i = 0; i < rows.length; i++) { var r = String(rows[i]).replace(/[\r\n]+/g, ' ').trim();
      if (!isVerb(r.split('|')[0]) || r.length > 700 || r.indexOf(';') >= 0) { bad.push({ row: r, why: 'not an allowed row' }); continue; }
      m = mine(cur, miner, good.concat([r]), ts, cfg, 4000000); if (!m.ok) { bad.push({ row: r, why: 'mining gave up' }); continue; }
      v = verify(cur + m.line + '\n', cfg); if (!v.ok) { bad.push({ row: r, why: v.error }); continue; } good.push(r); }
    if (!good.length) return { text: text, accepted: [], rejected: bad, mined: false };
    m = mine(text, miner, good, ts, cfg, 4000000); return { text: text + m.line + '\n', accepted: good, rejected: bad, mined: true }; }
  function messages(text, channel, cfg) { var v = verify(text, cfg), o = [], i; if (!v.ok) return o; for (i = 0; i < v.messages.length; i++) if (!channel || v.messages[i].channel === channel) o.push(v.messages[i]); return o; }
  function rowList(t) { var P = parse(t), o = [], i, r, k; if (!P.blocks) return o; for (i = 0; i < P.blocks.length; i++) { r = splitRows(P.blocks[i].txl); for (k = 0; k < r.length; k++) o.push(r[k]); } return o; }
  function chainId(t) { var P = parse(t); return P.blocks && P.blocks.length ? P.blocks[0].hash : ''; }
  function isSigned(t) { return policyOf(parse(t)); }
  function newKey() { var k = NACL().sign.keyPair(); return { pub: b2hex(k.publicKey), sec: b2hex(k.secretKey) }; }
  function signRow(secHex, cid, inner, nonce) { var N = NACL(), sec = hex2b(secHex), pub = secHex.slice(64); nonce = String(nonce); return 'SIGNED|' + pub + '|' + nonce + '|' + b2hex(N.sign.detached(sigMsg(cid, inner, nonce), new Uint8Array(sec))) + '|' + inner; }
  root.TearChain = { rowList: rowList, chainId: chainId, isSigned: isSigned, newKey: newKey, signRow: signRow, claimPow: claimPow, canon: canon, RLEN: RLEN, sha256: sha256, verify: verify, mine: mine, merge: merge, applyRows: applyRows, messages: messages, reward: reward, cleanText: cleanText, genes: genes, power: power, duel: duel, WORD: WORD, BANK: BANK, eloGain: eloGain, okId: okId, RANCH: RANCH, VERBS: VERBS, ZERO: ZERO, DEF: DEF };
})(typeof window !== 'undefined' ? window : (typeof self !== 'undefined' ? self : this));
