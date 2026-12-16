# DSR (Desk Street Raider) as a +phone app: research and design (2026-12-10, DRAFT for the owner)

Status: **DESIGN ONLY. Nothing here is built, installed or published.** Labels: **SAID** = the owner told me; **READ** = I opened it this session; **DOC** = my reasoning, not decided; **NOT BUILT** = nothing exists yet.

Owner 2026-12-10 (SAID): "i see we haven't started WSR yet for +phone. (in toys there's a version called DSR, we wanna make that but fit for the phone, and start wiring the mechanics from WSR preferred). lets research and hand me a design doc first."

Precedent to follow: `PLUS-PHONE-WU-APP-DESIGN-2026-11-29.md` (decision D182: a thin phone op over the existing rules op). Read first: `PLUS-PHONE-LAYOUT-SPEC-2026-11-16.md` and `PLUS-PHONE-PLATFORM-DEV-GUIDE-2026-11-15.md` section 8 (the pitfalls).

## 1. Names, in one table (READ)
The owner's "WSR" and "DSR" are two different things in the repo. **Owner 2026-12-10 (SAID): the phone app is called PSR (Phone Street Raider).** Its icon is the pound stack (💷); the Dope Wars icon is the yen stack (💴) and stock+x's is the dollar stack (💵), by the owner's request. The placeholder package is `&.hq-apps/app-edit/projects/psr/` (installed as `plus-phone/apps/psr`). The rows below are the repo names; the phone name is PSR.

| Name | What it is | Where (house `44.xyz.01.00/` unless noted) | State today |
|---|---|---|---|
| **WSR** (Wall Street Raider) | the original economy game: corporations, governments, population, weather, real estate, news, a human menu | `WSR_PAL-PREFERED/` (yz.muchiverse root), a copy in `014.wsr-pal💸️📌️+2/`, the older `MSR-DEPRACATED/` | a pal with C ops over piece files; `STATUS.txt` calls the working tree "the experiment" and names `014.wsr-pal…+2` as the revert target |
| **DSR** (Desk Street Raider) | a toy: the WSR economy shown in a desktop window, plus a headless economy written from WSR's formulas | toy `&.hq-apps/dsr/` (`toy.pdl` title "Desk Street Raider (DSR)"); economy `&.widgits/dsr-sim/` | the window is display-only (every action is `action="void"`); the economy is step 1, scratch only |
| **+phone app** | none yet. `plus-phone/apps/` holds appstore, dope-wars, rpg-edit, settings, stock-x, texting, true-swords-clash, wu | `&.hq-apps/plus-phone/apps/`, source in `&.hq-apps/app-edit/projects/` | no WSR or DSR app |

## 2. What exists (READ)

**The DSR toy window** (`&.hq-apps/dsr/`). Its manager `ops/dsr_manager.c` says in its header that the first pass was "DISPLAY-FIRST": the fields (Turn, Active corp, Wallet, Balance Sheet, News, World Status) match WSR's own `wsr_compose_frame.c`, and the 34-item menu matches WSR's `piece.pdl` order. Its state comes from `dsr_state.pdl`. The actions are stubs. **The window does not use the economy in `dsr-sim`.**

