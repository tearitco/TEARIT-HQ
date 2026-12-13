# PAL-CHAIN-STANDARD (drafted 2026-12-13 from the code, for the owner to approve)

**Status: DRAFT (the owner said "do it" on 2026-12-13 after this draft was offered; read as approval, and the owner may still amend it). Written because `PAL-CHAIN-STANDARD.txt` is cited by the chain ops (`041.pal-chain⛓️/ops/chain_send.c`, `chain_miner.c`, `chain_balance.c`, `chain_faucet.c`) but is NOT on disk anywhere in the house (searched 2026-12-13). Every rule below was read from the code or the web chain code, with the source named. Nothing here changes behaviour. The owner approves it, and the approval becomes the standard.**

The two chains covered: the **house pal-chain** (C, `041.pal-chain⛓️`) and the **web chain** (JavaScript, `&.hq-apps/tearit-web/docs/chain.js`). They share one block format and one hash. They differ in difficulty, signing and faucet (section 7).

## 1. Blocks (both chains)

- One block per line: `BLOCK|index|prev|nonce|hash|timestamp|miner|tx_list` (`chain_balance.c` 141; `chain.js` header).
- `tx_list` is the rows of the block joined by `;`.
- **Hash** = SHA-256 of `index|prev|nonce|tx_list` (`chain_miner.c` 530-531; `chain.js` verify()). Timestamp and miner are not hashed.
- **Proof of work:** the hash must start with `zeros` hex `0` characters. Pal: default 5 (`DIFFICULTY_HEX_ZEROS`, env `CHAIN_DIFFICULTY_HEX_ZEROS`). Web: 2.
- **Block 0** has `prev` = 64 zeros.
- **Chain id** = the hash of block 0 (`chainId` in `chain.js`). A signature is bound to it.

## 2. Transactions and the ledger (sec. 2-3 of the cited standard)

- A transaction row: `TX|from|to|amount|timestamp|tx_id` (`chain_balance.c` 143, 204). `tx_id` is a local dedup key, not a signature (`chain_send.c` 9-11).
- **Balances are derived, never trusted.** `chain_balance` replays the blocks from the wallet's last processed block. A cached balance is an optimisation and can be reset to force a full replay (`chain_balance.c` 1-10).
- **Coins are integers**, in millicones on the pal chain (`INITIAL_REWARD_MILLICONES 10500`). The web chain uses whole coins (`initial 50` in the steward).
- A send checks the sender's current derived balance first (`chain_send.c`).

## 3. Rewards and supply (sec. 3)

- **Block reward** = `initial / 2^era`, era = `floor(index / halving_blocks)`; `halving_blocks = 1000` (`chain_miner.c` 77-83; `chain.js` 33).
- Pal: `initial 10500`. Web: the steward mines with `initial 50`; `chain.js` defaults are 10500.
- **Supply cap:** `total_supply` (web default 21,000,000). The reward is cut so the total never passes it (`chain.js` 261).
- The miner of a block is credited its reward.

## 4. Signing (sec. 7's named gap, now defined)

- **Pal chain:** unsigned by default. `chain.pdl` row `SIGNING | required | 1` makes a signature mandatory on that chain (`chain_send.c` 75). Signatures use the house `sig_op` (Ed25519).
- **Signed message** (pal and web, the same shape): `TX|<chain_id>|<from>|<to>|<amount>|<nonce>`, under the context `chain:<chain_id>` (`chain_send.c` 76).
- **Web chain:** the same message, carried in a wrapper row `SIGNED|<pubkey 64 hex>|<nonce>|<sig 128 hex>|<inner row>` (`chain.js` 81-89). A signed chain's block 0 holds `SIGNING|1|<salt>`. A chain without it is legacy.
- **Signer rule:** the signer must hold the wallet the row acts for (`chain.js` 252).

## 5. Faucet (sec. 4)

- **Pal chain:** `chain_faucet` writes a `CLAIM|wallet|amount|ts` line to `faucet_ledger.txt` (append only) and a mint line `FAUCET|wallet|amount|ts|tx_id` to `pending_tx.txt`. A cooldown in seconds and a daily cap apply. Only roots with `chain.pdl` and `FAUCET enabled = 1` have a faucet; the real `cones` root never does (`chain_faucet.c` header).
- **Web chain:** `FAUCET` row, amount 1 to 1000, at least 3600 s after the wallet's last faucet; closed from block 40 on a signed chain, where `CLAIM` takes over (`chain.js` 257, 255).

## 6. Chains and roots

- A chain is a project root: `chains/<chain_id>/` with `data/`, `wallets/`, `net/`, `chain.pdl`. The chain id is `[a-z0-9_-]`, max 48, and `cones` is reserved for the real chain (`chain_new.c` header).
- Creating a chain never overwrites an existing one.

## 7. Where the two chains differ

| | Pal chain (C) | Web chain (JS) |
|---|---|---|
| Difficulty | 5 hex zeros by default | 2 zeros |
| Signing | optional, `SIGNING` row in `chain.pdl` | in the chain, `SIGNING|1|salt` in block 0, `SIGNED` wrapper |
| Faucet | `CLAIM` ledger plus `FAUCET` mint, daily cap | `FAUCET` row, 1000 cap, 3600 s gap, closed at block 40 when signed |
| Game verbs | none | pets, arenas, auctions (in `chain.js`) |

The block format, the hash preimage and the signed-message shape are the same on both. That is why one verifier can serve both.

