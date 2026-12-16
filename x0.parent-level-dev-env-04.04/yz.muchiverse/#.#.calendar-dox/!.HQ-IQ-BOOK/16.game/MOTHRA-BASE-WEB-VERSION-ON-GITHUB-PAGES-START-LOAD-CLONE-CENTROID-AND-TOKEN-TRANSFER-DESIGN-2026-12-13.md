# Mothra Base on the web: a parallel HTML version in the Tear-it Ranch style, with the +fx token transfers (design, 2026-12-13)

Status: **DESIGN ONLY.** Nothing here is built, nothing is published, no repo is created, no account was written to. Labels: **SAID** (the owner) · **READ** (a house file or a command output I ran) · **DESIGN** (my recommendation, the owner decides).

## 1. What the owner asked (SAID, 2026-12-13)

- A **parallel HTML version** of the Mothra Base title screen and game, to publish at `https://github.com/jbmblockroachezinc`.
- You **start or load a game**, then **make a clone** or **go to Centroid** (the same start screen as the house: NEW CLONE, LOAD CLONE, CENTROID).
- In the **same style the Tear-it Ranch page is done** (static files, GitHub Pages, keys in the page, a chain you keep in your browser).
- Using the **same blockchain transferability that +fx has been working on** ("see that?"). Design docs of all of it **first**.
- Also said today: the house title screen is **live, real time** (frames, but real time); the geometry is the point, voxels come later.

## 2. What exists (READ)

**The house title screen (checked 2026-12-13, commits up to `11376379b`):** a page of the book `0_the_title_screen`, `mothra_base`, 192 x 160 cells, drawn from **geometry rows** (`base_geometry.pdl`, `base_vehicles.pdl`) built by `layers_op` + `geom_op`; layers switched in `base_layers.pdl`; a helicopter rotor that turns (`SPIN` rows); a key driver (`ops/title_driver.c`) and a fake mission `m_test` (`missions.pdl`). Walking rules: `ops/title_step.c`. Clones, position, missions and tears are **rows of one hash-chained ledger** (`state/clones.ledger`, `ops/title_op.c`). Operating guide: `TITLE-SCREEN-LAYERS-MOTION-LIVE-DRIVER-AND-MISSIONS-HOW-TO-2026-12-13.md`.

**The Tear-it Ranch web page (the style to copy):** `44.xyz.01.00/&.hq-apps/tearit-web/` (live at `https://tearitco.github.io/tearit-web/`). Static files: `docs/index.html`, `ranch.html`, `chain.html`, rules in ONE pure ES5 file `chain.js` (graded by harness `web_chain`), signing with `nacl-fast.js`, a parchment-and-gold style sheet (`style.css`: `--parch`, `--gold`, `--night`, pill header nav, cards, preview, bars), hatch / upload / fetch for a save. The chain is `docs/chain/latest.txt` (signed rows, `SIGNING|1|<salt>` then `SIGNED|<pubkey>|<nonce>|<sig>|<row>`), submitted by a prefilled GitHub issue (label `tx`), verified and mined by a steward bot (`steward.js`). Design D200: `TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`.

**What +fx built (the "transferability"):** `PAL-CHAIN-STANDARD-2026-12-13.md` section 10 and its status lines: the web verifier `chain.js` implements `TOKEN`, `MINT`, `XFER`, `OFFER`, `FILL`/`ACCEPT`, `CANCEL` (balances per wallet AND per token, offers reserved, TTL 200 blocks), the C op `tear-offline/ops/tear_chain_op.c` implements the same, harness `exchange_token` 9 of 9 and `exchange_parity` 6 of 6. The exchange read op is `app-edit/projects/exchange/ops/exchange_op.c` (case `exchange_phone`, 15 of 15). Cross-chain swaps (HTLC) are designed, not built: `PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md`. +fx itself (currency pairs, a 100 USD paper start balance, rate model open): `PLUS-PHONE-FX-APP-DESIGN-2026-12-11.md`, `PLUS-PHONE-FX-RATE-MODEL-DESIGN-2026-12-13.md`.

