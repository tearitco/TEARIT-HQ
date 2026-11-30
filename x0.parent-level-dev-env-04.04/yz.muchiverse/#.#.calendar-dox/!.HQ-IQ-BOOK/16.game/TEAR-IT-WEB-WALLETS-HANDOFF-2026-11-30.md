# TEAR-IT web: wallets, signed rows and the shared chain: HANDOFF (2026-11-30)

For the owner and for the next agent. Labels: **RAN** = run today with output seen; **READ** = read in code; **NOT DONE** = no. House `H` = `.../yz.muchiverse/44.xyz.01.00`. Web files: `H/&.hq-apps/tearit-web/docs/`. The design and its decisions (the authority): `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`, log row **D200**. Roadmap and the pet-chat idea: XO `nov-30/2.*`.

## 1. What the owner reported
Anyone who uploads a chain "owns" it and its pets; no wallets or public/private keys on the page; it must map to the house chain format; owner names follow whoever uploads, so no multiplayer; "can't the blockchain live in a CDN or repo so people can pull it?"

## 2. What was wrong (RAN against the repo's own `chain.js`)
- An owner was a typed word: `TRANSFER|rex|mallory|alice` (naming alice, no signature) was accepted. `TX` spent any wallet. `took()` in `index.html` set you as the first pet's owner after an upload. A 5-block stranger chain (8 ms) won the fork rule and deleted the pet.
- The published chain existed (`chain/latest.txt` on Pages) but the game never wrote to it: every move was mined into the browser's own copy, so two players could not meet.

## 3. How it works now (plain words)
1. **A wallet is an Ed25519 key** made in the page (`wallet.js`). The private key is stored only encrypted (PBKDF2-SHA256 210000 rounds, AES-256-GCM) and offered as a downloadable key file. The passphrase is never stored. **Lose the file, lose the wallet.** Unlocking keeps the secret in `sessionStorage` (this tab only).
2. **A name is a claim on a key.** A signed `KEY|name|pubkey|ts` row binds it; the first claim on a chain wins.
3. **Every row is signed.** Block 0 of a signed chain starts with `SIGNING|1|<world salt>`; after that only `SIGNED|<pubkey>|<nonce>|<sig>|<row>` is accepted. Signed bytes = `chain:<block 0 hash>` 0x00 `<VERB>|<chain id>|<rest of row>|<nonce>` (Ed25519, same primitive and context as the house `sig_op`). The signer must hold the row's actor: the owner field (second-last) of ranch rows, or the `from` wallet of TX / MSG / FAUCET (a pet wallet is held by its owner's key). A nonce is usable once per key.
4. **One shared world.** `docs/chain/latest.txt` in the public repo is the only canonical chain. **Sync** pulls it and re-applies your own pending signed rows on top (rows it now refuses, e.g. a name someone claimed first, are shown). **Submit** opens prefilled GitHub issues (label `tx`); the steward Action verifies each row alone with the same `chain.js` and mines the good ones into `latest.txt`. Coins come from the Faucet: local "mine a block" is refused in the shared world because such coins could never be on the shared chain.
5. **Uploads and merges can no longer grant ownership.** `merge` refuses an unsigned chain against a signed one and a chain with another block 0 (a different world). An old unsigned local save is read-only and is parked, not deleted.

## 4. Files
| What | Where |
|---|---|
| Rules (pure ES5, page + steward + house JS worker) | `docs/chain.js` (`SIGNED`, `KEY`, `SIGNING`, `actor`, nonce set, merge guards; API `signRow`, `newKey`, `chainId`, `isSigned`, `rowList`) |
| Crypto | `docs/nacl-fast.js` (tweetnacl 0.14.5, public domain; only its last line changed so it also loads in the house JS worker; original sha256 `432333a1...8027`) |
| Wallet | `docs/wallet.js` |
| Page logic, panel, Sync, Submit | `docs/app.js` + the wallet card on `docs/index.html` |
| Steward bot | `steward.js` (`node steward.js --new-world <salt> [--force]` makes a signed genesis); `.github/workflows/steward.yml` unchanged |
| C twin | `H/&.hq-apps/tear-offline/ops/tear_chain_op.c` (OpenSSL Ed25519, `--initial N`) |
| Harness | cases `web_chain_signed` (12), `web_wallet` (9, 31 assertions, runs under node), `tear_offline_signed` (25); verbs: new case verb `APPENDFILE` in `harness_case_op.c`; fixtures `fixtures/nb_probes/web_chain_signed.js`, `fixtures/web_wallet_test.js`, `fixtures/web_signed/` (`make.js` regenerates the parity cases) |

