# TEAR-IT web: how to test it (player, owner and developer), 2026-11-30

Labels: **RAN** = run with output seen on 2026-11-30; **READ** = read in code. House `H` = `.../yz.muchiverse/44.xyz.01.00`; web files `H/&.hq-apps/tearit-web/docs/`; harness `H/&.widgits/_shared-lib/harness/`. What the system is and why: `TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md`. The player-facing version of part 1 is on the Help page (section "Test it with a friend").

## 0. What there is to prove
1. Only the key that holds an owner can move that owner's pets or spend that owner's coins (the original bug).
2. Two players on two computers share ONE world without swapping files (Sync pulls it, Submit sends rows, the bot adds them).
3. Player-versus-player works across players (Challenge), and chat works through the chain.
4. A forged or unsigned row is refused by the real bot.
5. The Help page tells the truth.

## 1. For you and any player: the two-person test (about 15 minutes, mostly waiting)
Use two browsers (or a normal window and a private window), two names. Waiting is normal: **the bot answers in about half a minute, then GitHub Pages needs about 85 more seconds before the site shows the new chain (measured 2026-11-30, section 4).**
| # | Do | You should see | If not |
|---|---|---|---|
| 1 | Home, wallet card: name + passphrase (8+), **Create wallet** (each person, different names) | a key file downloads; card says `name <you>` | FAQ "name already taken" |
| 2 | **Submit my rows (GitHub)**, then **Submit new issue** on GitHub (a free account) | the bot comments `steward verdict: {"mined":true,"accepted":1,...}` and closes the issue within about a minute | verdict with `rejected`: read the `why` |
| 3 | wait about 2 minutes, press **Sync** | card: `0 of your row(s) not on the published chain yet` | wait a bit more, Sync again; the card says "all sent" meanwhile |
| 4 | A hatches a pet, Submit, wait, Sync. Then B presses Sync and opens **My ranch** | A's pet stands on B's grid and is in B's Challenge list; clicking it says `<pet> belongs to <A>` | B has not synced yet |
| 5 | B hatches a pet and **Challenges** A's pet; Submit, wait; A presses Sync | A's pet record shows one pet fight (1-0 or 0-1) | wait and Sync |
| 6 | A opens **Chat**, types B's name, **Open conversation**, **Send**, then Submit; about 2 minutes later B opens Chat | the message from A in "Direct: A" (the page also rechecks once a minute) | Sync; check the message was submitted |
| 7 | **Lock**, then **Unlock** with a wrong passphrase | `wrong passphrase or damaged key file`; the right one unlocks | |
| 8 | open **Store**: pick a pet, buy bread; open **Auctions**: put a pet up for 4 blocks, then (second browser) bid on it after both have synced | the store says `<pet> ate bread`, the bid is taken from the bidding pet at once; when the chain has grown by the auction's blocks the lot moves to Finished with `sold to <name>` | an auction ends only when the chain grows (when players Submit), not on a clock |
| 9 (optional) | B opens `chain.html`: the Explorer lists the blocks, Messages shows General | your rows appear as blocks mined by `steward` | |
What this does NOT show: that a stranger's forged row is refused; that is section 3b (the live proof does it for you).

## 2. For the owner: what to look at
- **The chain is a public file:** https://tearitco.github.io/tearit-web/chain/latest.txt (also in the repo, `docs/chain/latest.txt`). Every action is a `SIGNED|pubkey|nonce|signature|row` line. No private key is ever in it.
- **The bot's answers** are the comments on the closed `tx` issues of https://github.com/tearitco/tearit-web/issues (each says accepted and rejected rows with the reason).
- **Two independent checkers agree** (RAN): `tear_chain_op verify <file> --initial 50` (C, OpenSSL) and `TearChain.verify` (JS) print the same height and tip for the live chain (section 3d).
- **Test leftovers on the public chain:** names `steward-smoke`, `zza...` / `zzb...` (and their pets) are test data. They can stay; the chain is experimental.

## 3. For developers
### 3a. Fast checks (no network, safe to run any time)
Run: `cd H/&.widgits/_shared-lib/harness && nice -n 15 ./ops/+x/harness_case_op.+x cases/<case>.pdl && ./ops/+x/harness_verdict_op.+x cases/<case>.pdl` (the `.pal` files wrap the same two ops). Expected:
| case | passes | what it proves |
|---|---|---|
| `web_chain` | 15 | the legacy chain library against the real C chain ops (unsigned chains unchanged) |
| `web_chain_signed` | 12 | signed rows in the house JS worker; attacks refused; `sig_op` cross-check both directions; sabotage caught |
| `web_wallet` | 9 (47 assertions) | the real page code with four fake browsers sharing one chain: wallet, key file, Sync, Submit, name race, attacks via `act()`, upload not granting ownership, chat DMs, sent tracking, sabotage |
| `web_auction` | 7 (50 checks) | the AUCTION rules in `chain.js` (29 checks) and their C twin (21 parity checks: same tip and balances, 14 refused rows give the same block and reason); sabotage: a rake changed in JS only, an old C binary |
| `web_help` | 8 (70 checks) | Help numbers equal the game data, every named button exists, links resolve, test steps present |
| `tear_offline_signed` | 25 | the C op gives the same verdict as JS on 18 signed / attack / legacy chains; fails 23 of 25 on the pre-patch binary |
| `tear_offline` / `tear_on` | 152 / 114 | legacy C parity (tear_on has no results ledger: count the PASS lines) |
The `web_wallet` and `web_help` cases need `node`.

