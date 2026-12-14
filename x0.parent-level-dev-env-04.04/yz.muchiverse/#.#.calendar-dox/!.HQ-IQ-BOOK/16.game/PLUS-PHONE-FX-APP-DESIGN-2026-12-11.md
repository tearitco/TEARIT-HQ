# +fx: a currency-pair trading app for the +phone (design, 2026-12-11)

**Owner's direction (2026-12-11, his words in substance):** a +phone app called **+fx**. First it is only currency-pair trading. Later the back end becomes a simulation like `wsr_preferred`, but only after the normal FX pair interface works, so the UX is right first. For now each traded country shows **random facts**. Later those facts become more and more interconnected, turning the sim into a real **due-diligence game**.

**Symbol:** 💱️ (the owner's emoji, U+1F4B1 U+FE0F), made into the app icon through the house pipeline `emoji_icon_op`. Verified: `projects/fx/icon/emoji.made` records the same string, and `sprite.csv` is a complete 64 px sprite.

**Labels:** OBS = observed in the repo today. BUILT = in the project folder. NOT BUILT = design only. OPEN = the owner decides.

---

## 1. What v1 is (BUILT, see section 7 for the state)
- **A paper trading app.** Money is paper, rates are placeholder start values, and nothing moves them yet. A user can see pairs, open one, and buy or sell a ticket of 10 base units by default (the ticket size is chosen from the LOT rows: 10, 100, 1,000, 10,000).
- **Three pages:** Pairs (a list of six pairs), Account (paper balance per currency and the last five trades), Help.
- **A pair page** shows the bid and ask, one fact about each of the two currency areas, the balances, the two trade buttons, and Back.
- **Ticket rule (real FX):** buying a pair pays the quote currency at the ask; selling a pair pays the base currency and receives the quote at the bid. A trade is refused when the paying currency is short, with the message `not enough <CCY>`. So the first move is to sell USD for JPY (SELL USDJPY), because there is no JPY to start with. That is how FX works, and the UX should say it.

## 2. Pairs and currency areas (BUILT, data only)
`projects/fx/data/fx.pdl` holds the data, and nothing writes to it:
- `CCY` rows: EUR (Euro area), USD (United States), JPY (Japan), GBP (United Kingdom), CHF (Switzerland), AUD (Australia), CAD (Canada).
- `PAIR` rows: EURUSD, USDJPY, GBPUSD, USDCHF, AUDUSD, USDCAD, each with a mid and a spread. These are **placeholder start rates, not market quotes**.
- `FACT` rows: two per currency area, **placeholder facts** that the owner must check before they are shown as true.

## 3. The random facts (BUILT as a rule, OPEN as content)
- A fact is **not** random at display time. It is chosen by a formula, so the same state always shows the same fact: index = (sum of the bytes of the pair id + sum of the bytes of the currency code + the number of trades of this pair) modulo the number of facts for that currency. This keeps the view a projection, with no stored "current fact".
- **Why this shape:** the later due-diligence game needs facts that depend on the state of the world (trades, holdings, the sim). A formula over state is the first step toward that, with no rewrite.
- **OPEN:** the content of the facts. v1 has two per area, checked by the author only. Before any fact is called true, the owner (or a checked source) must confirm it.

## 4. State: the ledger is the only authority (BUILT)
Per the no-ghost-data rule (`NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07`):
- `<instance>/fx/ledger.txt`, append only: `OPEN|ts|CCY|hundredths` (written once, 100.00 USD), `TRADE|ts|PAIR|BUY or SELL|units|rate|PAY CCY|pay|GET CCY|get`, and the money settings: `SETUP|ts|START|hundredths` (start money, refused after the first trade), `SETUP|ts|ALLOW|hundredths` (monthly allowance, any time) and `ALLOW|ts|YYYY-MM|hundredths` (one credit per month).
- **Money rules (owner, 2026-12-11):** start with 100.00 USD; a 100.00 USD allowance each month, changeable at the start (Account > Settings: presets 100, 500, 1,000 for the start; 0, 50, 100, 250 for the allowance). ASSUMPTION: the start month is not credited again; the first allowance arrives in the next month. Each missed month is credited once, at most 12 at a time, the next time the app is open.
- Balances are **replayed** from these rows, never stored. Amounts are integer hundredths, so the replay is exact.
- A trade is refused without a row when the balance is short.
- Preferences only (they never change an outcome, safe to delete): `fx/page.txt` (the tab shown) and `fx/selected.txt` (the pair last opened).
- Projections (safe to delete, rebuilt each publish): `.hq_manager/ui.txt`, `last.txt`, `marker.txt`.

## 5. How it is built (the house shape)
- Project folder: `&.hq-apps/app-edit/projects/fx/` with `manifest.pdl` (APP fx, TITLE +fx, ICON icon, ORDER 5, portrait, SCREEN home), `icon/`, `screens/fx.xhtpm` and `fx.css`, `data/fx.pdl`, and `ops/` (the op).
- The screen binds to `ui.txt` with the same keys PSR uses (`i_N_text`, `a_N_label/verb/arg`, `t_N_*`, `n_i`, `n_a`, `n_t`), so the phone's own chrome (`PHONE_BARS`, `APP_CHROME`, `PHONE_FOOTER`) works unchanged.
- The op (`ops/fx_phone_op.c`) has three modes, as PSR does: module mode (republish on a marker change or every 5 s, end when the parent is gone), button mode (one verb per press), and `--once` for the harness.
- The op holds **no economy rule** beyond the ticket rule above. When the sim arrives, the rules move to an op called by event pages, per the mechanics rule (D92), and never into the phone's code.
- Installing (`phone_op install`) puts the checked package into the phone. That changes the owner's live phone, so it waits for his OK.

## 6. What is NOT built (NOT BUILT)
- **Prices that move.** v1 rates are fixed. A rate model (random walk, then a sim) is the next big step, and it waits until the pair UX is right (the owner's order).
- **Economy and the sim.** Like `wsr_preferred`. Not started. It needs its own design doc first.
- **Interconnected facts and the due-diligence game.** Not started. v1 facts are independent text.
- **Orders, limits, charts, margin, fees.** None. A chart belongs after the rate model.
- **Live install on the owner's phone.** Waits for OK.

## 7. Checks (OPEN until run)
- `app_check` on the package (manifest keys, screens, icon).
- `fx_phone_op --once` on a fresh scratch instance: the ledger holds one `OPEN` row; the pair page shows the fact index from the formula; a SELL with no balance is refused and writes no row; a SELL with balance writes one `TRADE` row, and balances equal the replay.
- A negative control: a sabotaged rounding or a sabotaged fact index must make the case fail.
- Photograph the screen after a real relay tap before anyone calls it done (the human IO evidence rule).

The op is drafted by a free worker (opencode, `seaglass-alpha-free`), judged by the hand values in its task file, and read line by line by the author before it goes in. Status of that draft: see the commit message when it lands.

## 8. Decisions for the owner (OPEN)
1. **Fact content:** may the two placeholder facts per area stay as drafts until the owner reviews them, or should v1 ship with no facts?
2. **Start balance and allowance:** settled by the owner (2026-12-11): 100.00 USD start, 100.00 USD a month, both changeable at the start. Open question: should the first allowance come in the start month too (the current build says no)?
3. **Lot size:** 1,000 base units per button is the proposal. Should the ticket let the user choose the size?
4. **Install timing:** install into the owner's phone now (for the photograph), or only in a scratch phone first?
5. **Name:** the app is `+fx` in the owner's words. Confirm the name for the menu and the window title.

## 9. Related
- Phone shape: `PLUS-PHONE-PLATFORM-DEV-GUIDE-2026-11-15.md` section 2 (how an agent builds an app).
- Nearest model: `projects/psr/` (screen and `ui.txt` keys). The DSR sim it reads is not used by +fx.
- Ledger rule: `NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`.
- Mechanics rule: `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md`.

## Live state note (2026-12-13, claude, +fx resumed)
- **Phone 2's ledger (`instances/2/fx/ledger.txt`) holds two test trades from 2026-12-11 (19:52 and 20:10 UTC)**: BUY 10 EURUSD and SELL 10 EURUSD, made in the click walkthrough film (XO `32.Dec/dec-11/2.*`). They net to zero (BUY paid 11.00 USD for 10 EUR; SELL sold 10 EUR for 11.00 USD), so the balance is still 100.00 USD. Decision: **kept as recorded history**. The ledger is append-only and the only record; no reversing row was written (a hand row would be a fake row, and a reversal through the app adds two more trades).
- **Fixed:** `phone_op open` now refuses a stopped phone (PHONE-STOPPED, exit 1, nothing written); commit `7a29b6d48`. Found when phone 2's window process had exited and `open` still said ok.
- **Harness `fx_phone`: 22 of 22 pass** on this build.
- **Still unchecked live:** the 1,000-unit ticket default and the LOT sizes from `bf9de9040`.
- **Ticket sizes checked live (2026-12-13, phone 2):** the pair page shows the default 10 units ("Buy 10 EUR", "Ticket size 10 units (tenth-micro)") and the four LOT rows (10, 100, 1000, 10000). `ui_lot 1000` changed the page to "Buy 1000 EUR" and "Sell 1000 EUR"; `ui_lot 42` was refused (exit 2, not in the table). The test preference was removed afterwards (`fx/lot.txt` did not exist before, and the page is back to 10). The ledger checksum was the same before and after every step. No trade was placed.

## Section 7 run (2026-12-13, claude)
- `app_check` on the fx package: **CHECK-OK fx** (in the `fx_phone` case).
- `--once` on a fresh scratch instance: one `OPEN|…|USD|10000` row (the case checks it); a **SELL with no balance is refused** (`fx_phone_op: not enough EUR`, exit 1) and the ledger checksum is unchanged, so no row was written. Run by hand, scratch instance only.
- The `fx_phone` case, unchanged: **22 of 22** pass.
- **Negative control:** a scratch copy of the whole fx app with the buy's pay rounded one hundredth too high (`llround(...) + 1`). The same case then fails 3 checks: `ten-unit-buy-message`, `buy-row-is-written-in-hundredths`, `account-shows-the-replayed-dollars` (19 pass, 3 fail). So the case does catch a rounding error. Note: the first control run was invalid (the op finds its data from its own path, so a copy outside the app failed every check) and an earlier copy was built before the edit; both were discarded.
- **Not repeated here:** the relay-tap photo (the earlier click trade and tab checks were photographed and are in the earlier commits).

## Owner decisions: what is answered by the build (2026-12-13, claude)
- **Q2, first allowance in the start month: the build says NO, verified.** Scratch instance (`--once`): opened in December 2026 gives only the OPEN row; running again in January 2027 adds one `ALLOW|…|2027-01|10000` (100.00 USD). The start month is never credited.
- **Q3, can the user choose the ticket size: YES, built.** LOT rows in `data/fx.pdl` (10 default, 100, 1,000, 10,000); the pair page lists them; `ui_lot` sets the preference and refuses sizes not in the table. Verified live on phone 2 (1,000 shown, 42 refused, preference removed afterwards). The owner still confirms the choice.
- **Still the owner's:** Q1 (fact content), Q4 (install timing: the app is already on phone 2, which was tested live; the owner decides whether it stays), Q5 (the name).
- Section 1 said "buy or sell 1,000 base units"; corrected to the default of 10 units and the LOT choice (2026-12-13).

## Live buy (2026-12-13, claude, owner's go-ahead)
- **Buy 10 EURUSD on phone 2** through the button path (`ui_trade EURUSD:BUY:10`). Ledger row: `TRADE|1797203041|EURUSD|BUY|10|1.10010|USD|1100|EUR|1000` (paid 11.00 USD, got 10.00 EUR). Ledger went from 3 to 4 rows; the two earlier test trades are unchanged.
- **Balances after it, as shown on the account page (photo taken after the trade):** USD 89.00, EUR 10.00. This matches 100.00 start less 11.00 paid.
- **Not done:** no relay tap; the buy was the button's own verb, not a tap on the phone window. The earlier relay click trade (commit `c673983c2`) is the tap evidence.

## Section 7, last check: relay tap and photo (2026-12-13, claude)
- **Done:** a real relay tap on phone 2's Pairs tab (`relay_drive <pid> tap 85 119`, pixel coordinates from the window), then `relay_drive shot` on the phone window. The photo shows the Pairs page with six pairs (bid and ask). The ledger checksum was the same before and after.
- **Not working:** `relay_drive press label:Pairs` on this phone reported "no frame dump after key p": the phone window does not write the frame dump that `press` needs. Taps by coordinates work; `press` and `tapid` do not, on this window, and the cause is not investigated.

## Play test, round 2 (2026-12-13, claude)
- **Two fixes, committed as `32f913620`:** the pair page shows the round-trip spread in USD for the ticket in use (10 units 0.002 USD, 1,000 units 0.20 USD, 10,000 units 2.00 USD); the start-money buttons are hidden after the first trade, and the screen says the money is locked.
- **Checks:** `fx_phone` case 25 of 25 (three new rows: the spread line, the locked line, the buttons hidden). Control: the committed op, built in a scratch copy of the app, still shows three start buttons after a trade.
- **Deck:** XO `32.Dec/dec-13/3.fx-play-test-2-en-voice-ja-subs.mp4` (presentations section 21).
- **Still open:** the rates never move (the rate-model decisions); the Japanese lines need a native check; the owner's decisions on the default ticket size (10 units keeps the spread small in money) and on the placeholder facts.
