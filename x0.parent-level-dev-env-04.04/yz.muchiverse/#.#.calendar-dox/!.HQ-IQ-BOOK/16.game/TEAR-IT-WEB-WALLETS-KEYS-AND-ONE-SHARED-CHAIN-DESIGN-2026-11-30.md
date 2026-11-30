# TEAR-IT web chain: wallets, keys and one shared chain (design, 2026-11-30)

Status 2026-11-30 (click-through, RAN in real headless Chrome through a driver page with the pages in iframes): ranch (Rest, Feed, Train, List), market (Take off the market), arena (Open, Join, Fill, FIGHT), chain (Post, Send) all run through signing with 0 JS errors and the final chain verifies as signed; the ranch's faucet refusal (cooldown) and the arena order are game rules, not bugs. FIXED because of it: the ranch's "Mine a block" minted coins in a local block that the shared chain can never hold (a spend of them would be refused after Sync); `act()` now refuses an empty block in the shared world and points to the Faucet (guarded by `web_wallet`, 31 assertions). NOT done: a human clicking, the key file download, the GitHub Action running the new steward on a real issue.

Status 2026-11-30 (later): **step 5 BUILT: the C twin** `tear_chain_op.c` verifies SIGNED rows (OpenSSL Ed25519, same canonical message, nonce set, KEY names, SIGNING policy, merge guards, `--initial N`, `apply` takes SIGNED rows); harness `tear_offline_signed` 25 pass (C and JS give the same verdict on 18 fixture chains; the pre-patch binary fails 23 of 25), legacy `tear_offline` 152, `tear_on` 114, `web_chain` 15 unchanged. Still NOT done: the tear-on driver and tear-off window signing with a key (they keep their own legacy local chains, where nothing changes; signing there needs the owner's decision where the key file lives).

Status 2026-11-30 (night): **step 3 BUILT too** (`wallet.js`: Ed25519 key in the page, PBKDF2 + AES-GCM encrypted key file, unlock per tab; `app.js`: `act()` signs every row, `owner()` = the name bound to YOUR key, Sync = pull the published chain and re-apply my pending signed rows, Submit = prefilled GitHub issues, wallet panel on the landing page; the `setOwner` upload takeover is deleted). Evidence: harness `web_wallet` 9 pass (30 assertions over four fake browsers + two sabotage cases), `web_chain_signed` 12 pass, legacy `web_chain` passes; real Chrome screenshots of the fresh-visitor and after-create-claim-hatch landing page. NOT verified in a real browser: the ranch, market, arena and chain pages after signing (they call `TA.act` and compile, but nobody clicked through them), a human clicking the wallet buttons, the download of the key file. Known gap: the ranch's "mine a block" button mints coins in a LOCAL block, which can never be submitted (the shared chain is mined by the steward; use the FAUCET row); the steward now verifies with the page's cfg (`initial 50`), it used the library default 10500 before. Steps 4 (publish a signed genesis: `node steward.js --new-world <salt>`, needs the owner's OK to push) and 5 (C twin) are NOT BUILT.

Earlier status: **steps 1 and 2 BUILT and tested** (`chain.js`, vendored `docs/nacl-fast.js`, `steward.js`, harness `web_chain_signed` 12 pass incl. sabotage; legacy `web_chain` still passes); steps 3 to 5 (page, new genesis published, C twin) NOT BUILT. Corrections found by building: (a) block hashes cover only `index|prev|nonce|tx_list`, so two genesis blocks with the same rows are the SAME chain id: the policy row is `SIGNING|1|<world salt>` (a-z 0-9 _ - , 4 to 40) and the salt makes the id unique (the control that caught it: a signature for "another chain" verified); (b) the signed message is `<VERB>|<chain id>|<rest of the inner row incl. ts>|<nonce>` under context `chain:<chain id>`, i.e. the WHOLE row (ts and id included), not the shorter `TX|chain|from|to|amount|nonce` of `chain_send`; the primitive and context are the same, so `sig_op verify` accepts it (RAN both directions).

Original status: DESIGN ONLY, nothing built. Labels: RAN = I ran it today; READ = read in code; NOT BUILT = no. Paths from the house `H` = `.../yz.muchiverse/44.xyz.01.00`; web files in `H/&.hq-apps/tearit-web/docs/`.
Owner, 2026-11-30: "anyone who uploads to blockchain has ownership of that chain and its pets ... no wallets / public private key gen on the page ... it should map to our own blockchain's in-house data format"; "owner name seems to be whoever uploads the blockchain, this doesn't allow multiplayer. also can't the blockchain be stored in a cdn or repo so people can pull it without needing to know the other person?"

## 1. What is wrong (investigation)

| # | Finding | Evidence |
|---|---|---|
| 1 | **An owner is a typed word, never proven.** Every ranch row ends `...|owner|ts`; the verifier only checks that string equals the pet's recorded owner. | READ `chain.js` `ranch()` ("not the owner of" = string compare). **RAN** scratch demo (`/home/no/tearit-scratch/exploit-demo.js`, runs the repo's own `chain.js`): control `FEED|rex|bread|bob` refused ("not the owner of rex"); attack `TRANSFER|rex|mallory|alice` (naming alice, no signature) ACCEPTED, `rex.owner` became `mallory`. |
| 2 | **Coins are open too.** `TX|from|to|amount` is checked for balance only; nothing ties `from` to anyone. Anyone can spend any wallet's coins. | READ `chain.js` verify loop (`f[0] === 'TX'`: amount and balance checks only). |
| 3 | **Upload makes you the owner.** After any upload the landing page does `TA.setOwner(<owner of the first pet in the file>)`. | READ `index.html` function `took()`. This is the behaviour the owner saw. |
| 4 | **The fork rule lets a stranger replace your world.** `merge` keeps the copy with the most work; difficulty is 2 hex zeros, so five blocks cost 8 ms. | **RAN** same demo: a 5-block chain from `mallory` beat alice's 1-block chain ("more work") and alice's pet vanished from the merged copy. |
| 5 | **There is no shared world in play.** The published chain exists (`https://tearitco.github.io/tearit-web/chain/latest.txt`, HTTP 200, 1 genesis block, 0 pets, RAN) and the steward bot mines issue rows into it, but every button on the ranch calls `TA.act`, which mines into the browser's own `localStorage` copy. Two players are two private chains; the only way to meet is to swap files, and see 3 and 4. | READ `app.js` `act()`, `steward.yml`, `steward.js`. |
| 6 | No keypair or wallet exists in the web page. The house has them: `sig_op` (Ed25519, OpenSSL), `chain_create_wallet` (`pubkey=` line), `chain_send` (signed TX, nonce, replay refusal), harness `chain_signed`, `sig_op`. | READ `&.widgits/_shared-lib/ops/sig_op.c`, `041.pal-chain/ops/chain_send.c`. |

Not a bug in itself: the pet being the wallet (`bal[petName]`). It is the authority question that is missing: WHO may move a pet's coins.

## 2. The design

**Principle: a row is valid because of a signature, not because of where the file came from.** Then moving files around (upload, CDN, a friend's save) can never grant authority, and the "most work wins" fork rule stops being an ownership question.

### 2.1 Identity (owner decision 2026-11-30: names bound to keys)
* A wallet is an **Ed25519 keypair** made in the page (Web Crypto `generateKey` where the browser has Ed25519, else the vendored pure-JS fallback, see 2.5). The 64-hex public key is the identity; the readable owner name is a **claim** on it.
* Row `KEY|name|pubkey|ts`, signed by that key (proof of possession). **First claim of a name wins** on a chain; a second claim of the same name (different key) is refused. A key may hold several names (one per ranch).
* From then on, every row whose actor is `name` must be signed by the key bound to `name`. **Actor table** (`actor(row)`; one function, one authority): ranch rows = the second-last field (the owner); `TX` and `FAUCET` and `MSG` = the `from` wallet (a name, or a pet whose owner is the signer); `BUY` = the buyer owner field; `ARENA`/`JOIN`/`LEAVE`/`FILL`/`FIGHT` = their owner field. A row whose actor has no key bound is refused on a signed chain.

### 2.2 Signature format = the in-house format (owner: "map to our own blockchain's data format")
* Same primitive as `chain_send`/`sig_op`: **Ed25519, signed bytes `<context> 0x00 <message>`, context `chain:<chain_id>`**, nonce per signer, replay refused. `chain_id` = the hash of block 0 (so a signature on one chain is dead on another).
* The C chain appends `n=<nonce>|s=<sig>` to a TX line. Web rows have a fixed shape (`owner` is second-last), so appending would break them; the web chain therefore uses a **wrapper row** `SIGNED|<pubkey64>|<nonce>|<sig128>|<inner row, pipes kept>`. The signed MESSAGE is the same text the C chain signs for a TX (`TX|<chain_id>|<from>|<to>|<amount>|<nonce>`) and, for every other verb, `<VERB>|<chain_id>|<inner fields after the verb>|<nonce>`. So a TX signed in the browser verifies under `sig_op verify` and the reverse (acceptance test below), which is the "maps to our format" proof.
* Policy row = the FIRST row of block 0: `SIGNING|1|<world salt>`. A chain without it is **legacy** (today's unsigned chains). Policy is read from the chain itself, never from a page flag.

### 2.3 One shared chain, many players (the multiplayer half)
* **Canonical chain = `docs/chain/latest.txt` in the repo, served by Pages/CDN.** Anyone pulls it by URL; nobody needs to know anybody (owner's question: yes, that is already where it lives; the page just does not use it).
* The page keeps a **pending list of signed rows** (never private-chain blocks). **Sync** = pull the CDN copy, drop pending rows the chain already contains (match by `<pubkey,nonce>`), re-check the rest against the new tip, show what is left.
* **Submit** = a prefilled GitHub issue link (`/issues/new?labels=tx&title=...&body=<rows>`, a few rows fit the URL limit): the existing steward workflow verifies each row ALONE with the same `chain.js`, mines the good ones into one block, rewrites `latest.txt`. No server, no secrets in the browser. (Direct write by the page is NOT planned: it would need a token in the page.)
* **Offline / solo play stays**: rows are applied to a local working copy so the ranch reacts at once; they are the same signed rows, so they can be submitted later. Hatching before you have synced is allowed but the name can lose the race (first KEY claim on the shared chain wins; the page says so).
* **Upload/import stops being a takeover.** Because rows are self-authenticating, "import a friend's save" = read the world to visit it, or lift its signed rows that the shared chain lacks and add them to pending. It never replaces your chain and `setOwner` after upload is deleted. `merge` keeps the most-work rule only between two chains that share block 0 and have the SAME `SIGNING` policy; a signed chain never accepts an unsigned one (**downgrade guard**), and a chain with a different block 0 is a different world (visit, never merge).

### 2.4 Key handling in the page (owner decision: passphrase-encrypted file you download)
Generate in the page, show the public key and a **download of the encrypted private key file** (PBKDF2 + AES-GCM via Web Crypto, passphrase typed by the user, never stored). The key lives in `localStorage` only in that encrypted form and is unlocked per visit. **Losing the file loses the wallet** (stated on the page); recovery stays the dispute backstop (GAMES-AS-PACKAGES section 19, "coins are refunded if stolen"). Import = load the file + passphrase. The private key is never put into a row, an issue, the chain, a URL, or a log.
House copy: an entity's key file is `sig_op keygen` output (PKCS#8 PEM). The web key file is a DIFFERENT container (WebCrypto cannot read OpenSSL PEM with PBES2 reliably); conversion is one documented step, NOT BUILT. The public key and signatures are byte-identical formats.

### 2.5 Crypto code
Do not write Ed25519 ourselves. Verification must run in the same pure ES5 file the house JS runner (`web_chain` harness, QuickJS) and the steward (node) execute, so a **vendored tweetnacl-fast** (public domain, one file `docs/nacl.js`, hash pinned in the README) is used for verify and as the keygen/sign fallback where `crypto.subtle` lacks Ed25519. `chain.js` stays pure; `app.js` does the key storage and the page UI. The C twin `tear_chain_op.c` verifies by fork+exec of `sig_op verify` (the house pattern in `chain_send.c`), same canonical messages.

## 3. Build order, each step with a test that can fail

1. **Vendor + canonical message** (`nacl.js`, `canon(row)`): cross-check against `sig_op` both ways (browser-signed verifies in OpenSSL, OpenSSL-signed verifies in JS); a flipped byte, another chain id, another amount, a short signature each fail. Harness: extend `web_chain`.
2. **`KEY` rows, `SIGNED` wrapper, `actor()`, `SIGNING|1`, nonce replay** in `chain.js` and the steward. Negative tests = today's attack, now refused: `TRANSFER` naming alice without alice's key (the RAN demo above becomes a harness case that must FAIL on the old code and PASS refused on the new), `TX` from someone else's wallet, a replayed nonce, a name stolen by a second KEY row, an unsigned row on a signed chain, the downgrade merge.
3. **Page**: wallet panel (create, download, import, lock), sign every action, pending list, Sync, Submit; remove `setOwner` after upload. Photograph it and open the PNG.
4. **New signed genesis** published through the steward (the published chain has 0 rows, so nothing to migrate); old local saves open read-only and cannot win a merge.
5. **C parity**: `tear_chain_op.c` verifies `SIGNED` rows; `web_chain`, `tear_offline`, `tear_on` stay byte-for-byte equal (the AGENTS.md rule: a rule changes in BOTH). The tear-on driver signs through `sig_op` with the owner's key file (owner decides where it lives; section 19 of GAMES-AS-PACKAGES).

## 4. Design-choice test (five questions; log row D200)
1. **One authority per fact:** the signature plus the `KEY` row is the only proof of authority; the owner name is a label. The shared `latest.txt` is the only canonical state; the local copy is a projection plus pending rows.
2. **Modular:** `actor()` + `canon()` are two small pure functions; rule code is untouched (the wrapper is peeled before it). Crypto is a vendored file, not our code.
3. **Scalable:** the 10th player needs no coordination: pull, sign, submit. The steward is the only writer, so there are no forks to resolve for the public chain.
4. **Long term:** the same primitive as the house chain and the planned signed `TX/LOCK/PAYOUT` work (section 19), so one wallet can later move between the web chain and the house chain.
5. **House shapes:** op + data + harness case that can fail; no new `.sh`; no Python.
Cost and risk: a protocol change on an experimental chain with 0 rows (cheap now, expensive after players exist); the C twin and the tear-on driver must follow or parity breaks.

## 5. Not decided / NOT BUILT
* The `KEY` name-squatting policy beyond first-come (reserved names, a fee in pet coins).
* Where the tear-on driver's key file lives and whether pets get their own keys (section 19 open item).
* Steward abuse limits (rows per issue is already 20; rate per key is not).
* Web-key to `sig_op` key-file conversion.
* Difficulty: 2 zeros is meaningless as a fork defence; with one canonical writer it matters little, so it is left alone.