**An earlier web design exists** for the phone under another account name: `PHONE-WEB-GITHUB-PAGES-AND-CHAIN-DESIGN-2026-12-11.md` (build order, the no-cash rule, the publishing rules). This doc reuses its rules and does not repeat them.

**The target account (READ, a public lookup on 2026-12-13):** `jbmblockroachezinc` is a **User** account (not an organisation) with 102 public repos, created 2021-08-25. `gh` on this machine is logged in as `tearitco` (active) and `managenetent`. **Neither is `jbmblockroachezinc`, so nothing can be pushed there today.**

## 3. Rules that stay true (they come from AGENTS.md and the earlier web design)

1. **No cash, ever.** Tears, coins and tokens are game values (owner 2026-12-11). The first screen says so.
2. **No key, passphrase or token in any file, row, log, doc or chat.** Keys live only as an encrypted blob in the browser.
3. **Publishing is outward-facing: each push needs the owner's OK**, and files go one by one from a scratch clone. Commits use the `tearitco` / `tear-it` identity, **never the owner's personal git identity** (AGENTS.md; the 2026-11-16 outside clone had to be scrubbed for this reason). `jbmblockroachezinc` looks like a personal account: see decision W1.
4. **Names and art that ship publicly are the house's own.** The blueprint JSON (`mgsv_strut_blueprints.json`) is a *reference for sizes*; its franchise names (MGSV, Mother Base, Diamond Dogs) and any franchise art **must not appear** in public files. The page says Mothra Base. Lore stays unpublished unless the owner approves a line (`22.lore-ip/00-INDEX.md`).
5. **The ledger is the authority; a screen is a projection.** The web save is the same ledger rows as the house; the picture is redrawn from them.
6. **A rule changes in BOTH copies** (the C op and the JavaScript) with a parity case, as `tear_offline_signed` and `exchange_parity` do. Chain row formats change only through `PAL-CHAIN-STANDARD` (the gate in AGENTS.md).
7. **Footprint:** static files, no server. The live loop must cost nothing while the tab is hidden (`requestAnimationFrame` pauses by itself; a `visibilitychange` guard ends any timer).

## 4. The design

### 4.1 Pages (same style as the ranch: `style.css` copied, a new logo)

| Page | What it is | Data it reads |
|---|---|---|
| `index.html` | **Start screen.** The six options of `options.pdl` as parchment cards: NEW GAME (NEW CLONE), LOAD GAME (LOAD CLONE), CENTROID, OPTIONS, ADMIN, HELP. A stub says "not yet" out loud, as the house does. The no-cash line. | `options.pdl` rows as JSON |
| `base.html` | **The Mothra Base page**: the live canvas, the hint line, the mission log, the keys. | geometry rows, `hotspots.txt`, `missions.pdl`, `keys.pdl` |
| `chain.html` | the wallet, the explorer, tears and tokens, offers (copied from the ranch, tokens added) | `chain/latest.txt` |
| `centroid.html` | a **stub in v1** ("CENTROID OPEN" is the house rule: refused with no clone and no faith) | none |

The `.pdl` data files are **published as they are** (the same bytes as the house). A page reads them with a tiny `pdl.js` parser; a harness case checks that the JavaScript reading of each file equals the C reading (parity), so the two copies cannot drift.

### 4.2 The game in the browser: three options

