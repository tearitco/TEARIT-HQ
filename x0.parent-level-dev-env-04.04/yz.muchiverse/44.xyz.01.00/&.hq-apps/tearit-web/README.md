**[Play it in your browser: https://tearitco.github.io/tearit-web/](https://tearitco.github.io/tearit-web/)**  ([the ranch](https://tearitco.github.io/tearit-web/ranch.html) · [the chain explorer](https://tearitco.github.io/tearit-web/chain.html))

# TEAR-IT Ranch (tearit web chain, experimental, not shipped)
A Monster-Rancher-style pet game that runs from static files (GitHub Pages) on a blockchain you keep in your browser.
- **Hatch** a pet from your own words (the same words always hatch the same pet, one of ten elements), or **upload** a save/world, or fetch the published one.
- The **pet is the wallet**: faucet and mining pay it, food, drills, upgrades and cup entries are paid from it. Feed, train, rest, fight the ranked AI ladder (E to S, beat the rank below to open the next) and other pets, buy and use items, upgrade the gym and barn, walk it around the 12x8 ranch grid (2D or 3D view, up to six pets out at once), freeze it, list it on the market, trade it. Every action is a row; the page re-checks every block with the same rules the C tools use.
- Pages: `docs/index.html` (landing), `docs/ranch.html` (the game), `docs/chain.html` (explorer, coins, messages, install). Rules: `docs/chain.js` (ONE pure ES5 file, graded by the house harness case `web_chain`). Art: placeholder (our own art comes later).
- Submit without a server: an issue labelled `tx` with rows, one per line (`TX|`, `MSG|`, `FAUCET|`, `PET|`, `FEED|`, `TRAIN|`, `REST|`, `COMPETE|`, `UPGRADE|`, `FREEZE|`, `THAW|`, `TRANSFER|`); the steward workflow verifies each and mines one block into `docs/chain/latest.txt`.
- Install the house: `curl -fsSL https://raw.githubusercontent.com/tearitco/tearit-install/main/install.sh | sh -s -- tearit-hq`

## Wallets, keys and the shared world (2026-11-30)
The world is ONE chain, `docs/chain/latest.txt`, kept in this repo and served by GitHub Pages: anyone can pull it, nobody needs to know anybody.
- **Your wallet is a key.** The home page makes an Ed25519 key in your browser and hands you an **encrypted key file** (passphrase-protected). Keep it: **if you lose it, you lose the wallet and its pets; nobody can restore it.** Your name is bound to your key by a signed `KEY` row (first claim of a name wins).
- **Every row is signed.** The chain starts with `SIGNING|1|<world salt>`; after that it accepts only `SIGNED|<pubkey>|<nonce>|<signature>|<row>`. Only the holder of an owner's key can move that owner's pets or spend that owner's coins. A file you upload can show you a world; it can never make you an owner.
- **Sync, then Submit.** *Sync* pulls the published chain and re-applies your own signed rows on top; *Submit* opens a prefilled GitHub issue (label `tx`) with them; the steward bot checks each row alone with the same `chain.js` and mines the good ones into `latest.txt`. Coins come from the Faucet (the steward mines blocks, so local mining is off).
- Rows are signed with tweetnacl (`docs/nacl-fast.js`, public domain, unchanged except its last line) and verified by the same file in the page and in the bot. Design and decisions: the house HQ-IQ-BOOK, `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`.