## 5. Evidence (RAN 2026-11-30)
- The original attacks are REFUSED on a signed chain, with controls that stay accepted and sabotage cases that must fail (`web_chain_signed`, `web_wallet`). Signatures cross-checked with `sig_op` in both directions (deterministic literals; flipped message or other chain fails).
- C and JS give the same verdict on 18 fixture chains; the pre-patch C binary fails 23 of 25 (`tear_offline_signed`). Legacy parity unchanged: `tear_offline` 152, `tear_on` 114 (no results ledger, counted lines), `web_chain` 15.
- Real headless Chrome: wallet card (fresh visitor and after create / claim / hatch), then a driver clicked ranch (Rest, Feed, Train, List), market (Take off the market), arena (Open, Join, Fill, FIGHT), chain (Post, Send) with 0 JS errors; the chain verified as signed. Screenshots in XO `nov-30/6.` to `8.`.
- **Published:** public repo `tearitco/tearit-web` commit `2291a0f` (author `tearit-co`). Genesis salt `tearit-ranch-one`, chain id `00d8b9a5185d97e533fdc26dcf02e4f8453819fca0ef2fa6f99d5ecc48553aa9`. Live steward test: issue #2 (a signed KEY row, throwaway key) was verified and mined by the Action (block 1, commit `13f48ce`), name `steward-smoke` is now on the public chain.

## 6. Traps (each cost time; do not repeat)
- **Block hashes cover only `index|prev|nonce|tx_list`** (no miner, no time): two genesis blocks with the same rows have the same chain id. The policy row carries a world salt for this reason (found by a control that should have failed and did not).
- **The steward must verify with the page's cfg `{zeros:2, initial:50}`**; it used the library default 10500, which would make a steward-accepted chain fail to verify in the page.
- **The house JS worker** drops page text before the first `/*nbjs-script-boundary*/` marker and flattens a probe: a `//` comment swallows the rest. Start a combined page with the marker; use only `/* */` in probes. Case fields cannot hold `|` (write `\p`; `||` in an APPEND text breaks JS).
- **Publishing is file by file.** The public repo is older than the house copy: the arena page and images are deliberately unpublished, and the published `app.js` has the Arena nav link removed (`sed "s# + a('arena.html', 'Arena', 'arena')##"`). Copy into a scratch clone (`/home/no/tearit-scratch/public-clone`), run `web_wallet_test.js` against it, commit as `tearit-co <88365268+tearitco@users.noreply.github.com>` (the clone's global git identity is the owner's personal one: never use it), push. The published `chain.js` now carries the arena rules too.
- Never put a private key, passphrase or key file in a row, issue, URL, log, commit or doc.
- Headless Chrome heats this machine (80 C seen): wait cool, one at a time, kill by exact pid; `--dump-dom` fires at the load event, so hold the load event open (an async script the scratch server answers only when the driver finishes) for async pages.

## 7. NOT DONE / owner decisions
- **No human has clicked the wallet buttons or downloaded the key file** in a real browser session.
- **tear-on and tear-off do not sign**: they keep their own legacy local chains. Signing there needs the owner's decision where the key file lives (and whether pets get their own keys).
- The arena page stays unpublished until the owner says so.
- Name squatting beyond first-come, steward rate limits per key, converting a web key file to a `sig_op` PEM.
- **Pet chat on chain (look into, not built):** every pet keeps a chat history with its user as signed `MSG` rows on a per-pet channel; text stays off the public chain (hash-only batches, trunk/branch, truncate and archive old trunks); privacy first. Details and the hai phone/texting-app facts: XO `nov-30/2.*` section 4.
- The public chain holds one test name (`steward-smoke`) from the live test.

## 8. The Help page (added later 2026-11-30; BUILT, NOT PUBLISHED)
`docs/help.html` + `docs/help.js`, linked from the nav ("Help"): quick start, wallet guide, shared world, rules, FAQ and troubleshooting. The **rules section is generated from `TearChain.RANCH` / `DEF`** (a numbers change in the game changes the help). The stale "Submit without a server" box on `chain.html` (it described the old unsigned rows) was rewritten. Harness `web_help` (8 pass, 46 checks): every number equals the data (a control changes the data and the text must change), the literal numbers (stats 10 to 30, lifespan 120 to 180 weeks) hold over 300 hatchings, every button label the help tells people to press exists in the app, every link and anchor resolves, two sabotage cases. Seen in real Chrome (XO `nov-30/10.`). **Not on the public site until the house docs are copied file by file into the scratch clone and pushed (same procedure as section 6); add `help.html` and `help.js`, keep the Arena-link `sed`.** The arena has NO help section because its page is unpublished.

