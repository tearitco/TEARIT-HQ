# Token exchange between two chains, from an exchange app on the phone (design, 2026-12-11)

Status: **DESIGN ONLY.** Nothing is built. The phone chain does not exist yet. Owner's words: "id actually like to be able to exchange tokens on an exchange app between the 2 chains."

**Hard rule (owner, 2026-12-11): NO CASH EXCHANGE, EVER.** Everything here is game tokens moving between game chains. No fiat, no cash out, no real-money price. Any feature that touches cash is out of scope.

## 1. What exists (checked 2026-12-11)

| Chain | Where | Mine | Trade | Chat | Notes |
|---|---|---|---|---|---|
| **Tear-it web chain** | `&.hq-apps/tearit-web/docs/chain.js`, canonical file `docs/chain/latest.txt` | steward bot, a labelled issue mines the accepted rows into one block; reward 50 at genesis (`initial: 50`) | `TX\|from\|to\|amount\|ts\|id`, balance checked | `MSG\|from\|channel\|text\|ts` | Faucet: `FAUCET`, at most 1000 per claim, 3600 s apart per wallet. Blocks: `BLOCK\|index\|prev\|nonce\|hash\|ts\|miner\|tx_list`, SHA-256, 2 leading zeros for the web chain. Signatures are a policy row (`SIGNING\|1\|salt`). |
| **House pal-chain (C)** | `44.xyz.01.00/041.pal-chain⛓️/ops/chain_miner.c`, `sig_op` | the same block format, mined by the C miner | `TX` with `n=<nonce>\|s=<sig>` | not in the web chain | The format the web chain copies. Tear-it's `BLOCK` line says so. |
| **Phone chain** | not built. The phone repo `tsotsgames/phone` has only `docs/chain/README.md` (placeholder) | would be the same steward pattern | would reuse `TX` | would reuse `MSG` | See `PHONE-WEB-GITHUB-PAGES-AND-CHAIN-DESIGN-2026-12-11.md`. |

So: the **tear-it chain has mine, trade and chat**. The **phone does not have them yet**. The phone design says it will reuse the tear-it chain code. The pieces are there to reuse; nothing has been copied into the phone.

## 2. What the owner wants

An **exchange app** on the phone that swaps tokens of one chain for tokens of the other, e.g. tear-it coins for phone-chain coins. Still no cash.

## 3. Options

- **A. Atomic swap (hash-locked, time-locked), on both chains.** Each side locks its tokens against a hash. Revealing the secret on one chain lets the other side claim. If nobody reveals in time, both refund. No one holds the other's tokens. Needs three new row verbs on each chain: `HTLC_LOCK`, `HTLC_CLAIM` (with the preimage), `HTLC_REFUND` (after timeout). **Trust: none in a middleman.** Cost: two chains must agree on time, which is hard here (tear-it blocks come when the bot runs, not on a clock).
- **B. Notary/bot bridge.** The steward bot watches both chains and moves tokens. Simple, fast. **Trust: the bot and its key.** Single point of failure. Not recommended.
- **C. Stage 1: one-chain exchange first.** An order book on one chain (the phone chain) that swaps two token kinds that both live on it. No cross-chain trust at all. Build this first. It proves the app, the rate table and the UI.

**Recommendation: C now, then A.** Do not start with B. C is the cheap, safe first step. A is the real cross-chain design and needs the timing question answered first (section 6).

## 4. The rows (for option A, sketched; not final)

- `HTLC_LOCK|from|hash|amount|timeout_ts|id` on the chain the sender pays from.
- `HTLC_CLAIM|id|preimage` on the other chain, by whoever knows the secret. Reveals it.
- `HTLC_REFUND|id` after `timeout_ts`, by the original sender only.

Each verb is a rule. Under the house rules (`02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md`, section 17; `game-mechanics-are-events`) every rule is an op called by an event page, with its numbers in rule rows, and a harness case beside it. No rule is hard-coded in `chain.js`.

## 5. Gates before any build

1. **AGENTS.md:** a chain TX or message change needs `PAL-CHAIN-STANDARD` changed first. Read that standard and write the change before step 1 below.
2. **One chain.js.** The phone must not keep a copy that drifts from tear-it's. Publish `chain.js` from one place and pin it by hash in both repos (the same pin pattern as `bible-verses`).
3. **Signed rows.** Exchange rows must be signed (the `SIGNING` policy, `SIGNED` wrapper). An unsigned swap can be forged.
4. **No cash path.** The rate table and the swap code must have no fiat field and no export to money.

## 6. Owner decisions needed

