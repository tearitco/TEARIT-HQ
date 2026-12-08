/* web_help_test.js (2026-11-30): the tearit-web Help page cannot go stale. Usage: node web_help_test.js <tearit-web/docs>. Prints HELP_OK / HELP_FAIL lines and HELP_RESULT n/n.
 * (1) the rules section is built from TearChain.RANCH / DEF: every food, drill, rank, item, facility and limit appears with its real number, and changing the data changes the text (control);
 * (2) the few numbers the text states literally (stats 10 to 30, lifespan 120 to 180 weeks) are checked against genes() on 300 hatchings;
 * (3) every button label the page tells people to press exists in app.js / index.html / ranch.html; every link and #anchor in help.html resolves; the nav has Help; the stale "TX|from|to|amount" instructions are gone from chain.html. */
var fs = require('fs'), path = require('path'), DOCS = process.argv[2], pass = 0, total = 0;
function check(n, got, want) { total++; if (got === want) { pass++; console.log('HELP_OK ' + n); } else console.log('HELP_FAIL ' + n + ' got=[' + got + '] want=[' + want + ']'); }
function rd(f) { try { return fs.readFileSync(path.join(DOCS, f), 'utf8'); } catch (e) { return ''; } }
global.window = global; global.nacl = null; require(path.join(DOCS, 'chain.js')); var H = require(path.join(DOCS, 'help.js')), R = TearChain.RANCH, D = TearChain.DEF, out = H.rules(R, D), k, i;
for (k in R.foods) check('food-' + k, out.indexOf('<td>' + k + '</td><td>' + R.foods[k].cost + ' coins</td><td>-' + R.foods[k].fat + '</td>') >= 0, true);
for (k in R.drills) check('drill-' + k, out.indexOf('<td>' + k + '</td><td>' + R.drills[k].stat + '</td><td>' + R.drills[k].cost + ' coins</td><td>+' + R.drills[k].gain + '</td><td>+' + R.drills[k].fat + '</td>') >= 0, true);
for (i = 0; i < R.ranks.length; i++) { k = R.ranks[i]; check('rank-' + k, out.indexOf('<td>' + k + '</td><td>' + R.rank[k].entry + ' coins</td><td>' + R.rank[k].prize + ' coins</td><td>' + R.rank[k].rival + '</td>') >= 0, true); }
for (k in R.items) check('item-' + k, out.indexOf('<td>' + k + '</td><td>' + R.items[k].cost + ' coins</td>') >= 0, true);
for (k in R.facilities) check('facility-' + k, out.indexOf('<td>' + k + '</td><td>' + R.facilities[k].base + ' x (level + 1) coins</td><td>top level ' + R.facilities[k].max + '</td>') >= 0, true);
check('limits', [R.maxActive + ' pets', R.maxPets + ' pets', R.cols + ' by ' + R.rows + ' cells', D.claim + ' coins', 'once every ' + (D.faucetGap === 3600 ? '1 hour' : D.faucetGap + ' seconds'), 'Tiredness</b> runs from 0 to ' + R.tiredMax].filter(function (s) { return out.indexOf(s) < 0; }).join(','), '');
var au = R.auction, ar = R.arena, src = rd('chain.js'); check('auction-rake-and-blocks', [au.rake + ' percent', au.minBlocks + ' to ' + au.maxBlocks, 'the house keeps ' + au.rake + ' percent'].filter(function (s) { return out.indexOf(s) < 0; }).join(','), ''); check('auction-help-says-time-is-block-height', out.indexOf('Time is block height, not a clock') >= 0 && src.indexOf('settleAuctions(i)') >= 0 && src.indexOf('RANCH.auction.rake') >= 0, true); check('arena-entry-and-rake', [ar.entry + ' coins', ar.rake + ' percent', ar.aiBase + ' to ' + (ar.aiBase + ar.aiSpan - 1)].filter(function (s) { return out.indexOf(s) < 0; }).join(','), ''); for (k in ar.modes) check('arena-mode-' + k, out.indexOf('<td>' + (k === 'ffa' ? 'free for all' : k === 'hang' ? 'word duel (hangman)' : k) + '</td><td>' + (ar.modes[k].min === ar.modes[k].max ? ar.modes[k].max : ar.modes[k].min + ' to ' + ar.modes[k].max) + '</td>') >= 0, true);
check('the-help-states-the-ffa-split-50-30-20-and-the-code-pays-it', out.indexOf('50 / 30 / 20') >= 0 && src.indexOf('net * 50 / 100') >= 0 && src.indexOf('net * 30 / 100') >= 0 && src.indexOf('net * 20 / 100') >= 0, true);
var R2 = JSON.parse(JSON.stringify(R)); R2.foods.bread.cost = 7; check('CONTROL changing-the-data-changes-the-help', H.rules(R2, D) !== out && H.rules(R2, D).indexOf('<td>bread</td><td>7 coins</td>') >= 0, true);
var lo = 99, hi = 0, llo = 999, lhi = 0; for (i = 0; i < 300; i++) { var g = TearChain.genes('words ' + i, 'pet' + i); R.stats.forEach(function (s) { lo = Math.min(lo, g.stats[s]); hi = Math.max(hi, g.stats[s]); }); llo = Math.min(llo, g.life); lhi = Math.max(lhi, g.life); }
check('stated-stat-range-10-to-30-holds', lo >= 10 && hi <= 30, true); check('stated-lifespan-120-to-180-holds', llo >= 120 && lhi <= 180, true); check('help-text-states-those-ranges', out.indexOf('between 10 and 30') >= 0 && out.indexOf('120 to 180 weeks') >= 0, true);
var page = rd('help.html'), app = rd('app.js'), idx = rd('index.html'), ranch = rd('ranch.html'), chain = rd('chain.html'), market = rd('market.html'), chat = rd('chat.html');
check('help-page-exists', page.length > 4000, true);
['Create wallet', 'Sync with the published world', 'Submit my rows (GitHub)', 'Unlock', 'Lock', 'Download key file', 'Hatch it', 'Faucet', 'Claim my name', 'Open conversation', 'Send', 'Challenge', 'Open the auction', 'Bid'].forEach(function (b) { var all = app + idx + ranch + chat + rd('auction.html') + rd('store.html'); check('button-exists-' + b, all.indexOf('>' + b + '<') >= 0 || all.indexOf('>' + b + ' ') >= 0 || all.indexOf(b + '</button>') >= 0, true); });
['Create wallet', 'Sync with the published world', 'Submit my rows (GitHub)', 'Unlock', 'Hatch it', 'Faucet'].forEach(function (b) { check('help-names-' + b, page.indexOf(b) >= 0, true); });
var re = /href="([^"]+)"/g, m, bad = []; while ((m = re.exec(page))) { var h = m[1]; if (/^https?:/.test(h)) continue; if (h.charAt(0) === '#') { if (page.indexOf('id="' + h.slice(1) + '"') < 0) bad.push(h); } else if (!fs.existsSync(path.join(DOCS, h.split('#')[0]))) bad.push(h); }
check('every-link-and-anchor-in-help-resolves', bad.join(','), '');
['Open conversation', 'Pressing <b>Send</b>', 'Chat', 'Test it with a friend', 'Unlock', 'Lock'].forEach(function (b) { check('help-mentions-' + b, page.indexOf(b) >= 0, true); });
check('the-test-steps-name-what-you-should-see', (page.match(/You should see:/g) || []).length >= 6, true);
check('chat-page-exists-and-loads-the-app', chat.indexOf('TA.header(\'chat\')') >= 0 && chat.indexOf('app.js') >= 0 && chat.indexOf('wallet.js') >= 0, true);
check('chat-page-warns-everything-is-public', chat.indexOf('everyone can read everything, forever') >= 0, true);
check('nav-has-arena', rd('app.js').indexOf("a('arena.html', 'Arena', 'arena')") >= 0 && fs.existsSync(path.join(DOCS, 'arena.html')), true);
check('nav-has-store-and-auction', app.indexOf("a('store.html', 'Store', 'store')") >= 0 && app.indexOf("a('auction.html', 'Auctions', 'auction')") >= 0 && fs.existsSync(path.join(DOCS, 'store.html')) && fs.existsSync(path.join(DOCS, 'auction.html')), true);
check('nav-has-chat', app.indexOf("a('chat.html', 'Chat', 'chat')") >= 0, true);
check('nav-has-help', app.indexOf("a('help.html', 'Help', 'help')") >= 0, true);
check('chain-page-has-no-stale-unsigned-instructions', chain.indexOf('<code>TX|from|to|amount|ts|id</code>') < 0 && chain.indexOf('Submit my rows (GitHub)') >= 0, true);
check('every-page-links-the-help-through-the-nav', ['index.html', 'ranch.html', 'market.html', 'chain.html'].filter(function (f) { return rd(f).indexOf('TA.header(') < 0; }).join(','), '');
/* the WORD DUEL section (2026-12-08, D230 and D231): every number the page states comes from TearChain.WORD, and the word duel row says the winner takes the pot (an earlier version fell into the top-three branch) */
var WD = TearChain.WORD;
check('words-teach-cost', out.indexOf('costs <b>' + WD.teachCost + ' coins</b> from the pet') >= 0, true);
check('words-max-and-base-and-hit', out.indexOf('<b>' + WD.maxWords + '</b> words') >= 0 && out.indexOf('weight <b>' + WD.base + '</b>') >= 0 && out.indexOf('adds <b>' + WD.hit + '</b>') >= 0, true);
check('duel-lives-and-wait', out.indexOf('<b>' + WD.lives + '</b> lives') >= 0 && out.indexOf('<b>' + WD.wait + '</b> after the last join') >= 0, true);
check('duel-rating-start-and-k', out.indexOf('starts at <b>' + WD.start + '</b>') >= 0 && out.indexOf('K ' + WD.k) >= 0, true);
check('duel-row-pays-the-winner-not-top-three', /word duel \(hangman\)<\/td><td>2<\/td><td>the winner takes the pot/.test(out), true);
console.log('HELP_RESULT ' + pass + '/' + total);
