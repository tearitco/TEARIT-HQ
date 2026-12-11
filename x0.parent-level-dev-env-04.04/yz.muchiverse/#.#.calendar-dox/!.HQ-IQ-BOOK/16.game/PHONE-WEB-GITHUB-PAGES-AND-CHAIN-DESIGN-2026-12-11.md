# Phone web version on GitHub Pages, with a shared chain (design, 2026-12-11)

Status: **DESIGN ONLY.** Nothing is built, nothing is published, no repo is created. Owner decisions are listed in section 7.

## 1. What the owner asked

- A web version of the +phone, hosted on GitHub Pages under `github.com/tsotsgames`.
- Three apps and one entity: **+fx** (the currency exchange, "xchange"), **TSC** (True Swords Clash) and **PSR** (Phone Street Raider) are apps. **book-stack** is an **entity on the office page** (not an app) that shows a random Bible verse.
- **+fx is where the chain's rewards are spent.** The block-mining rewards and the faucet coins are used in +fx (owner, 2026-12-11). This changes section 4 and the paper-money rule in section 5.
- The same kind of chain as the tear-it ranch web page: signed rows, keys made in the page, a canonical chain file, a steward bot.

## 2. What exists today (checked 2026-12-11)

- **Phone apps installed:** fx, psr, stock-x, texting, true-swords-clash, wu, rpg-edit, dope-wars, appstore, settings.
- **book-stack is a world entity**, not a phone app: `book-stack | x=480 | y=160` in `&.hq-apps/world-manager/state/entities_live.txt`. The office page was not found on disk, so where it is placed is unverified. The verse text is `&.hq-apps/plus-phone/apps/true-swords-clash/verses.source.txt`. The Bible text is approved as the separate `bible-verses` dependency (owner OK 2026-11-16, see the app-store doc).
- **Rewards and faucet:** the tear-it chain has a `FAUCET` row, at most 1000 per claim and 3600 s apart per wallet (`tearit-web/docs/chain.js`). Blocks are mined by the steward bot in the shared world, never in a browser (`tearit-web/docs/help.html`). So the coins a player holds come from the faucet and the bot's mined rewards.
- **+fx:** built. Harness `fx_phone`, 22 of 22 checks, plus a negative control. The ledger is append-only per instance. Start money is 100 USD, with a monthly allowance option. Rates and country facts are placeholders.
- **PSR:** runs on the phone. Its tabs were verified by click on 2026-12-11 (commit `166b756b1`). Its simulation state is local.
- **TSC:** an app folder with `ops/build_tsc.sh`. Its rules were not read for this doc.
- **Tear-it web chain:** design D200 (`TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`). Canonical file `docs/chain/latest.txt`, submit by a prefilled GitHub issue, the steward verifies each row alone with the same `chain.js`, mines the good ones into one block. Code: `&.hq-apps/tearit-web/`. Rules live in `chain.js` and `tear_chain_op.c`, and must change in both.
- **GitHub:** `gh` is logged in as `tearitco` (scopes: repo, workflow, gist, read:org). `tsotsgames` is a **User account, not an org**, and had zero public repos on 2026-12-11. `tearitco` belongs to no organisation.

## 3. Do we need login credentials?

**No password is needed.** The existing `gh` login is enough once the owner grants access. Two ways:

- **(a)** Add `tearitco` as a collaborator on a repo that lives under `tsotsgames`. Then `gh` pushes with the current token.
- **(b)** The owner creates the repo under `tsotsgames` and invites `tearitco`.

Do not paste a password or token into chat, a doc or a commit. If the owner would rather sign in as `tsotsgames` on this machine, the owner runs `gh auth login` in a terminal with the `!` prefix, so the output stays in the session. Option (a) is preferred: one login, one invite, nothing copied.

## 4. Proposed architecture

- **Static site.** `index.html` plus JavaScript, served by GitHub Pages from a repo under `tsotsgames` (name open, section 7). The Pages source is the `docs/` folder.
- **Apps.** Each app keeps its house folder (`projects/<id>/`). The browser runs a small **web runner** that reads the manifest and screen. Only the **pure rule logic** is ported to JavaScript: the fx price and ledger replay, the PSR economy tick, the TSC rules, the verse picker. Native C ops are not run in the browser.
- **Parity.** Every ported rule is tested against the C op on the same data. This is the same idea as the `tear_offline_signed` parity case. Without it the two copies drift.
- **Chain.** The format of D200, section 2.2: `SIGNED|<pubkey>|<nonce>|<sig>|<inner row>` wrapper rows, Ed25519 keys made in the page, a passphrase-encrypted key file the user downloads, `docs/chain/latest.txt` as the canonical copy, submit by prefilled issue, the steward verifies and mines.

### Chain use per app