- **X1. Which two tokens first?** Tear-it coins and phone coins, or a phone-chain token that is only earned in +fx?
- **X2. Who sets the rate?** A fixed table in a rule row (recommended for stage C), or a market of orders? A market is more fun and more work.
- **X3. Who mines the phone chain?** The steward bot in `tsotsgames/phone` (same pattern as tear-it), or nobody yet?
- **X4. Timeouts (option A).** Tear-it blocks are mined when the bot runs. A timeout in blocks would be unreliable. Use wall-clock seconds in signed rows, checked against the timestamp of the block that holds the row?
- **X5. Chat.** Is `MSG` (chat) on the tear-it chain, the phone chain, or both? Chat is cheap to share; it is the least risky thing to put on the shared chain first.
- **X6. Does +fx spend the exchanged tokens?** The earlier decision says +fx spends the faucet and reward coins. Confirm that the exchange feeds +fx too.

## 7. Design-choice test

- **One authority per fact?** Balances live in the chain rows only. The exchange app reads them and never stores a balance.
- **Modular?** One shared `chain.js`, one exchange op, one rate-table row per pair.
- **Scalable?** A third chain is one more lock/claim/refund set and one more pin, not a rewrite.
- **Long term?** Atomic swaps (A) need no trusted middleman, which fits a shared, public game better than a bot bridge (B).
- **Cost and risk.** A is the hardest. Its risk is timing (X4), so C ships first. B was rejected: a single key that can move both chains' tokens is the risk we are designing away.

## 6b. Decisions (owner, 2026-12-11: "answer by precedent or the obvious answer; prove on TSOTS first")

- **Scope:** the exchange may appear on the tear-it page (`tearit-web`) too, but **prove it on TSOTS (the phone) first**. Stage C (one chain) before stage A (two chains).
- **X1 tokens (precedent: +fx spends the faucet and reward coins):** a tear-it coin and a TSOTS coin, each issued by its own faucet and its own mined rewards. Stage C swaps the two on the phone chain.
- **X2 rate (precedent: fixed lot table and fixed pair rates in +fx):** a fixed rate table in a rule row. No order book. Numbers are placeholders until the owner sets them.
- **X3 who mines the phone chain (precedent: tear-it steward bot):** the steward bot in `tsotsgames/phone`, same pattern.
- **X4 timeouts (obvious; needed only for stage A):** wall-clock seconds in signed rows.
- **X5 chat (precedent: `MSG` lives on the chain of the app that uses it):** each chain keeps its own chat. Tear-it's `MSG` stays on tear-it; the phone gets its own.
- **X6 +fx (precedent: +fx spends faucet and reward coins):** yes, +fx also spends the exchanged TSOTS coins.

Stage C data: `phone-repo/docs/exchange/rates.txt`, rows `RATE|from|to|per|ts`, placeholders only. No cash, no fiat field, no withdrawal.

## 6c. The exchange on +phone (owner, 2026-12-11: "should work on +phone too, by fetching chain or something")

Decision (precedent: the web page reads `docs/chain/latest.txt`; the phone reads the same file):

- **Read, do not copy.** The +phone exchange app fetches each chain's canonical `latest.txt` by URL (the GitHub Pages copy for the phone chain; the tear-it copy for tear-it). Balances and the rate table come from that file only. Nothing is stored as a balance on the phone (no ghost data).
- **Verify before use.** The fetched file runs through the same verifier as the page (`chain.js`, the QuickJS runner the `web_chain` harness already uses). A file that fails the check is refused and the app shows "chain not verified", never a balance.
- **Cache is a projection.** The last good copy is kept in the instance folder with its fetch time. It is deleted and re-fetched at will; the screen shows "as of <time>" when it is old.
- **Trades are rows, not writes.** The phone builds the signed row and queues it, exactly like the page's pending list. Submitting is the issue route (steward). The phone never writes to a chain directly.
- **Keys are the gap.** The phone has no key yet. Stage C on +phone starts read-only (rates, balances, pending preview). Trading on +phone waits for the key-file step (D200 section 2.4, not built).
- **Gates:** `PAL-CHAIN-STANDARD` first (AGENTS.md); one shared `chain.js`, pinned by hash in the phone app; a harness case that fetches a saved copy (never the network): a good file shows balances, a tampered file is refused.
- **Cost:** one small GET every five minutes while the exchange window is open, none while it is closed.

## 6d. Findings before building the +phone read (2026-12-11)