- **A. Canvas 2D, top-down, true geometry (recommended first).** Port to JavaScript: `layers_op` (merge), the shape rasteriser of `geom_op` (PRISM/SEG/CYL/BOX to cells), `title_step` (the walking rule), `title_op` (ledger rows, FNV chain, missions), `title_driver` (keys). Shapes are **drawn as vectors** (the shape itself, not its cells), `SPIN` rows turn the blades from the clock, the loop is `requestAnimationFrame` capped at `live_fps` (10). Cost: a few hundred lines of ES5, no engine. Honest limit: top-down only, no 3D.
- **B. WebGL2 port of the house shader (`bv_raymarch.frag`).** The shader already draws these shapes and the GLSL is close to GLSL ES 3.00. **Risk:** 64 shapes need 512 uniform vec4; mobile WebGL allows as few as 224 fragment vectors. It would need shape data in a texture. Do it second, as a "3D view" toggle, only after A is proven.
- **C. three.js or another outside engine.** Not recommended: outside code, a second description of the scene, and it breaks "one scene description, 2D and 3D projections" (owner 2026-10-27).

**Hybrid recommendation:** A now; B later behind a toggle; both read the SAME rows.

### 4.3 Start, load, clone, Centroid (the ledger on the web)

- **NEW GAME:** an empty local ledger; **NEW CLONE** appends `CLONE_NEW | c1 | name | 1` and `ACTIVE | c1` (cost and start tears from `options.pdl` `RULE` rows), exactly as `title_op.c`.
- **LOAD GAME** has three sources, the ranch's three: **browser storage** (the last ledger), **upload** a ledger file (verified link by link; a tampered file is refused with its row number, as `title_op replay` does), **fetch published** (a sample save).
- **Save = download the ledger file.** It is plain rows; nothing else is a save.
- **CENTROID** needs a living clone, as in the house (`title_op centroid`: "no clone and no faith" exit 6). v1 shows the stub.
- **Two modes, chosen on the first screen:** **OFFLINE** (the default: one local ledger, no chain, no wallet, free to play) and **ONLINE** (a wallet key, section 4.4).

### 4.4 What goes on the chain, and what never does

The ranch chain is for **value** rows. A walk is not value.

| Fact | Where it lives | Why |
|---|---|---|
| position (`POS`), facing, hints | local ledger only | about 50 bytes per step; spam on a shared chain; not value |
| mission progress (`MISSION_START`, `MISSION_DONE`) | local ledger only | a browser can claim anything: a reward it grants itself cannot be trusted on a shared chain |
| **tears from missions** | **paper**, local, never on chain | same reason; same precedent as +fx's 100 USD paper start money |
| **tears from the faucet and from mining** | **on chain** (`FAUCET`, mined rewards; the steward) | these are issued by the steward, not by the client |
| **the clone as an owned thing** | local in v1 | a `CLONE` row would be a **new chain row kind**: PAL-CHAIN-STANDARD must change first (decision W4) |
| coin and token balances, offers, fills | **on chain** (`TOKEN`, `MINT`, `XFER`, `OFFER`, `FILL`, `CANCEL`) | the existing +fx rows, unchanged |

So v1 has **two economies that never mix automatically**: paper tears (local, from missions) and chain tokens (faucet, mining, exchange). The only bridge is what the owner decides in W5.

### 4.5 The transfers (the +fx work, reused, nothing new in v1)

1. **Coin to token, token to token (one chain):** `OFFER` and `FILL` exactly as `PAL-CHAIN-STANDARD` section 10. The ranch coin and a Mothra token can be swapped on the ranch chain. No new row.
2. **Across two chains (later):** the HTLC design of `PHONE-TOKEN-EXCHANGE-...` section 4 (`HTLC_LOCK`, `HTLC_CLAIM`, `HTLC_REFUND`). Not built; stage C (one chain) first, as the owner decided on 2026-12-11.
3. **A clone or an item between players (v2):** needs a new item row and an amendment. Until then a clone moves between browsers only as a **file** (the ledger), and ownership is **not proven** (anyone can copy a file). This is stated on the page, not hidden.
4. **A thing between pages:** the house `TRANSFER` row (`RESPONSE-PLAN-MOTHRA-BASE...` section 12.1: clone, entity, vehicle with passengers) is local to the ledger. The web keeps it local.
5. **+fx spends the coins** (owner 2026-12-11); on the web the Exchange page is the ranch chain page with tokens, as `PHONE-WEB-...` section 4 says.