## 9. Chat, testing and the live proof (added 2026-11-30 night)
- **Chat through the chain (BUILT, house copy; NOT published):** `docs/chat.html`; `TA.say / thread / channels / dmChannel` in `app.js`. A message is a signed `MSG|from|channel|text|ts` row; channels are `general` and `dm:<a>:<b>` (names sorted); a direct channel shows only lines from its two names (strangers can write into it but are hidden); a player cannot post as another (refused locally and by the bot). **Everything is public and permanent**, and chat is slow mail (1 to 3 minutes), both stated on the page and in Help. `cleanText` did not trim: a blank message could be sent; fixed.
- **A real bug found by a live run and fixed:** GitHub Pages serves the bot's new block some tens of seconds to about 85 s after the bot commits it; a client that synced sooner saw stale data and re-submitted rows already accepted. Now: Sync cache-busts, sent rows are not offered again for 10 minutes, the wallet card says "all sent", Help states the delay.
- **Testing:** `16.game/TEAR-IT-WEB-TESTING-GUIDE-2026-11-30.md` (player checklist, owner view, developer commands and expected counts, the live proof tool `fixtures/web_live_proof.js`, the Chrome driver `fixtures/web_chrome/`, publishing checklist); Help has "Test it with a friend". Live proof 21/21 (two players, live Pages, live bot: pets seen across players, a cross-player Challenge, a direct message, the original attack refused by the live bot); C and JS verify the live chain with the same tip.
- **State:** harness `web_wallet` 43 assertions, `web_help` 59 checks, all others unchanged. The chat page, sent-tracking, Help updates and the guide are committed in the house; **PUBLISHED** as public commit `73f1d42` (chat page, new `app.js`, Help with chat and the test checklist; the arena page stays unpublished). The live proof was re-run against the PUBLISHED code: 21/21 (XO `nov-30/14.*`).

## 9b. The arena is PUBLISHED (2026-11-30, owner: "just publish arena")
Public commit `71ccf09`: `arena.html`, `img/arena-map.jpg`, `img/ai/*`, the Arena link back in the nav (`app.js` is now copied verbatim: the `sed` that removed the link is no longer needed), an Arena section in the Help rules generated from `RANCH.arena` (entry, rake, default-fighter power, modes; the 50/30/20 split is guarded by a source check in `web_help`, 65 checks), README links. Live: a cross-player arena battle passes in the live proof (31/31). Screenshot XO `nov-30/15.`. **Planned, NOT built (owner 2026-11-30): a store, auctions, real mining, an hourly fixed faucet and a heads/tails bet game; design with numbers to confirm: `TEAR-IT-WEB-ECONOMY-MINING-FAUCET-COINFLIP-STORE-AUCTION-DESIGN-2026-11-30.md`.**

## 9c. Store and auction PUBLISHED (2026-11-30, owner: "do it . plan and get started if u can with store auction same way chat works")
Public commit `0c3111e`: `store.html` (catalogue of food, drills, items, upgrades over the EXISTING signed rows), `auction.html`, `AUCTION|id|pet|start|reserve|blocks|payee|owner|ts` and `BID|id|amount|pet|owner|ts` in `chain.js` (time is block height; bids escrowed; settlement in `settleAuctions(i)` after each block's rows; 5 percent house rake `RANCH.auction.rake`; a pet in an auction cannot be listed, transferred, bought or sent to the arena) AND the C twin `tear_chain_op.c` (`g_auc`, `auction_row`, `settle_auctions`, command `auctions`; 256-auction cap), Help sections generated from the data (70 checks), nav links. Harness `web_auction` (50 checks, 2 sabotage cases). Live proof 42/42 against the published code and the real bot, auction settled with ownership change (XO `nov-30/18.`). Decision **D211** (the number in earlier commit messages, D201, was taken by the car-keys row). **Still designed, NOT built:** hourly fixed faucet per key (`CLAIM`), real mining, heads/tails (design: `TEAR-IT-WEB-ECONOMY-MINING-FAUCET-COINFLIP-STORE-AUCTION-DESIGN-2026-11-30.md`). Traps: the live bot runs the PUBLISHED `chain.js`, so a rule is not live until it is pushed (the proof for it can only run after); a local page mines one block per action, so a local auction of 4 blocks ends after 4 local actions.

## 10. Video
No presentation video exists for the wallet work yet. The only film from this stretch is the WU phone coverage film (XO `nov-29/17.wu-phone-real-window-coverage-film-en-voice-ja-subs.mp4`, EN voice and JA subtitles, 772 s). A wallet film would use the same pipeline (`/home/no/house-scripts/film-make.sh`, narrator face, presentations doc sections 3b/3c/13/14) over a real-window capture; the Chrome driver in section 5 is the capture.