- **Same chain on +phone (owner):** the phone reads the tear-it chain, served at `https://tearitco.github.io/tearit-web/chain/latest.txt` (HTTP 200 on 2026-12-11, 25,874 bytes, 43 blocks, `SIGNING|1|tearit-ranch-one`).
- **The live chain is signed.** Its rows are `SIGNED` wrappers (69), with 15 `KEY` rows, 4 `FAUCET`, 8 `MSG`, 2 `CLAIM`. A balance that ignores signatures can be forged, so the +phone read must verify signatures, not only hashes.
- **The verifier is JavaScript.** The browser side is `chain.js`. The house C pal-chain has hashing (`sha256_hex`) and a signature check (`sig_verify`, which calls the sig helper), but no web-chain verifier. A C verifier must match `chain.js` exactly and be tested against it.
- **The local copy is stale.** `44.xyz.01.00/&.hq-apps/tearit-web/docs/chain/latest.txt` is 237 bytes; the live file is 25,874 bytes. The steward updates the live copy, so the phone must read the live URL, never the local copy.
- **Trust choice (open, owner):** (a) build a C verifier with signatures, parity-tested against `chain.js` (correct, a day of work); or (b) show balances labelled UNVERIFIED for a first look (quick, but not safe to trade on). Recommendation: (a), with (b) allowed only as a clearly labelled preview.

## 6e. Trust choice decided (owner: "answer by precedent or the obvious answer"), and the first read (2026-12-11)

- **Decision: option (a), verified.** Precedent: the steward already runs the page's `chain.js` in Node (`steward.js`, `TearChain.applyRows` / `verify`). The +phone read uses the same file, the same bytes, through `TearChain.verify`. No second (C) implementation, so no drift. A C wrapper may come later, once the output matches this one row for row.
- **First read, scratch only:** `TearChain.verify` on the live file returns `ok: true`, height 43, and the signed-row check passes. It also returns balances per wallet: `tearit` 50, `steward` 2100, and a set of player wallets between 56 and 1016 (not copied here).
- **Consequence:** the +phone exchange needs Node on the machine that runs it. Node is present on this machine. If a phone machine has no Node, the exchange shows "chain not verified" and no balance, as 6c says.
- **Still not built:** the phone window, the exchange op, the harness case, the trade rows (keys, 6c), and the chain-standard change (AGENTS.md gate, needed before any write).

## 6f. BUILT (2026-12-11): the read-only exchange op, tested; not installed