### 4.6 Keys and the same wallet everywhere

The ranch's Ed25519 key in the browser (`nacl-fast.js`, an encrypted key file the user downloads). One key is the wallet on the ranch page, the Mothra Base page and the exchange: it is the same origin family, so the same encrypted blob. **Lose the key, lose the wallet**; the page says so, as the ranch does.

## 5. Build order (each step has a test that can fail)

1. **Skeleton:** a Pages repo with the start screen reading `options.pdl`. Test: the page loads; a broken `options.pdl` shows an error, not a blank page.
2. **`pdl.js` + parity:** read every published `.pdl`. Test: the JS result equals the C op's on the same file; negative control: one changed byte differs.
3. **Ledger in JS (`title_op` rules):** the same FNV chain. Test: a ledger written by the C op replays in JS to the same tears and clones, and the other way round; a tampered row is refused with its number.
4. **`title_step` in JS:** walk, blocked, hint, enter. Test: the 15 rows of case `title_step` run again in JS with the same expected values.
5. **Canvas draw of the geometry + `SPIN`:** Test: a known frame's pixels (a fixed `t`) equal a saved picture; two times give different rotor pixels (the same control as the house's offline render).
6. **Missions and the key driver in JS.** Test: the `title_driver` case's route (spawn, briefing, helipad, 4 tears, no second reward) in JS.
7. **Wallet and chain page** (copy of the ranch with tokens). Test: the existing `web_chain` and `exchange_parity` cases against the copied `chain.js`.
8. **Publish** (the owner's OK, scratch clone, one file at a time, the `tear-it` identity).

## 6. Decisions for the owner (with my default; say "recommended" to take all)

- **W1. Where to publish.** `jbmblockroachezinc` is a **User** account and not logged in here. (a) a **new repo under `tearitco`** (like `tearit-web`), linked from `jbmblockroachezinc`; (b) a **new repo under `jbmblockroachezinc`**, with `tearitco` added as a collaborator and commits under the `tear-it` identity. *Recommended: (a)*, because it keeps the personal account out of history and needs no access change. *If (b), the owner invites `tearitco` and creates the repo; no password is ever pasted.*
- **W2. Repo name and Pages URL.** Recommended `mothra-base`.
- **W3. Engine path.** Recommended: **A** (Canvas 2D) first, **B** later.
- **W4. Clones on the chain.** Recommended: **no in v1** (local file), a `CLONE` row in v2 through a `PAL-CHAIN-STANDARD` amendment.
- **W5. Do paper tears ever become chain tokens?** Recommended: **no** (a client cannot prove a mission). The steward could mint a token for a **verified** claim later; that is a design of its own.
- **W6. Is the blueprint's franchise reference allowed in the page text?** Recommended: **no**; Mothra Base only.
- **W7. Frame rate on the web.** Recommended: `live_fps` 10 on the page, paused when the tab is hidden.

## 7. Design-choice test (answered before building; decision log D245)

1. **One authority per fact?** Yes: the ledger rows and the `.pdl` data; the canvas, the feed and the 3D view are projections. The chain holds only value rows.
2. **Modular?** Yes: data files shared byte for byte, small JS ports each tested against its C op.
3. **Scalable (the 10th consumer)?** A second page or game reuses `pdl.js`, the ledger module and the chain; the ranch already proves the pattern.
4. **Long term?** It points at the roadmap: one scene description, the exchange between chains, the owner's "one wallet".
5. **House shapes?** Text data, op-style modules with parity cases, signed rows through the issue route, capped runtime files.
6. **Cost and risk of the better one?** Option A is cheap and safe. The risks are the public identity (W1) and the IP names (rule 4), both decided before any file is written.

## 8. Not built / not known

- Everything in section 4. No page, no repo, no push, no JS port.
- The uniform budget of WebGL on phones is not measured.
- Whether `jbmblockroachezinc` accepts a collaborator for Pages is not checked (it needs the owner's login).
- The Centroid page content is not designed here.
- The ledger size on the web (about 50 bytes a step) needs a cap before a long session (the house has the same open item).

## External references

- House: `44.xyz.01.00/@.apps/0_the_title_screen/` (`options.pdl`, `missions.pdl`, `keys.pdl`, `base_*.pdl`, `ops/title_op.c`, `ops/title_step.c`, `ops/title_driver.c`), `44.xyz.01.00/&.hq-apps/tearit-web/` (the style and `chain.js`), `44.xyz.01.00/&.hq-apps/app-edit/projects/exchange/`.
- Docs in this book: `PHONE-WEB-GITHUB-PAGES-AND-CHAIN-DESIGN-2026-12-11.md`, `PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md`, `PLUS-PHONE-FX-APP-DESIGN-2026-12-11.md`, `PLUS-PHONE-FX-RATE-MODEL-DESIGN-2026-12-13.md`, `TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`, `02-architecture/PAL-CHAIN-STANDARD-2026-12-13.md`, `08-roadmap/RESPONSE-PLAN-MOTHRA-BASE-0000-CLONES-HELICOPTER-AND-TOWN-SPRINT-2026-12-13.md`, `ENGINE-GEOMETRY-LAYER-SCOPE-AND-GODOT-GAP-2026-12-13.md`.
- Outside: `https://tearitco.github.io/tearit-web/` (the style), `https://github.com/jbmblockroachezinc` (the target account, public lookup only).

## 9. Owner answers and the first build (2026-12-13, later)

**SAID:** "im intentionally doing it on personal account to test for friends, so just do it. give me login ! script if u need." So **W1 is answered: publish under `jbmblockroachezinc`** (a personal account, on purpose, for friends testing); the identity concern of rule 3 is the owner's call and is accepted. **"just do w/e till game start runs thru"** and the first mission, the stats screen and the menus (see `TITLE-SCREEN-LAYERS-MOTION-LIVE-DRIVER-AND-MISSIONS-HOW-TO-2026-12-13.md` sections 8 and 9).

**BUILT (offline v1), commit `1fb5c4d91`:** start screen, play page, help, `game.js` graded byte for byte against the C ops (case `web_mothra` 27 of 27). Decisions taken by the build, per my defaults: **W3** Canvas 2D first (done); **W4** clones are local (a file); **W5** paper tears are local and never chain tokens (the page says so); **W6** no franchise names in published files (three comments were cleaned, the generated geometry is unchanged); **W7** about 10 frames a second, paused when the tab is hidden. **W2** repo name: `mothra-base`.

**Publishing (NOT done, needs the owner's login):** `gh` here is logged in as `tearitco` and `managenetent`, neither is `jbmblockroachezinc`. The owner runs ONE command in the prompt, `! gh auth login` (choose GitHub.com, HTTPS, "Login with a web browser", sign in as `jbmblockroachezinc`); no password or token is ever typed into the chat. Then: create the repo `jbmblockroachezinc/mothra-base` (public), push `docs/` from a SCRATCH clone (never from the house repo), commit identity = the account's own noreply address, enable Pages from `main` `/docs`, check the live URL with a headless fetch. Each push is outward-facing and was authorised by the owner's message of 2026-12-13.

**Still open:** the chain page and the token transfers (sections 4.4 to 4.6), the Centroid page, touch controls.

**Correction (2026-12-13, same day): the garage and traffic are separate PAGES.** The owner: "garage and traffic will be a separate page teleported to". The web build follows it: `play.html` draws the base from `base_geometry.pdl` + `base_vehicles.pdl`, and the **garage page from its own `garage_geometry.pdl`** with its own collision cells (`garage_geom_cells.txt`); the base has a GARAGE (TELEPORT) square, `menu_base` has GARAGE and TRAFFIC items, `traffic` is a stub page. Case `web_mothra` now runs the teleport, the recovery and the traffic page through both the C driver and `game.js` (28 of 28, ledgers byte for byte identical).
