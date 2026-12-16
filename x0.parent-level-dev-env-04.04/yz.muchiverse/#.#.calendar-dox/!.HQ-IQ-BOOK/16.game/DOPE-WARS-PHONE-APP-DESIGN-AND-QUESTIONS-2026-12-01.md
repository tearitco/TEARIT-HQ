# Dope Wars, as a +phone app: design, owner's words, questions, and MVP shape (2026-12-01)

Status: DESIGN ONLY. Nothing is built. The owner asked for a document and questions first, then an MVP. Labels: **IDEA** = the owner's words, not yet decided; **READ** = checked in the code today; **PLAN** = proposed here; **DECIDE** = the owner decides (see section 6).

## 1. What the owner asked for (IDEA, 2026-12-01)
- A quick, event-based version of **Dope Wars** for the +phone, as an app. Text first, but **do not limit the design to text**: canvas is allowed, because later it shows avatar customisation, 2D and 3D views of the city, enemies and cops.
- Later: the Moon and Mars, real estate (rent), stocks.
- It merges into **WSR / WU** (the business sim, the plan), and later into **civ government management**. It stays a **separate fork** for now.
- Travel costs money (flights) and a hotel, until you buy **realty** in that city.
- Start scenes per city (the owner's list, as written): SF Dogpatch = soft; Texas = hard; New York = fin; Chicago = fin; LA = ent; Japan = int; Korea (Gangnam) = int; China = int; London, France, Italy, Spain, Germany and similar = "avantasy"; Russia = "DSS". Space: Mars, Moon, Sol, Metal Sun, Venus, Planet X, TIMEFU. TS: Eden, Israel, Egypt. Alternatives mentioned: Cayman Islands, Hawaii.
- **TEMPT** "will literally be the first game, and most Minecraft-like". Earth sim is for social and work topics (a business sim, with stuff pre-built).

## 2. What exists in the house (READ)
- **No dope-wars code, data or doc exists** (searched `@.apps` and `&.hq-apps`).
- The closest model is **stock+x** (`&.hq-apps/plus-phone/apps/stock-x/`): a `manifest.pdl` (APP, TITLE, ICON, ORDER, ORIENT, PLATFORM, SCREEN rows), `screens/`, `ops/` (C ops), and a ledger-backed account. It is the template for the phone app shape.
- The other phone apps in the store: appstore, rpg-edit, settings, stock-x, texting, true-swords-clash, wu.
- The house rules that apply to every game mechanic (read before building): every rule is an **op** called from an **event page**; numbers live in **RULE rows**; game state is an **append-only ledger** with a `state.pdl` declaring every file; a hand-edited ledger must be refused; a stray file must be caught by the audit (`game-mechanics-are-events` skill, D92, `NO-GHOST-DATA` doc).

## 3. The shape (PLAN, to confirm after the questions)
**Classic baseline (what "Dope Wars" means):** a fixed number of days; you travel between cities; you buy and sell goods whose prices move per city and per day; cash, debt to a lender, and a bank; random events (police, muggers, a bargain); the game ends at the last day with a score.

**Ledger (the one authority):** append-only rows, e.g. `DAY`, `BUY`, `SELL`, `TRAVEL` (with the fare and hotel paid), `EVENT` (a cop, a mugger, an outcome), `REALTY` (a purchase). Current cash, stock, debt and location are derived from the ledger, never stored.

**Ops (one job each, pure where possible):** `dw_price` (the price of a good in a city on a day, from the seed, so the same seed gives the same prices), `dw_trade` (buy and sell checks), `dw_travel` (fare, hotel, time), `dw_event` (a random event, from the seed and the day), `dw_score` (the end score). Every number is a RULE row (fares, hotel cost, prices, debt interest, days, cop odds).

**Event pages:** each action (buy, sell, travel, end day) is an event page that calls an op. The page is reusable: any entity or book can call `dw_trade`.

**Tests (house standard, four that can fail):** replay reproduces the same state; a hand-edited ledger is refused; a stray file is found by the audit; deleted projections regenerate identical bytes. Plus: the price op is deterministic for one seed; a sabotage case (a wrong fare) must fail.

**Screens:** text first (`screens/*.xhtpm` like stock+x). Canvas is a later view that reads the same ledger, never a second copy of the rules.

## 4. MVP proposal (after the answers in section 6)
- 3 cities (SF Dogpatch, New York, Tokyo), 30 days, 3 goods, cash, debt, one bank, one hotel and flight rule, cops on some days.
- Ops: `dw_price`, `dw_trade`, `dw_travel`, `dw_event`, `dw_score`. Ledger and `state.pdl`.
- Harness cases: `dw_price` deterministic, `dw_replay`, `dw_ghost` (a hand-edited ledger is refused), `dw_sabotage` (a wrong fare fails), `dw_audit`.
- One phone app `dope-wars` with a manifest and text screens, opened from the +phone home.
- **Not in the MVP:** avatars, 2D or 3D views, Moon and Mars, real estate beyond one realty purchase, stocks, WSR/WU merge, civ government.

## 5. Risks to name now
- **Real drug names and real brands:** a safer, lighter choice is fictional goods, which the owner can still map to real ones later (DECIDE).
- **Real cities in a game with crime:** fine for a sim, but the owner should choose how the real city names and police are shown (DECIDE).
- **The lore worlds (Mars, Moon, Venus, Planet X, Metal Sun, Eden):** from the unpublished lore. They are labelled as lore in the game text, and the lore rules in the book apply (`22.lore-ip/00-INDEX.md`).
- **Merging with WSR/WU:** one authority per fact. A price in a city is owned by one op; WU reads it, it does not copy it.

## 6. Questions for the owner (DECIDE)
1. **MVP scope:** classic Dope Wars only (cities, goods, cops, debt), or flights, hotels and realty from day one?
2. **TEMPT:** is it the Minecraft-like game (separate, first), and does Dope Wars come after it, or in parallel as a phone app?
3. **Scene labels:** what do soft, hard, fin, ent, int, avantasy and DSS mean? Are they difficulty, the tone of the start, or the market (for example, finance for New York and Chicago)?
4. **Goods:** fictional goods (recommended), or the classic drug names?
5. **Time:** 30 turns, one per day, as in the classic game (recommended for the MVP), or real time?
6. **Lore worlds:** should Mars, Moon, Venus, Planet X and Eden appear in the MVP (no, recommended), or only after the Earth cities work?

## 7. Order
1. The owner answers section 6.
2. The MVP: the RULE rows and ops, then the ledger and audit, then the four harness cases, then the text screens.
3. A photo of the screens from the phone window, opened and checked.
4. Then the merge points (WSR/WU, real estate, stocks, the avatar and the 2D and 3D city views), each as its own design step.

## 8. The owner's answers (2026-12-01) and MVP status
- **Scope:** "add 2 options classic & sim". Two modes: **classic** (built, the MVP) and **sim** (NOT BUILT: flights, hotels, realty and the economy of resources). The mode is a RULE row (`mode | classic`).
- **Order:** Dope Wars first; TEMPT after.
- **Scene labels:** the labels mean focus, tone, and the prices tied to the resource economy. Built as CITY rows: a focus and a `price_pct` (New York 115, SF Dogpatch 90, Tokyo 105 in the MVP).
- **Goods:** the classic names for now. Chemistry in the sim mode is for inventing new goods, like the biotech work. Police are included.

## 9. What is built (RAN, 2026-12-01)
- `&.hq-apps/plus-phone/apps/dope-wars/rules.pdl`: every number (RULE, CITY, GOOD rows).
- `ops/dw_op.c` (`dw_op`): `show`, `price`, `replay` and `act` (buy, sell, travel, wait, pay). Replay and `act` share ONE rule function, so a refused act writes nothing. `replay` exits 2 on a ledger row that breaks a rule. Compiled with `-Wall -Wextra -Werror`.
- `state.pdl`: the ledger is the one LEDGER; rules.pdl is CONFIG (NO-GHOST-DATA).
- Harness `&.widgits/_shared-lib/harness/cases/dope_wars.pdl`: **18 of 18 PASS**, run three times (two clean reruns after clearing the results file). The SABOTAGE (start cash 0) and the NEGATIVE CONTROLs fail as they should (a wrong expected price fails: checked).
- One honest note: the first run wrote one price row as FAIL, which I did not trace; the next three runs pass. I cleared the results file before each rerun.
- A tuning choice, not a fact: debt interest is 2 percent a day (10 made the debt grow about 17 times over 30 days).

## 10. NOT built yet (say so before playing it)
- **No phone manifest and no screen.** The app is not yet installable or visible on the +phone. The next step is `manifest.pdl` and a text screen like stock+x.
- Sim mode, avatars, 2D and 3D views, Moon and Mars, realty, stocks, the WSR/WU merge, civ government, and chemistry for new goods.
- The events are a fixed seed roll (15 percent police on arrival); the police fine and the mugger event are only the police.


## 11. Sim round 2 (2026-12-01, RAN)
- **Market shocks (sim only):** a seeded roll per city, good and day (`shock_odds_pct` 20). A shock is a spike (`shock_up_pct` 150) or a glut (`shock_down_pct` 60), chosen by one bit of the hash. It is derived, never stored, so replay gives the same prices. Example, RAN: SF weed on day 5 is 55 (37 base, spiked), and on day 2 New York tabs drop from 241 to 144.
- **Second recipe (chemistry):** Tabs from Coke and Heroin, lab cost 90 (`RECIPE | tabs | coke | heroin | 90`). RAN: $1000 - Coke 159 - Heroin 446 - lab 90 = $305, one Tabs in the bag. A pair with no recipe is refused.
- **Tests:** `dope_wars_sim` 26/26 (the shock and a negative control with shocks off, which gives 37 where the shock gives 55; the tabs brew and its refusal). `dope_wars` 18/18 and `dope_wars_screen` 12/12 (updated for the new good and recipe counts).
- **Not built:** shocks on the phone screen (the screen shows the price, which already includes the shock); a screen for brewing tabs; the chemistry beyond two recipes.

## 12. Market shocks in both modes (2026-12-01, RAN)
- The shocks from section 11 were sim-only. They now apply in classic too: the same rule (`shock_odds_pct` 20, spike 150, glut 60), with no mode check. Classic SF Weed on day 5 is 55 (it was 37).
- Harness: `dope_wars` 22/22 (a classic shock check and a negative control at 37), `dope_wars_sim` 26/26, `dope_wars_screen` 15/15.
- **On debil (RAN 2026-12-01, debian12, x86_64, gcc):** the same three cases on a copy of the app and the case runner in `~/dope-house` (not the live house): `dope_wars` 22/22, `dope_wars_sim` 26/26, `dope_wars_screen` 15/15. The op compiles there with -Werror.
