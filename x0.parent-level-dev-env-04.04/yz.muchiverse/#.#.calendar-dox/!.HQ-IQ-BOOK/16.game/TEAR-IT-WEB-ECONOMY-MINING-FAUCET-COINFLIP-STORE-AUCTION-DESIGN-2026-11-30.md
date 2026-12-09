# TEAR-IT web: a real economy: real mining, an hourly faucet, a heads/tails game, a store and auctions (DESIGN, 2026-11-30)

Status: **store (2.4 first slice) and auction (2.5) are BUILT and PUBLISHED 2026-11-30 (D211, public commit `0c3111e`, live proof 42/42); the faucet change (2.1), real mining (2.2) and heads/tails (2.3) are DESIGN ONLY.** Owner 2026-11-30 "do it" confirmed the recommended numbers; the next steps in order are the `CLAIM` faucet, heads/tails, then real mining with a new world. (The old text follows.) Owner 2026-11-30: "just publish arena [done], also will publish store and auction. and a more meaningful faucet and mining (mining is real, and faucet is only a certain reward every hour plus a heads/tails faucet-style game for winning/losing bets)." Labels: READ = read in code today; PROPOSAL = my recommendation; DECISION = needs the owner. Paths: web files `H/&.hq-apps/tearit-web/docs/` (`chain.js`), C twin `H/&.hq-apps/tear-offline/ops/tear_chain_op.c`, bot `H/&.hq-apps/tearit-web/steward.js`.

## 1. How coins work today (READ)
- **Faucet:** `FAUCET|wallet|amount|ts`: any amount up to **1000**, once per **3600 s per wallet name** (pets are wallets too). So the player picks the amount, and an owner with 6 pets, or many names, claims 6000+ an hour. It is not a "certain reward".
- **Mining:** every block pays **50** coins (halving every 1000 blocks, supply cap 21,000,000) to the block's miner, and the only miner is the bot, name `steward`: **no mined coin ever reaches a player.** Difficulty is 2 hex zeros (about 256 hashes, 8 ms): not real work. Player mining in the page was switched off today for that reason.
- **Sinks and prizes:** food, drills, items, upgrades and arena rake flow into the ranch pool `_ranch`; ranked-fight prizes are paid from it (`min(prize, pool)`), so prizes shrink when the pool is empty.
Consequence: today the whole economy is the faucet. The faucet is the only source, so it is both too generous (amount chosen by the player, multiplied by names) and too important.