- **Where:** `44.xyz.01.00/&.hq-apps/app-edit/projects/exchange/` (manifest, `ops/exchange_op.c`, `ops/verify_chain.js`, `ops/chain.js` and `ops/nacl-fast.js` copied from the page and checked byte-for-byte by the harness, `data/rates.txt`). Fixtures: `&.widgits/_shared-lib/harness/fixtures/exchange/` (a saved copy of the live chain, and a tampered copy).
- **Harness case:** `exchange_phone`, 15 of 15 PASS. A negative control (wrong height 44) FAILS as it should.
- **What it does:** `exchange_op view <chain> <rates> <view>` verifies with the page's `chain.js` under node, and writes `status|ok|refused`, height, tip, balances and rates. A tampered chain is refused with its reason and no balance. A missing node, a missing file or bad usage is refused, never a guessed balance.
- **Not done:** the screen (`screens/exchange.xhtpm`), the icon, the app check, install, relaunch and any phone window. Those need your OK. Also not done: a single shared `chain.js` pinned by hash (the harness's `cmp` check is the stopgap), and the trades (keys, 6c; the chain-standard gate, AGENTS.md).

## 8. Not built

Everything in this doc. No exchange app, no phone chain, no `HTLC_*` verb, no rate table, no mining on the phone.

## External references

- Phone web design (the phone chain, the apps): `16.game/PHONE-WEB-GITHUB-PAGES-AND-CHAIN-DESIGN-2026-12-11.md`
- Tear-it web chain design (signatures, keys, steward): `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`
- Code: `44.xyz.01.00/&.hq-apps/tearit-web/docs/chain.js`, `44.xyz.01.00/&.hq-apps/tearit-web/steward.js`
- House pal-chain: `44.xyz.01.00/041.pal-chain⛓️/ops/chain_miner.c`
- Phone repo: `github.com/tsotsgames/phone` (scaffold, `docs/chain/README.md` only)
- Rules that apply: `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md` section 17; `AGENTS.md` (texting row, the `PAL-CHAIN-STANDARD` gate)

**Live fetch tested (2026-12-13):** the installed module, run for 25 s in a scratch instance, fetched the live URL (cache 25,874 bytes, the same as the live file), verified it (status ok, height 43) and published the window rows ("Chain verified."). No module process was left running.

**Trade row proven (2026-12-13):** a signed TX on a scratch signed chain: a KEY bind, a faucet, a signed transfer (accepted: alice 400, bob 100), an overdraft and a wrong-key transfer (both refused). Harness `exchange_trade`, 5 of 5 PASS; negative control (a wrong balance) FAILS. The live chain was never written. The phone still cannot sign (keys, 6c).

**Published (2026-12-13):** the token rules (chain.js) and the Exchange card (chain.html) went to `tearitco/tearit-web` as commit `d1f7d0e` (author `tear-it`), built by Pages. Tests before publishing: a real wallet driver in headless Chrome pressed Accept in the page, 17 of 17 checks; the house wallet test 47 of 47; the house help test 76 of 76. The public help page (help.js) does not yet describe the word-duel rules, which the chain.js now carries (the owner chose to publish them with the token rules), so 6 help checks fail on the public copy only. The live chain (height 43) verifies with the published chain.js.

**Finished after publish (2026-12-13):** (1) make and cancel offers on the chain page (commit `aa0524e05` then `a07259fbe` house, `6843c4c` public): browser driver offer 13 of 13, a negative control with a wrong size fails; (2) a page selection bug fixed (menus lost their choice on every render); (3) the help page now matches the published rules (`help.js` published in `6843c4c`; help test 76 of 76 on the public folder, wallet test 47 of 47); (4) the arena FILL path is covered by the C parity case `tear_offline` (152 of 152, run after the C token change). Accept driver 17 of 17 on the public folder. Still NOT done: trading from the phone (it needs phone keys, 6c); the arena and other pages were not changed.

**Re-checked 2026-12-13 (this session, observed):** harness `tear_offline` 152 PASS (arena FILL included), `tear_offline_signed` 25 PASS, `exchange_token` 9, `exchange_parity` 6, `exchange_trade` 5; no FAIL rows. Accept driver negative control (a wrong balance expected): exactly the balance check fails, 16 of 17. Still open, owner decision: trades on +phone need a key file on the phone (D200 section 2.4); the phone holds no key, so it stays read-only.

**Phone key and signed trades (2026-12-13, my call under the owner's "ur call"):** the design question was where a phone's key lives. Decision: the house's own key tool, `sig_op keygen` (PKCS#8, AES-256-CBC, PBKDF2, mode 0600, the passphrase only from the environment), not a second browser-style container. Why: one authority for keys (the house standard, also used by entities), and its signatures are the same Ed25519 bytes the chain checks, so no new format. Where the file goes: outside the repo, default `~/.config/lyfedesk/keys/` (created by the owner, never by an op of ours; nothing is committed).
- BUILT and tested: `ops/trade_sign.js` (takes the key file, a chain id, a nonce and an inner row; prints one SIGNED row; uses the chain's own `canon`); `tests/sigop_trade_test.js` (a key made by sig_op, a phone-signed TX accepted, a wrong passphrase gives no row, a flipped signature is refused as "bad signature"); harness case `exchange_sigop` 6 of 6 PASS. Negative control: a wrong expected balance fails on the balance line.
- NOT built, needs the owner's OK: the phone window that asks for the passphrase and shows the signed row, the install and relaunch of the phone, and submitting a row to the public steward (an outward-facing publish; the phone never submits by itself).
- To make the key once (the owner types the passphrase, not the assistant): `mkdir -p ~/.config/lyfedesk/keys && chmod 700 ~/.config/lyfedesk/keys && SIG_PASSPHRASE=... sig_op keygen ~/.config/lyfedesk/keys/trade.key`, then give the public key to the steward as a KEY row (the name must be yours; first claim wins).

**Open offers on the phone (2026-12-13, built, read-only):** the view (`verify_chain.js`) lists each open offer from the page's own offers view (`offer|id|maker|give|left|get|getAmt|expires`), and the phone window shows it as "Offer o1 by maker: 100 TSOTS for 50 COIN (open until block 204)". Harness `exchange_offers` 8 of 8 PASS (negative control: the live-copy fixture has no offer and the check fails). `exchange_phone` 15, `exchange_sigop` 6, `exchange_trade` 5, all still PASS.
**Passphrase decision (my call, 2026-12-13):** the phone never asks for a passphrase. Phone apps have no text entry (only buttons and tabs); adding one would change the shared renderer, a house-level decision. So signing stays in a terminal (`trade_sign.js`, `SIG_PASSPHRASE` from the environment), and the phone only shows what is open. The installed copy under `plus-phone/apps/exchange` is NOT updated: install needs the owner's OK.