**The DSR economy, step 1** (`&.widgits/dsr-sim/`, READ from `README.md`, `scenario.pdl` and the build report in `08-roadmap/design-docs/DSR-SIMULATION-DESIGN.md`):
- `scenario.pdl`: SETUP rows (civs, seed, each civ's seat `human|ai`, population, free buildings) and TUNE rows (the WSR constants, cents).
- `dsr_scenario_gen.c`: writes scratch `dsrtest_*` entities. `dsr_day_tick.c`: one game day in this order: production and quotes, a double-auction settle on one market shared by all civs, payroll, loan interest, tax, reprice, population, history. `dsr_sim_query_op.c`: read-only checks.
- Harness `dsr_sim_step1`: 156 checks PASS, with a sabotage that fails. Its own limits, from the build report: the clock hook is the only way the tick runs (`LC_CLOCK_EVENT_RUNNER`), no player decision exists, and the 30-day run shows population falling and unemployment near 1000 permille. The report says those are "formulas working as written", not balance.

**The WSR source of the formulas** (`WSR_PAL-PREFERED/ops/`, READ the file list): `goods_quote.c`, `goods_settle.c`, `corp_payroll.c`, `corp_apply_finances.c`, `corp_update_price.c`, `tax_loop.c`, `pop_update.c`, `day_loop.c`, `wsr_news_op.c`, `corp_ipo.c`, `corp_buy_stake.c`, `corp_attempt_merger.c`, `shareholder_registry.c`, `realestate_*.c`, `player_trade.c`, `player_open_derivative.c`, and the decision ops `corp_decide.c`, `gov_decide.c`, `realestate_decide.c`. The handoff (`wsr-pal-final-handoff.txt` section 3) says the corporate actions are built and tested, the shareholder registry is "queued first" and not built, and greenmail, LBO and spin-off are named but not built.

**The phone platform** (READ from the WU design and the layout spec): a phone window is 364x704 in portrait. Every page must fit the screen with every button visible, because a row below the fold has no nav number (WU lesson, 2026-11-29). An app never draws the phone's own bars (tokens `${PHONE_BARS}`, `${PHONE_FOOTER}`). The app source lives in `app-edit/projects/<id>/` and the installed copy in `plus-phone/apps/<id>/` (pitfall 7).

## 3. Findings the owner should see before any code

1. **Two state authorities.** WSR keeps its state in piece files (`pieces/<id>/state.txt`, rewritten in place). The house rule (`NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`) says a fact lives in one append-only ledger row, and any file beside it is a projection that can be deleted and rebuilt. The DSR economy already follows the rule in part: `world_ledger.txt` and `dsr_history.txt` are rows, and the per-entity `variables.txt` is registry-shaped state. The phone build must make the ledger the one authority and declare every file in `state.pdl`. WSR's piece files cannot be copied as they are.
2. **Two copies of WSR.** The owner calls `WSR_PAL-PREFERED` the preferred one, but its own `STATUS.txt` calls it an experiment and says not to assume it is better. The DSR formulas were copied from it, comment by comment. Question 2 asks which tree is the reference.
3. **The clock is the wrong door for a phone.** The daily tick runs through `lc_clock`. A phone app needs a direct verb, `advance <days>`, that calls the same tick op. The clock can come later.
4. **The toy window and the economy are not joined.** Joining them is the first real job; the phone should not inherit the toy's stub menu.
5. **Overlap.** WU Sim (`plus-phone/apps/wu`) is already a business sim on the phone, and stock-x is a paper broker. A WSR/DSR app must say what it adds that they do not.

## 4. Design-choice test (the five questions, D182 precedent)
Two shapes: **A** one op holds the rules and the phone screens; **B** a thin `dsr_phone_op` calls the existing economy ops for every rule.
1. **One authority per fact?** B: the rules and the ledger stay in `dsr-sim`; the phone op only reads rows and calls verbs. A would copy the economy into the phone op.
2. **Modular?** B. Nothing in `phone_op`, the renderer or `wu` changes.
3. **Scalable?** B: the same economy can be driven by the toy window, an event page, or an AI tool call. That is the reuse the house scores (D92).
4. **Long term?** B matches the rule that mechanics are ops called by event pages (D92).
5. **House shapes?** op plus fork and exec, pipe-row ledger, `.pdl` data, and a harness that can fail. Cost: a fork per press, and the phone op parses `status` text, which the harness pins.
**Recommendation: B.** Add a decision row to `DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` when the owner approves (no number is assigned here).

## 5. Mechanics wiring: WSR preferred to DSR to phone (READ, status from the DSR build report)

| Mechanic | WSR source | In `dsr-sim` step 1? | Phone screen |
|---|---|---|---|
| Production, ask, household bids, double-auction settle | `goods_quote.c`, `goods_settle.c` | yes | Market |
| Payroll (60% of gross margin, with a floor) | `corp_payroll.c` | yes | Stores |
| Loan interest and repayment | `corp_apply_finances.c`, `bank_loan_op.c` | yes | Bank |
| Tax | `tax_loop.c` | yes | Home |
| Reprice (fundamental value) | `corp_update_price.c` | yes (share price) | Stores, Home |
| Population growth, food, death | `pop_update.c` | yes | Population |
| Daily history | `day_loop.c` | yes (`dsr_history.txt`) | Ledger |
| Financial news | `wsr_news_op.c` | no | Home (a line) |
| IPO, buy stake, merger | `corp_ipo.c`, `corp_buy_stake.c`, `corp_attempt_merger.c` | no | Market (later) |
| Shareholder registry | `shareholder_registry.c` | no (queued first in the WSR handoff) | Stores (later) |
| Corporate and government decisions (AI) | `corp_decide.c`, `gov_decide.c` | no (the economy has no decider yet) | none in step 1 |
| Real estate, derivatives, futures | `realestate_*.c`, `player_open_derivative.c` | no | none in step 1 |

## 6. Screens (DOC; portrait 364x704; each page fits with every button visible)
1. **Home:** day, cash and wallet of the human seat, one news line, the advance buttons (1 day, 30 days).
2. **Market:** the goods and their quotes, the house's buy and sell lines (5% of cash per good, the WSR rule).
3. **Stores:** each store's cash, price, stock, wage bill and share price.
4. **Bank:** reserves, loans out, the rate, borrow and repay.
5. **Population:** headcount, food adequacy, unemployment, deaths.
6. **Ledger:** the last rows of `dsr_history.txt`.
7. **Setup:** New Game from the scenario SETUP rows (civs, seed, which civ is human). Owner's rule from the DSR design: the setup page is the start of the game.

**Player action is an open question** (question 3). Step 1 has no decision for the human: the economy runs by itself. Without a decision the phone is a watch-only dashboard.

## 7. Harness (DOC, written with the code; gates the claim "the phone plays DSR")
Case `dsr_phone`, modelled on `wu_phone`: (a) setup a scratch game from a fixed scenario, advance 30 days through the phone verb, and compare the history bytes with the step-1 run (same seed, same numbers); (b) money conserved on the phone screen (the same invariant the economy checks); (c) every screen's `ui.txt` fields present; (d) a sabotage (a tick that skips payroll) must fail; (e) the phone never writes outside its scratch instance. A photograph of each page on a real phone window, opened and looked at.

## 8. Build order (DOC; each step ends with a harness result, not "done")
**STATUS 2026-12-10, LATER (WIRED + ORDERS):** PSR now runs the sim: New game (seed, archived not deleted), Advance = one `dsr_day_tick` per day, Home / Stores / Bank / Market read the sim's files. Player orders are built (decision 3 above, option (b) and the household purchase of (c)): `dsr_order_op` queues one `ORDER` row, and the tick applies it before production (`apply_orders`). Orders: set_price, borrow, repay, buy_food. Checks: harness `dsr_orders` 18 PASS (a one-cent mutant fails), `dsr_sim_step1` 156 PASS unchanged. NOT built: buying shares (d), selling goods as a stock order, Population and Ledger pages, the phone harness `dsr_phone` (step 5). The paragraph below is the earlier placeholder stage, kept as history.

**STATUS 2026-12-10 (PSR, built as a placeholder main interface, NOT the economy):** the package `app-edit/projects/psr/` has `ops/psr_phone_op.c` (module + `ui_page` / `ui_advance` / `ui_stub` verbs), `screens/psr.xhtpm` with tabs Home, Market, Stores, Bank, Menu (the Menu tab opens the Research group; Trade and Other are one tap away on the same page). Seen on a test phone (instance 2, closed again afterwards): the tabs, the Menu groups with "(not built)" rows, and Advance 1 day writing a `DAY|1` row and moving the title to Day 2. Scratch checks (`--once`, a fake instance) passed. NOT built: the economy wiring (step 2), the player decisions, the harness (step 5), Setup, Population, Ledger. The numbers on screen are constants in the op, labelled PLACEHOLDER on screen.
1. Owner answers section 9.
2. The ledger authority: declare every DSR file in `state.pdl`, add a `dsr_audit` check (no stray file), and prove replay gives the same numbers.
3. `dsr_phone_op` verbs: `new`, `advance <n>`, `status` (writes `ui.txt`).
4. Screens: Home and Setup first, then Market, Stores, Bank, Population, Ledger.
5. Harness `dsr_phone` (section 7), and photographs of every page on a phone window in a scratch instance.
6. Player actions, after the owner decides them.
7. Packaging: a manifest and screens in `app-edit/projects/dsr/`. Not published to the public app repo unless the owner says so (App Store rule).

## 9. Open questions for the owner (with a recommendation for each)
1. **Name.** Is the phone app "DSR" (Desk Street Raider, the toy's economy with WSR's formulas), or a separate "WSR" app? **Recommendation:** DSR, because it is the one that already has an economy in code. WSR stays the source of the rules.
2. **Which WSR tree is the reference?** `WSR_PAL-PREFERED` (the working tree) or `014.wsr-pal…+2` (the original)? **Recommendation:** the working tree, since the economy was copied from it, but the owner should say it is preferred.
3. **What does the player do?** Options: (a) watch only; (b) set a store's price; (c) buy and sell goods as a household; (d) buy shares in a corporation. **Recommendation:** (b) and (c) first, because they need no new rules.
4. **Which civ is the human?** The scenario marks civ A as `human`. **Recommendation:** the phone shows civ A.
5. **Clock.** Manual "advance" buttons, or a real-time day? **Recommendation:** manual buttons, with the clock later.
6. **Scope of the first slice.** Step-1 economy only, or add news, IPO and the registry now? **Recommendation:** step-1 economy only.
7. **The toy window.** Should the toy window later read the same economy, so the window and the phone show one game? **Recommendation:** yes, after the phone works, with one ledger.

## 10. Not built (honest list)
- No WSR or DSR phone app, screen, manifest or op.
- Player decisions: built for prices, loans and household food purchases (see the status above); buying shares and goods sales as stock orders are not.
- The toy window does not read the economy; its actions are stubs.
- The economy is scratch only; no live game data is touched.
- No harness for the phone.

## 11. External references
- Toy: `44.xyz.01.00/&.hq-apps/dsr/` (`toy.pdl`, `dsr.xhtpm`, `ops/dsr_manager.c`)
- Economy: `44.xyz.01.00/&.widgits/dsr-sim/` (`README.md`, `scenario.pdl`, `ops/*.c`)
- DSR design and build report: `08-roadmap/design-docs/DSR-SIMULATION-DESIGN.md`
- WSR working tree: `yz.muchiverse/WSR_PAL-PREFERED/` (`STATUS.txt`, `wsr-pal-final-handoff.txt`, `ops/`)
- WSR original (revert target): `44.xyz.01.00/014.wsr-pal💸️📌️+2/`
- Phone precedent: `16.game/PLUS-PHONE-WU-APP-DESIGN-2026-11-29.md`, `16.game/PLUS-PHONE-LAYOUT-SPEC-2026-11-16.md`, `16.game/PLUS-PHONE-PLATFORM-DEV-GUIDE-2026-11-15.md`
- Ledger rule: `02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`
- Phone app store rule: `16.game/PLUS-PHONE-APP-STORE-AND-APPROVED-REPO-DESIGN-2026-11-16.md`