## 2. The design (PROPOSAL, with the numbers to confirm)
### 2.1 Faucet: a fixed hourly reward per KEY
- Row `CLAIM|name|ts` (replaces FAUCET): the reward is fixed by the rules, **100 coins per hour per signing key** (not per name or pet). Cooldown is kept by the signer's public key, so extra names and pets do not multiply it. 100 coins = 20 breads or 10 drills: a day of play, not a fortune.
- Sybil (many keys) is not prevented, only made tedious: the claim row must carry a small proof of work (sha256 of the row with 4 hex zeros, about 1 s in the page), so scripting thousands of claims costs real time. Honest limit: a determined player with many keys still farms; the coin supply stays capped by the hourly limit per key.
### 2.2 Real mining
- A player mines a **whole block** in the page (a Web Worker, so the page stays usable): `BLOCK|index|prev|nonce|hash|ts|miner|rows` with the same SHA-256 rule as today, but a real difficulty: **5 hex zeros** (about 1 million hashes: roughly 5 to 15 s per core in JS, more on a phone). The block may carry the miner's own signed rows.
- Submitting: the block line goes into a `tx` issue like rows do. The bot appends it iff it extends the **current tip** (`prev` matches), meets the difficulty and every row is valid; otherwise it answers "stale: Sync and mine again". **The reward (50 coins, halving) goes to the block's miner name.** The bot's own blocks (rows from other issues) also have to meet the difficulty (cheap in node).
- Races are real: with a 1 to 3 minute delay between a block and the site showing it, two miners often solve the same tip; the first the bot processes wins, the other re-mines. That is normal for a small network.
- **Difficulty schedule is part of the world**, so old blocks stay valid: a policy row in a new genesis, `POW|<zeros>`. The live world has only test data; a **new world (new genesis, `tearit-ranch-two`) is the clean way** (DECISION 1).
- Needs: `chain.js` (`zerosAt`, block-submission path in `applyRows`/steward), the C twin (same rule, parity case), a miner Worker + UI, tests (valid block accepted; stale, low-work, wrong reward, forged rows refused; sabotage), help text.
### 2.3 Heads / tails game (a faucet-style bet)
- Rows: `BET|pet|side|amount|owner|ts` with side `h` or `t`. The stake leaves the pet at once. It is resolved **by the chain itself when block `i+2` is verified** (i = the block that holds the bet): outcome = parity of the first hex digit pair of that block's hash. Win: the pet gets its stake back plus an equal amount **from the ranch pool** (capped by what the pool holds); lose: the stake goes to the pool.
- Limits (PROPOSAL): one open bet per pet, stake 1 to **50** coins, at most 10 percent of the pool per bet; the page shows "waiting for the result block".
- **Fairness, stated honestly:** the player cannot know block `i+2` when betting, and while only the bot mines it cannot be ground. Once players mine real blocks, the miner of block `i+2` could grind nonces to flip a bet it also made; the cost is a mining reward (50) against a stake of at most 50, so the expected gain is small, but it is not zero. A commit-reveal variant removes this at the price of a second row per bet.
- Needs: `chain.js` + C twin (`BET` rule and the deferred resolution replayed from the ledger, no stored state: **the ledger decides**), a Bet page or ranch card, tests (win and lose both happen over many seeds; stake and pool accounting conserve coins; cap; one open bet).
### 2.4 Store
- PROPOSAL, first slice: a **Store page** that lists everything buyable (food, items, gym and barn upgrades) with prices from `RANCH`, one button each for the selected pet: no new chain rows, it uses `FEED`, `BUYITEM`, `UPGRADE`. Second slice (later): **player shops**: an owner lists an item for sale (new rows `STOCK`/`SELL`), like the pet market.
### 2.5 Auction
- PROPOSAL: pets by auction, **time measured in blocks, not clocks**: `AUCTION|pet|start price|reserve|end height|owner|ts`, `BID|auction|amount|bidder pet|owner|ts` (the bid is escrowed from the bidder pet, the previous bid is refunded when outbid), and the chain settles it when block `end height` is verified (highest bid wins; below the reserve the pet stays). The house Teropoly auctions (M7) are the reference for the rules. The market stays for fixed-price sales.

## 3. Design-choice test (D201, to be logged when built)
One authority per fact: the chain; the pool, bets and auctions are derived on replay. Modular: each feature is a rule in `chain.js` with a C twin and a parity case; the page only draws. Scalable: bets and auctions resolve on block height, no timers, no server. Long term: real mining makes the steward optional later. House shapes: rows + harness cases that can fail.

## 4. Decisions for the owner
1. **New world?** Real mining and the difficulty schedule are cleanest as a new genesis (`tearit-ranch-two`); the current world (test names and pets only) would be left behind. Recommended: yes.
2. **Faucet numbers:** 100 coins per hour per key (recommended), with a small proof of work per claim.
3. **Mining numbers:** 5 zeros (about 5 to 15 s per block per core), reward 50 halving every 1000 blocks (as today), supply cap unchanged.
4. **Heads/tails:** win pays the stake again from the ranch pool, stake 1 to 50, one open bet per pet (recommended), result from block `i+2`.
5. **Store and auction:** store page first (no chain change), auctions in blocks as above.

## 5. Order of work (each with a harness case that can fail, parity in C, a photo, a live proof)
1. Store page (no rules). 2. Faucet to `CLAIM`. 3. Heads/tails. 4. Real mining (new world). 5. Auction. Each step: JS + C twin + `tear_offline_signed`-style parity fixtures, Help rules generated from the data, the live proof extended.
