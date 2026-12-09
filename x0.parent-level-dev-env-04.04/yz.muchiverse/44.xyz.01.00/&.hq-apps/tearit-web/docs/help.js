/* tearit-web help.js (2026-11-30): renders the RULES section of help.html FROM THE GAME'S OWN DATA (TearChain.RANCH and TearChain.DEF), so the help page cannot disagree with the rules.
 * Pure ES5; loads in the page and in node (harness case web_help). rules(R, D) returns an HTML string; every number comes from R or D. */
var TearHelp = (function () {
  function esc(s) { return String(s).replace(/[&<>"]/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]; }); }
  function table(head, rows) { var h = '<table class="rt"><tr>', i, j; for (i = 0; i < head.length; i++) h += '<th>' + esc(head[i]) + '</th>'; h += '</tr>'; for (i = 0; i < rows.length; i++) { h += '<tr>'; for (j = 0; j < rows[i].length; j++) h += '<td>' + esc(rows[i][j]) + '</td>'; h += '</tr>'; } return h + '</table>'; }
  function keys(o) { var k, a = []; for (k in o) a.push(k); return a; }
  function hours(s) { return s % 3600 === 0 ? (s / 3600) + (s === 3600 ? ' hour' : ' hours') : s + ' seconds'; }
  function rules(R, D) {
    var h = '', k, rows;
    h += '<h3>Pets, weeks and tiredness</h3><ul>' +
      '<li>A pet hatches from your words: the same words and name always hatch the same pet. There are ' + R.species.length + ' elements (' + esc(R.species.join(', ')) + ') and ' + R.stats.length + ' stats (' + esc(R.stats.join(', ')) + '). A new pet starts with each stat between 10 and 30 and lives 120 to 180 weeks. A stat never goes above ' + R.statCap + '.</li>' +
      '<li><b>Every Feed, Train, Rest, ranked fight and pet challenge is one week.</b> When a pet reaches its lifespan it retires.</li>' +
      '<li><b>Tiredness</b> runs from 0 to ' + R.tiredMax + '. From ' + R.tiredHalf + ' up, training gains are halved. At ' + R.tiredMax + ' the pet cannot train or fight until it rests or eats. Rest lowers tiredness by ' + R.restFat + ' (plus ' + R.barnRest + ' per barn level) and is free.</li></ul>';
    rows = []; for (k in R.foods) rows.push([k, R.foods[k].cost + ' coins', '-' + R.foods[k].fat, R.foods[k].stat ? '+' + R.foods[k].n + ' ' + R.foods[k].stat : 'none']);
    h += '<h3>Food (paid by the pet)</h3>' + table(['food', 'cost', 'tiredness', 'stat'], rows);
    rows = []; for (k in R.drills) rows.push([k, R.drills[k].stat, R.drills[k].cost + ' coins', '+' + R.drills[k].gain, '+' + R.drills[k].fat]);
    h += '<h3>Training drills</h3>' + table(['drill', 'trains', 'cost', 'gain', 'tiredness'], rows) + '<p class="dim">The gain also grows by 1 per gym level and by ' + R.items.dumbbell.n + ' with a dumbbell (next drill only).</p>';
    rows = []; for (var i = 0; i < R.ranks.length; i++) { k = R.ranks[i]; rows.push([k, R.rank[k].entry + ' coins', R.rank[k].prize + ' coins', String(R.rank[k].rival)]); }
    h += '<h3>Ranked fights against the AI</h3>' + table(['rank', 'entry', 'prize', 'rival power'], rows) +
      '<p>You must have beaten the rank below to enter a rank. Your score is POW + INT + SKI + SPD + DEF, minus half your tiredness, plus a roll from 0 to ' + (R.roll - 1) + ' that comes from the pet and the week (a charm adds ' + R.items.charm.n + '). You win when the score reaches the rival power; the prize is paid from the ranch pool. A fight costs ' + R.compFat + ' tiredness.</p>';
    rows = []; for (k in R.items) rows.push([k, R.items[k].cost + ' coins', k === 'dumbbell' ? 'next drill +' + R.items[k].n : k === 'charm' ? 'next ranked fight +' + R.items[k].n : 'tiredness to 0']);
    h += '<h3>Items</h3>' + table(['item', 'cost', 'effect'], rows);
    rows = []; for (k in R.facilities) rows.push([k, R.facilities[k].base + ' x (level + 1) coins', 'top level ' + R.facilities[k].max, k === 'gym' ? '+1 training gain per level' : '+' + R.barnRest + ' rest per level']);
    h += '<h3>Gym and barn</h3>' + table(['facility', 'upgrade cost', 'maximum', 'effect'], rows);
    h += '<h3>Coins, wallets and the Faucet</h3><ul>' +
      '<li><b>The pet is the wallet.</b> Food, drills, items, upgrades and entry fees are paid from the pet\'s own coins.</li>' +
      '<li><b>The Faucet</b> pays a fixed <b>' + D.claim + ' coins</b> to a wallet (a pet) <b>once every ' + hours(D.faucetGap) + ' for each key</b>, not for each pet: more pets or names do not multiply it. Each claim costs your browser about a second of real work (a small proof of work). Blocks are mined by the steward bot, so there is no local mining in the shared world.</li>' +
      '<li><b>Wallet options</b> per pet: <i>cap</i> (the most one spend may cost, 0 = no cap), <i>reserve</i> (coins the pet must keep) and <i>sale</i> (0 = locked from sale). They are enforced on every spend.</li></ul>';
    h += '<h3>The ranch</h3><ul>' +
      '<li>The grid is ' + R.cols + ' by ' + R.rows + ' cells; the gym and barn stand on blocked cells. At most <b>' + R.maxActive + ' pets</b> are out at once (freeze the others into storage); an owner can have up to <b>' + R.maxPets + ' pets</b>.</li>' +
      '<li><b>Challenge</b> another pet: both score power minus half tiredness plus a roll; the winner gets a win on its record (no coins move).</li>' +
      '<li><b>Market:</b> List a pet for a price and choose which of YOUR pets receives the money. Anyone can buy it with a pet that has the coins; the pet then changes owner.</li>' +
      '<li><b>Freeze / Thaw</b> moves a pet into or out of storage; <b>Transfer</b> gives a pet to another owner name.</li></ul>';
    var mk, ar = R.arena; rows = []; for (mk in ar.modes) rows.push([mk === 'ffa' ? 'free for all' : mk === 'hang' ? 'word duel (hangman)' : mk, ar.modes[mk].min === ar.modes[mk].max ? String(ar.modes[mk].max) : ar.modes[mk].min + ' to ' + ar.modes[mk].max, mk === '1v1' || mk === 'hang' ? 'the winner takes the pot' : mk === '2v2' ? 'the winning team splits the pot' : 'top three: 50 / 30 / 20 percent']);
    h += '<h3>The arena (battles for a pot)</h3>' + table(['mode', 'fighters', 'who is paid'], rows) + '<ul>' +
      '<li>Open an arena, then each owner <b>joins with a pet of their own</b>; joining costs <b>' + ar.entry + ' coins</b> from the pet, paid into the arena\'s pot. <b>Leave</b> gives the entry back until the fight.</li>' +
      '<li>The house keeps <b>' + ar.rake + ' percent</b> of the pot (the ranch pool); the rest is paid out as above. <b>Fill</b> (arena owner only) puts default fighters in empty chairs: their power is ' + ar.aiBase + ' to ' + (ar.aiBase + ar.aiSpan - 1) + ', fixed by the arena name; a default fighter that wins pays its share to the ranch pool.</li>' +
      '<li>Any player in the arena can press <b>FIGHT</b>. Each fighter scores power minus half tiredness plus a roll from the pet and the arena name (no luck at fight time: the same chain always replays the same result). Every real fighter gains ' + R.compFat + ' tiredness and ages one week.</li>' +
      '<li>A pet must not be frozen, retired or at ' + R.tiredMax + ' tiredness to join, and can be in only one open arena at a time.</li></ul>';
    var W = (typeof TearChain !== 'undefined') ? TearChain.WORD : null; if (W) h += '<h3>Words and the word duel</h3><ul>' +
      '<li><b>Teach a pet a word</b> on the My ranch page (Talk to your pet, type <b>teach lantern</b>, press Teach): it costs <b>' + W.teachCost + ' coins</b> from the pet, a word is ' + 2 + ' to 12 letters, a pet can know at most <b>' + W.maxWords + '</b> words, and a word is taught once. A new word has weight <b>' + W.base + '</b>; each duel where it helped adds <b>' + W.hit + '</b> (at most ' + W.cap + '). What a pet knows, its best words and its word rating are public; your conversation with it is not (it stays in your browser).</li>' +
      '<li><b>Word duel</b> (arena mode word duel): two pets play hangman on one phrase from a Bible verse. Each pet plays the words it knew when it <b>joined</b>. The phrase is picked from the hash of a block <b>' + W.wait + '</b> after the last join, so nobody can teach a pet for it: press FIGHT in a later block. Each pet has <b>' + W.lives + '</b> lives; a wrong letter or a wrong try to solve costs one. A pet guesses the letter its known words fit best, or the most common letter; its voice (bold, steady, careful) decides how early it tries to solve the whole phrase. The winner takes the pot; there is no draw (most points, then a fixed tie-break).</li>' +
      '<li><b>Word rating</b> starts at <b>' + W.start + '</b>; a duel moves it by about <b>' + W.k / 2 + '</b> between equal pets (K ' + W.k + ', more for an upset), taken from the loser.</li></ul>';
    var au = R.auction; h += '<h3>Auctions (selling a pet to the highest bid)</h3><ul>' +
      '<li>Open an auction for one of your pets on the <a href="auction.html">Auctions</a> page: a start price, a <b>reserve</b> (the lowest price you accept, 0 for none), how many <b>blocks</b> it lasts (' + au.minBlocks + ' to ' + au.maxBlocks + ') and which of your pets is <b>paid</b>.</li>' +
      '<li><b>Time is block height, not a clock.</b> The auction ends when the chain reaches its end block. Blocks are added when players Submit rows, so a quiet world ends auctions slowly.</li>' +
      '<li>A bid must be at least the start price and beat the top bid. It is <b>taken from the bidding pet at once</b> and given back if someone outbids it. You cannot bid on your own pet; a pet in an auction cannot be listed, transferred or sent to the arena.</li>' +
      '<li>At the end block the top bid is paid to the seller\'s pet, <b>the house keeps ' + au.rake + ' percent</b>, and the pet changes owner. Under the reserve, with no bids, or when the winner already has ' + R.maxPets + ' pets, the pet stays and the bid is refunded.</li></ul>' +
      '<h3>The store</h3><p>The <a href="store.html">Store</a> page lists every food, drill, item and upgrade with the price the game uses; a button writes the same signed row as the buttons on the ranch page. The pet pays from its own coins and the coins go to the ranch pool.</p>';
    return h;
  }
  var api = { rules: rules, esc: esc };
  if (typeof module !== 'undefined' && module.exports) module.exports = api; else if (typeof window !== 'undefined') window.TearHelp = api;
  return api;
})();