## 8. Rules this standard gives to the phone exchange (the trade gate)

- **A trade is an existing `TX` row, wrapped in `SIGNED` on a signed chain.** It adds no new verb and changes no row format. So the AGENTS.md gate ("a chain TX change needs PAL-CHAIN-STANDARD changed first") is met by this document: no format changes, only the approval of this standard.
- A trade must be submitted through the steward (web) or `chain_send` (pal), never written by the phone (`PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md` 6c).
- Keys: the phone has none yet (6c). Trades on the phone wait for the key-file step.

## 9. Open items (for the owner)

- Approve or amend this draft. Once approved, put it at `02-architecture/PAL-CHAIN-STANDARD.md` (or keep the `-2026-12-13` file and point the code comments to it).
- The pal chain's `sig_op` needs a fixed name for the signed-message context on every chain (today: `chain:<chain_id>`, same on both).
- Difficulty (pal 5 vs web 2) is not unified. Both are per-chain config today; keep it that way unless the owner says otherwise.
- The web chain's game verbs have no pal counterpart. Whether pal gets them is open.

## 10. DRAFT AMENDMENT: tokens and swaps (owner said "sounds fine" on 2026-12-13; the draft is not yet code)

**Why:** the chain has one coin, so a swap of TEAR for TSOTS needs a token kind on the row. The existing `TX` row stays exactly as it is and keeps meaning the one coin (legacy). Nothing in sections 1-9 changes.

**New rows (each a verb, each with checks in chain.js and the C op, each with a parity case):**

| Row | Fields | Checks |
|---|---|---|
| `TOKEN` | `TOKEN\|symbol\|issuer\|cap\|ts` | symbol `[A-Z]{3,8}`, not `COIN`; first claim wins; signed by the issuer's KEY; `cap` is a whole number, the total minted can never pass it |
| `MINT` | `MINT\|symbol\|to\|amount\|ts\|id` | signed by the token's issuer; total minted stays within `cap` |
| `XFER` | `XFER\|symbol\|from\|to\|amount\|ts\|id` | token must exist; amount a positive whole number; `from` holds it (balances are per wallet AND per token); signed by the holder of `from` |
| `OFFER` | `OFFER\|id\|maker\|give_sym\|give_amt\|get_sym\|get_amt\|ts` | signed by the maker; the maker holds `give_amt` of `give_sym` at the time of the row; the offer is reserved against the maker's balance until filled or cancelled (so a maker cannot offer the same coins twice) |
| `FILL` | `FILL\|offer_id\|taker\|amount\|ts\|id` | signed by the taker; fills part or all of an open offer, pro rata; the taker pays `get` and receives `give`, both legs in the same row, so there is no half-trade |
| `CANCEL` | `CANCEL\|offer_id\|maker\|ts` | signed by the maker; releases the reserve |

**Why an offer, not a swap of two rows:** one row, one signature, one block: an atomic trade without a second signature and without a "both legs in one block" rule. The taker's signature is the only one needed at fill time; the maker signed earlier, when the offer was made.

**Legacy and compatibility:**
- `TX` = the one coin, as today. `FAUCET` and `CLAIM` = the one coin, as today.
- A chain that has no `TOKEN` row behaves exactly as before.
- Balances are a map of wallet to token to amount. The one coin is the token named `COIN`.

**Gates (must hold before any code is merged):**
1. This amendment is approved by the owner (the draft is approved in principle; the exact checks above need the owner's sign-off).
2. Each verb lands in `chain.js` AND the C op together, with a parity case (AGENTS.md: "a rule changes in BOTH and regrade").
3. The steward accepts the new rows unchanged (it runs the same verifier).
4. The phone and page read balances per token; the Exchange window shows them.

**Open decisions (the owner's, with my recommendation):**
- **T1. Symbols:** TEAR and TSOTS, issued by which wallets? Recommendation: each token issued by its own steward key, so no one issuer can mint the other's token.
- **T2. Caps:** recommendation: a cap is set in the `TOKEN` row, never raised later.
- **T3. Offers expire?** Recommendation: yes, by block index, so a stale offer can't hold coins forever.
- **T4. Rates:** the offer sets the rate, so the fixed table in `rates.txt` becomes a suggestion only. Recommendation: keep the table as the default offer the page shows.

**Not built:** all of section 10. Nothing in this section is live.

**Status (2026-12-13):** the web-side verifier (`tearit-web/docs/chain.js`) implements TOKEN, MINT, XFER, OFFER, ACCEPT and CANCEL, with the defaults T1-T4 (offer TTL 200 blocks; caps set in TOKEN; issuers are KEY names). Proof: `exchange_token` 9 of 9 PASS, negative control FAILS. Balances on the live chain are unchanged (height 43). NOT YET: the C op (`tear_chain_op.c`) parity case, which the gate in this section requires before merge; the page UI; publishing to tearitco/tearit-web. The verb is ACCEPT, not FILL, because FILL is the arena verb.

**Status update (2026-12-13, later):** the C op (`tear-offline/ops/tear_chain_op.c`) now implements the same token rules, the offer TTL (`--offer-ttl`, default 200), and a `tokens` command. The gate is met: harness `exchange_parity` 6 of 6 PASS (C and chain.js agree on the token state, coin balances and each refusal); a negative control FAILS; the existing `tear_offline` (152) and `tear_offline_signed` (25) parity cases still pass. STILL OPEN: the page UI (an accept button) and publishing to tearitco/tearit-web.
