# The shared chain: rules, in one readme (2026-12-11)

**Source of truth:** `44.xyz.01.00/&.hq-apps/tearit-web/docs/chain.js` (the page, the steward and the phone all run this one file). If this readme and the code disagree, the code wins; fix the readme in the same commit.

**Live chain:** `https://tearitco.github.io/tearit-web/chain/latest.txt` (43 blocks on 2026-12-11, signed, policy `SIGNING|1|tearit-ranch-one`). The local `docs/chain/latest.txt` is stale; use the live URL.

**Who runs it:** the browser (tear-it page), the steward bot (`steward.js`, on a labelled GitHub issue), and the +phone Exchange window (read only, through `exchange_op`, see `PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md`).

## 1. Blocks

- One block per line: `BLOCK|index|prev|nonce|hash|timestamp|miner|tx_list`.
- `tx_list` is rows joined by `;`.
- **Hash:** SHA-256 of `index|prev|nonce|tx_list`. The timestamp and miner are NOT in the hash.
- **Checks, in order, for every block:** index matches its position; `prev` is the previous block's hash (block 0 uses 64 zeros); the hash recomputes; the hash has at least `zeros` leading `0` characters.
- **Chain id** = the hash of block 0. A signature made for one chain is dead on another (see section 4).

## 2. Difficulty and the fork rule

- Web chain: `zeros = 2`. The steward mines with `initial: 50`.
- **Work** per block = `16^zeros`.
- **Fork rule (merge):** both copies are fully verified; the valid copy with the most total work wins; a tie keeps the first copy given.

## 3. Coins: rewards and supply

- **Reward per block:** `initial / 2^era`, where `era = floor(index / halving)`. Defaults: `initial 10500`, `halving 1000`. The steward's chain uses `initial 50`.
- After era 40 the reward is 0.
- **Supply cap:** 21,000,000 by default; the reward is cut so the total never passes the cap.
- The miner of each block gets that block's reward.

## 4. Signing (on a signed chain)

- A chain is **signed** when its block 0 starts with `SIGNING|1|<world salt>` (the salt is 4 to 40 characters from `a-z 0-9 _ -`). Without that row the chain is **legacy** and no signature is checked.
- **Signed row:** `SIGNED|<pubkey 64 hex>|<nonce>|<sig 128 hex>|<inner row>`. The pubkey and signature are Ed25519 (tweetnacl-fast, the same primitive as the house `sig_op`).
- **Signed message:** `chain:<chain_id>` + a NUL byte + the inner row with the chain id inserted after its verb and the nonce appended at the end. Example for a TX: the inner row `TX|from|to|amount|ts|id` is signed as `chain:<id>\0TX|<id>|from|to|amount|ts|id|<nonce>`.
- **KEY row:** `KEY|<name>|<pubkey>|<ts>`, signed by that same key. Names: 1 to 24 characters from `a-z 0-9 _ -`, not starting with `_`. **First claim wins**: a name already bound to a key cannot be claimed again.
- **Actor rule:** the signer must hold the wallet the row acts for. For `TX`, `MSG`, `FAUCET` and `CLAIM` that wallet is the second field; for ranch rows it is the owner field. A pet wallet is held by its owner's key.

## 5. Rows

| Row | Fields | Checks |
|---|---|---|
| `TX` | `TX\|from\|to\|amount\|ts\|id` | amount is a positive whole number; `from` has the balance; moves coins to `to` |
| `MSG` | `MSG\|from\|channel\|text\|ts` | exactly 5 fields; stored as a social row, no coins |
| `FAUCET` | `FAUCET\|wallet\|amount\|ts` | amount 1 to 1000 (`faucetMax`); at least 3600 s (`faucetGap`) after the wallet's last faucet; **on a signed chain the faucet is closed from block 40** (use `CLAIM`) |
| `CLAIM` | `CLAIM\|wallet\|ct\|proof` | `ct` and `proof` are whole numbers up to 12 digits; the proof must make `sha256('claim\|wallet\|ct\|proof')` start with 4 zeros (`claimZeros`); at least 3600 s after the wallet's last claim; pays 100 (`claim`) |
| `KEY` | `KEY\|name\|pubkey\|ts` | signed by its own key; name rules above; first claim wins |
| `SIGNING` | `SIGNING\|1\|salt` | only the first row of block 0 |
| `SIGNED` | see section 4 | never wraps `SIGNED`, `SIGNING` or `KEY` |

**Game verbs** (`PET`, `FEED`, `TRAIN`, `REST`, `COMPETE`, `UPGRADE`, `FREEZE`, `THAW`, `TRANSFER`, `LIST`, `UNLIST`, `BUY`, `BUYITEM`, `USEITEM`, `GIVEITEM`, `CHALLENGE`, `MOVE`, `ARENA`, `JOIN`, `LEAVE`, `FIGHT`, `FILL`, `WOPT`, `AUCTION`, `BID`, `TEACH`): the rules are in `chain.js` (pets, arenas, auctions). They are not summarised here.

## 6. The steward (how new rows get on the chain)

- A GitHub issue with the label carries up to 20 rows in its body.
- The steward runs `applyRows` on the live chain: each row is tried alone, the accepted ones are mined into one block with `zeros 2` and `initial 50`, and `latest.txt` is rewritten.
- `steward.js --new-world <salt>` writes a new signed genesis (refuses to replace a chain unless forced).

## 7. What the +phone reads (Exchange window)

- It fetches the live URL above every 300 seconds and keeps the last good copy if the fetch fails.
- `exchange_op view` runs `TearChain.verify` (the same `chain.js`, under Node) on the copy. A failed check shows **"Chain NOT verified: <reason>"** and **no balances**.
- Balances and rates are read from the verified file only. Rates come from `data/rates.txt` (placeholders; stage C).
- The phone never writes a chain row. Trades are not built (they need keys and the `PAL-CHAIN-STANDARD` change first).

## 8. Known limits (not built)

- Name squatting beyond first claim (reserved names, fees) is not decided.
- Rate limits per key for the steward are not built.
- The web-key to house `sig_op` key-file conversion is not built.
- The phone needs Node on the machine that runs it.
- Two copies of `chain.js` exist (page and phone). The phone copy is checked byte for byte by the harness until one pinned shared file exists.

## External references

- Design, signatures and keys: `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md` (D200)
- Economy and game rules: `16.game/TEAR-IT-WEB-ECONOMY-MINING-FAUCET-COINFLIP-STORE-AUCTION-DESIGN-2026-11-30.md`
- Phone exchange: `16.game/PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md`
- Phone web: `16.game/PHONE-WEB-GITHUB-PAGES-AND-CHAIN-DESIGN-2026-12-11.md`
- Code: `44.xyz.01.00/&.hq-apps/tearit-web/docs/chain.js`, `steward.js`; exchange op `44.xyz.01.00/&.hq-apps/app-edit/projects/exchange/ops/`