### 3b. The live two-player proof (network; leaves rows on the PUBLIC chain)
`GH_TOKEN=<token that may open issues> node fixtures/web_live_proof.js [--docs <local docs dir>] [base url] [owner/repo]`. It runs two fake browsers (alice, bob; zz-prefixed names) with the client code from the PUBLISHED site (or `--docs` for local code that is not published yet; the chain and the bot stay live), opens the same prefilled `tx` issues a human would (`gh issue create --label tx`) and waits for the bot. Checks: wallet, name claim after an automatic Sync, bot accepts signed rows, B SEES A's pet from the live chain, a cross-player Challenge, a direct message A to B, the page refuses to move A's pet or post as A, and the LIVE bot refuses a forged and an unsigned TRANSFER. It polls Sync (10 s) because Pages lags, and prints the lag it saw. About 8 to 12 minutes. A failure that says "not after N s" is usually Pages lag longer than the poll; read the printed seconds.
**RAN 2026-11-30 (second run, with the client code from the house copy via `--docs`; chain, Pages and bot LIVE): `PROOF_RESULT 21/21`**, transcript in XO `nov-30/12.*`. Issues #7 to #11 on `tearitco/tearit-web`: the bot accepted A's two rows, B's two rows, the challenge and the direct message, and REFUSED the forged and the unsigned TRANSFER (`accepted 0`, `the signer does not hold <A>` / `unsigned row on a signed chain`). After the bot closed an issue the other player's Sync saw the change in 27 to 38 seconds (A 37 s, B 38 s, A 36 s, B 27 s). Final live chain: height 8, 4 pets, 1 message; C and JS verify it with the identical tip `0075cfd137832e87...`. The FIRST run (published client code, 10 of 16) failed only because it synced before GitHub Pages had the new block and re-submitted rows already accepted: that produced the Sync cache-buster, the "sent" tracking and the polling in the tool. A run with `--docs` is NOT a test of the published JS files, so after publishing it was run again WITHOUT `--docs`: **RAN 2026-11-30, client code from the PUBLISHED site (public commit `73f1d42`), `PROOF_RESULT 21/21`**, transcript XO `nov-30/14.*`; Sync caught up 29 to 31 s after the bot closed each issue; final live chain height 12, 6 pets.

**Arena added later the same day (RAN, PUBLISHED code, public commit `71ccf09`): `PROOF_RESULT 31/31`**, transcript XO `nov-30/16.*`: A funds its pet, opens a 1v1 arena and joins (3 rows accepted), B sees the arena through the live chain, funds and joins, A presses FIGHT, B sees the finished arena; one winner, pot 0, the winner ends 36 coins ahead of the loser (entry 20 each, rake 10 percent). Arena `arzeqlja`: winner scored 110 vs 89.

**Store and auction added (RAN, PUBLISHED code, public commit `0c3111e`): `PROOF_RESULT 42/42`**, transcript XO `nov-30/18.*`: A buys bread through the store row, hatches a second pet and auctions it for 2 blocks (reserve 55); B sees the open auction through the live chain and bids 60; the page refuses A bidding on its own pet; A's chat line adds the block that ends the auction; B syncs and OWNS the pet; the result is `sold to <B>`, the pet's payee holds 57 (60 minus the 5 percent rake) and B paid 60. Sync caught up 30 to 75 s after the bot (one 75 s outlier). Final live chain height 29, 11 pets.

**Final run, hourly CLAIM faucet (RAN, PUBLISHED code, public commit `2186293`): `PROOF_RESULT 43/43`**, transcript XO `nov-30/21.*`. Covers the per-key CLAIM cooldown, two-player store purchase and auction settlement, chat, challenge, arena and the forged-row refusals. Final live chain height 43, 16 pets. Local checks at the same commit: web_claim 17/17 (JS and C parity), web_wallet 47/47, web_help 70/70, web_auction 50/50.