| App | Runs in the browser | On the shared chain | Why |
|---|---|---|---|
| +fx | fully (UI and pair logic) | **yes** for the reward-funded balance: faucet claims and mined-reward credits are chain rows, and +fx trades spend them (`TX` and `FAUCET`). The 100 USD start money stays a local paper ledger | the owner's direction: the rewards are spent in +fx. A reward balance that is spent must be on the chain or it can be forged |
| book-stack (office entity) | fully (static) | **no** | public text; a random pick is not shared state |
| PSR | fully | **optional**: shared store trades and bank rows, only for multiplayer | simulation state; multiplayer needs one record |
| TSC | fully | **yes** for rated match results | a rated record must be shared; it mirrors the TSC_ELO rules (owner check needed) |

## 5. Rules that stay true

- **Money. NO CASH EXCHANGE, EVER** (owner, 2026-12-11: "there is no cash exchange ever, its for fun/learning/sim"). The start money (100 USD), every currency pair and every reward or faucet coin are game values with no cash value and no cash conversion. The page says this on the first screen, and no feature may add a cash path.
- **Chain gate before building.** AGENTS.md says a chain message TX needs `PAL-CHAIN-STANDARD` changed first. A fx reward-spend `TX` row is the same kind of change: check that standard before step 2 of section 6.
- **No secret in any file.** Never a key, passphrase, token or login in a repo, row, log, doc or chat. Keys live only as an encrypted blob in `localStorage`.
- **Verse text:** only the `bible-verses` dependency already approved (owner OK 2026-11-16). No other text.
- **Publishing is outward-facing.** Each push needs the owner's OK. Commits use the `tearitco` identity, never a personal one. Files are published one by one from a scratch clone, as the tear-it page was.
- **Unpublished pages stay unpublished** (the arena page of tear-it is one).
- **Footprint.** Static files only, no server. The steward runs on a schedule with a rate limit (section 5 of D200 lists this as not built).

## 6. Build order (each step with a test that can fail)

1. **Skeleton.** A Pages repo with a blank page. Test: the page loads. Negative control: a broken `latest.txt` shows "offline", not a crash.
2. **+fx pure logic in JavaScript.** Parity with `fx_phone`: the same numbers as its 22 checks. Negative control: change the opening money, and the parity case fails.
2b. **+fx reward balance on the chain.** Faucet claim and reward credit as signed rows; a spend that exceeds the balance is refused. Test: a hand-edited balance is refused by replay. Only after the chain gate in section 5.
3. **book-stack (office entity).** Random verse from the verses source. Test: every pick is in the verse set; a seeded run is repeatable.
4. **Chain layer.** Verify with the D200 `chain.js` code. Parity with the `web_chain_signed` harness case.
5. **PSR economy tick.** Parity with the C op on one seed.
6. **TSC rules and rated results.** Only after the owner checks the rules (section 7, item D).
7. **Steward and submit.** A live two-player proof, as in the tear-it testing guide.

## 7. Decisions needed from the owner

- **A. Access to `tsotsgames`.** Invite `tearitco` to a repo (option a), or create the repo and invite it (option b). See section 3.
- **B. Repo name.** One repo (`phone`) for all four apps, or one repo per app?
- **C. book-stack.** Resolved by the owner (2026-12-11): an entity on the office page, showing a random verse. Still open: does the office page read the verse set from the shared chain or from the static file? (Static recommended.)
- **D. Shared chain.** Confirm the table in section 4, especially PSR (optional shared rows) and TSC (rated results).
- **E. +fx balance.** Superseded by the owner's direction: the reward balance is on the chain. Still open: is the start money a paper ledger (as drafted) or also on the chain?
- **G. Reward coin value. RESOLVED (owner, 2026-12-11):** no cash exchange ever. The site is for fun, learning and simulation. Reward and faucet coins are game values only.
- **F. Publish timing.** Recommended: nothing is pushed until A and B are settled.

## 8. Design-choice test

- **One authority per fact?** Yes. Shared facts live in chain rows. A player's own paper ledger lives in that player's browser.
- **Modular?** One shared web runner, one pure module per app. No per-app code in the shared files.
- **Scalable?** A new app is a folder, a pure module and a parity case.
- **Long term?** The tear-it chain (D200) is already the house standard. Reusing it avoids a second chain.
- **Cost and risk.** Porting C rules to JavaScript duplicates logic, so drift is the risk. Parity tests contain it. The alternative, compiling the C to WebAssembly, is rejected for now: a bigger toolchain, not reviewed, and harder to audit.

## 9. Not built

Everything in this doc: no Pages site, no repo, no port, no key code, no steward change.

## External references

- Tear-it web chain design: `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`
- Tear-it handoff and testing: `16.game/TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md`, `16.game/TEAR-IT-WEB-TESTING-GUIDE-2026-11-30.md`
- App store and approved repo: `16.game/PLUS-PHONE-APP-STORE-AND-APPROVED-REPO-DESIGN-2026-11-16.md`
- +fx design: `16.game/PLUS-PHONE-FX-APP-DESIGN-2026-12-11.md`
- Tear-it web code: `44.xyz.01.00/&.hq-apps/tearit-web/`
- GitHub account: `https://github.com/tsotsgames` (User account, public)
