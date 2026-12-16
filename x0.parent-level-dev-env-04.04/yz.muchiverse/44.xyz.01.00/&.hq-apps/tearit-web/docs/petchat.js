/* petchat.js (2026-12-08, D230): the Talk card of a pet. PURE: reply(state, petName, text) reads the verified chain state and returns what the pet says; it never changes a number and never calls a model (Tier 0 of 16.game/TEAR-IT-RANCH-PET-CHAT-DESIGN-2026-12-08.md).
 * The conversation itself is kept in this browser only (key tearit_petchat_<pet>), never on the chain. What the pet LEARNS is a TEACH row, which the page appends only when the player presses the Teach button.
 * Public facts about a pet (the owner's list, section 6): species, the voice, how many words it knows, its top words, its word Elo and record. Private: this thread. */
var PetChat = (function () {
  var VOICES = ['bold', 'steady', 'careful'];
  function voice(p) { return parseInt(TearChain.sha256(p.seed + '|' + p.name + '|voice').substr(0, 2), 16) % 3; }
  function top(p, n) { var k = Object.keys(p.words || {}); k.sort(function (a, b) { return p.words[b] - p.words[a] || (a < b ? -1 : 1); }); return k.slice(0, n); }
  function pub(p) { return { species: p.species, voice: VOICES[voice(p)], known: Object.keys(p.words || {}).length, top: top(p, 3), welo: p.welo, record: p.wW + '-' + p.wL }; }
  /* three voices, each a few lines; the line is picked by a hash of the pet, the text and its age, so the same state and text give the same reply */
  var T = {
    bold: { hello: ['Hey! Ready to play. I know {n} {s}!', 'Let us go! Teach me something big.'], know: ['I know {w}! Weight {x}. Ask me in the arena!'], teach: ['Yes! Teach me "{w}" and I will use it right away.'], tired: ['I could go all day... well, almost. Tired {f} of 100.'], none: ['I have no words yet. Say teach and a word, and I will remember it.'] },
    steady: { hello: ['Hello. I know {n} {s} so far.', 'Good to see you. We can practise a word.'], know: ['"{w}" is one of mine, weight {x}.'], teach: ['I can learn "{w}". It costs {c} coins.'], tired: ['I am fairly rested. Tired {f} of 100.'], none: ['I do not know any words yet. Teach me one: teach and the word.'] },
    careful: { hello: ['Hello. I know {n} {s}. I would like to learn slowly.', 'I am listening.'], know: ['I remember "{w}" (weight {x}). I will wait for the right moment to use it.'], teach: ['I can try "{w}", if you are sure. It costs {c} coins.'], tired: ['Tired {f} of 100. I will say when I need rest. I will say when I need rest.'], none: ['No words yet. One word at a time: teach and the word.'] }
  };
  function pick(a, seed) { return a[parseInt(TearChain.sha256(seed).substr(0, 4), 16) % a.length]; }
  function fill(s, o) { return s.replace(/\{(\w)\}/g, function (m, k) { return o[k] === undefined ? m : o[k]; }); }
  /* reply(s, name, text) -> { say: string, teach: word|'' } ; teach is only a PROPOSAL (the page shows a button), the chain changes only when the player confirms */
  function reply(s, name, text) {
    var p = s && s.pets && s.pets[name], t, m, w, o, v, sd;
    if (!p) return { say: '(no such pet)', teach: '' };
    if (p.frozen) return { say: '...zzz (frozen: thaw me first)', teach: '' };
    t = String(text || '').toLowerCase().replace(/[^a-z ]/g, ' ').replace(/^ +| +$/g, ''); v = T[VOICES[voice(p)]]; sd = p.seed + '|' + name + '|' + t + '|' + p.age;
    o = { n: Object.keys(p.words || {}).length, s: Object.keys(p.words || {}).length === 1 ? 'word' : 'words', f: p.fat, c: TearChain.WORD.teachCost };
    m = /^(teach|learn)( me)? ([a-z]{2,12})$/.exec(t) || /^this is (a |an |the )?([a-z]{2,12})$/.exec(t);
    if (m) { w = m[m.length - 1]; if (p.words && p.words[w]) { o.w = w; o.x = p.words[w]; return { say: fill(pick(v.know, sd), o), teach: '' }; } o.w = w; return { say: fill(pick(v.teach, sd), o), teach: w }; }
    if (/words|know|learn/.test(t)) { if (!o.n) return { say: pick(v.none, sd), teach: '' }; return { say: 'I know: ' + top(p, 5).map(function (k) { return k + ' (' + p.words[k] + ')'; }).join(', ') + (o.n > 5 ? ' and ' + (o.n - 5) + ' more.' : '.'), teach: '' }; }
    w = t.split(' ').filter(function (x) { return p.words && p.words[x]; })[0];
    if (w) { o.w = w; o.x = p.words[w]; return { say: fill(pick(v.know, sd), o), teach: '' }; }
    if (/tired|rest|how are/.test(t)) return { say: fill(pick(v.tired, sd), o), teach: '' };
    return { say: fill(pick(v.hello, sd), o), teach: '' };
  }
  return { reply: reply, pub: pub, voice: voice, VOICES: VOICES };
})();