### 3c. Real-browser checks (headless Chrome)
`fixtures/web_chrome/driver.html` is a driver page: it makes a wallet, claims a name, hatches, then loads ranch, market, arena and chain in iframes and clicks their real buttons, writing the result into `<pre id="RESULT">`. `fixtures/web_chrome/serve_hold.js <docs copy> <port>` serves it and holds the page's load event open until the driver calls `/done` (needed because `--dump-dom` fires at load and Web Crypto is real-time). Copy the docs to a scratch folder with the driver and a signed `chain/latest.txt`, then `google-chrome --headless=new --no-sandbox --user-data-dir=<scratch> --dump-dom http://127.0.0.1:<port>/driver.html`. Rules: one Chrome at a time, `nice -n 15`, wait until the machine is under about 65 C first (this machine reached 80 to 86 C), kill Chrome and the server by exact pid afterwards, never reuse the owner's profile. Screenshots: `--screenshot=<png> --window-size=1100,2600 file://<docs>/help.html`, then OPEN the PNG.
**3c-2 (2026-12-08): the word duel driver.** `fixtures/web_chrome/driver_word.html` runs TWO owners in one browser (alice is the page wallet, bob is a second key the driver signs rows with itself): claim, hatch, teach three words through the real Talk card (type, click Say, click Teach), a `hang` arena, JOINs, three empty blocks, FIGHT through the real button; it writes `<pre id="RESULT">` (RAN: 0 errors, rex won in 22 turns, Elo 1016 / 984). Serve it with the same `serve_hold.js` on ONE port and take screenshots on THE SAME PORT (browser storage is per origin: a shot on another port shows an empty arena, I did that once), `--force-device-scale-factor=2` for sharp crops, `arena.html#step=N` opens the replay at turn N. Heavy steps through `cpu_gate`, one Chrome, a scratch `--user-data-dir`, kill by exact pid. It is a RECIPE, not a pal case.

### 3d. Independent verification of the live chain
`curl -s https://tearitco.github.io/tearit-web/chain/latest.txt > /tmp/c.txt; H/&.hq-apps/tear-offline/ops/+x/tear_chain_op.+x verify /tmp/c.txt --initial 50` and the same file through `TearChain.verify(text, {zeros:2, initial:50})`: heights and tips must match. RAN 2026-11-30: C `OK height=4 tip=00c457343ec7722d...`; JS `ok=true height=4 tip=00c457343ec7722d` names `steward-smoke, zza60ydg, zzb60ydg`.

### 3e. Publishing checklist
Copy house files one by one into the scratch clone (`/home/no/tearit-scratch/public-clone`), never wholesale (the arena page and `img/ai` stay unpublished); `sed "s# + a('arena.html', 'Arena', 'arena')##"` on `app.js`; run `fixtures/web_wallet_test.js <clone>/docs` and `fixtures/web_help_test.js <clone>/docs`; commit as `tear-it <88365268+tearitco@users.noreply.github.com>`; push only with the owner's go; then check the live URLs (Pages needs about a minute) and run 3b.

## 4. Timings measured (RAN)
- The bot answers a `tx` issue in about 20 to 30 seconds (issue #3 opened, block committed 11:09:20; #4 committed 11:09:43).
- GitHub Pages served the block of issue #3 with `last-modified` 11:10:45, about **85 s** after the commit. A client that syncs sooner sees the old chain; the page now cache-busts Sync, marks rows "sent" for 10 minutes so they are not submitted twice, and the wallet card says "all sent" while waiting.

## 5. Known limits
- Chat is public, permanent and slow (1 to 3 minutes); it is not private and not live.
- Submit needs a GitHub account and a button press; there is no server by design.
- A human has not yet clicked the buttons in a real browser session; the Chrome driver clicked them programmatically.

## 5. Windows parity (RAN 2026-12-08, machine `windell` = `jbro8@10.0.0.16`, node 25.4.0, MinGW gcc, Chrome)
Reach it with `ssh -o UserKnownHostsFile=$HOME/.ssh/known_hosts_jbrowin -o BatchMode=yes jbro8@10.0.0.16 '<cmd>'` (cmd.exe: use `&`; never the main known_hosts, see LAN-HOSTS.md). Files go by `scp` / `tar | ssh tar -xf -` into `C:\Users\jbro8\parity`. OBSERVED:
1. **JS, byte level:** `node gen.js` (a flat copy of `fixtures/tear_word_gen.js` with `require('./chain.js')`) mines the 23-block word chain with fixed timestamps: SHA-256 of the file is `08f9e623b3384c64fa2aa1b370a40c5f0d59282e807c04b982d7792bcd33fd82` on BOTH Linux and Windows (`cmp`: identical), the printed tip, balances, word state and duels are identical, and the 35-check probe `web_word.js` passes 35/35 under Windows node (output lines identical after removing CR).
2. **C op:** it did NOT build on Windows before: `strndup` is missing and `mkdir` takes one argument. Fixed with a `#ifdef _WIN32` block at the top of `tear_chain_op.c` (Linux unchanged). Built with `gcc -std=gnu11 -O2 -w -o tear_chain_op.exe tear_chain_op.c -lcrypto -lm` (PATH needs `C:\msys64\mingw64\bin`). On the Linux-mined chain `verify` (tip `008785ea…1763`), the seven `balance` values and `wordstate` give output IDENTICAL to the Linux C op.
3. **Browser:** `fixtures/web_chrome/win_run.js <site> <chrome.exe> <out>` runs the same `driver_word.html` in Windows Chrome and stops the server by exact handle: 0 page errors, claim, three signed TEACH rows, a hang arena, FIGHT all work; the page renders like Linux (screenshot opened). The phrase and winner DIFFER from the Linux run on purpose (keys and timestamps are random per run, so block hashes and the picked phrase differ): compare invariants, not the phrase.
NOT checked on Windows: the pal harness itself (prisc), the Edge browser, a human clicking. The `tear_word_parity` case is not run there; the steps above are the manual equivalent.
