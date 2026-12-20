# Civ rules DRAFT: trade (free worker, 2026-12-20)

Worker draft (opencode, judged by cite_judge: quotes verbatim from the given civ-snes files). NOT read in full by me, numbers marked GUESS are guesses, nothing here is built. Source job: @.apps/0_the_title_screen/jobs/civrules_trade.job.pdl.

# DESIGN-trade.md - trade as ops (DESIGN, read-only draft)

Status: DESIGN, nothing built. Scope: caravans, trade routes between cities, and a simple gold market between civs, expressed the house way (D92): every rule is an op of `civ_op`, every number is a RULE row in `rules.pdl`, every verb gets a harness case, and nothing is hard-coded. Only the given files are used. All new numbers are labelled GUESS. Gold is the only money; a caravan's cargo is resource points, not a currency, and stakes are tears and cones only, never cash.

Grounded on: `rules.pdl` (gold, rates, yields, city and unit cost rows), `verbs.pdl` (the `rates` verb and the one-op rule), `state.pdl` (the ledger is the authority; projections may be deleted), `sidebar_plan.md` (right sidebar item 6 names `ROUTE|` and `TRADE|`), `text.pdl` (the refusal words), `tech.pdl` (prerequisite style for later trade goods).

## (a) Verbs

All are rules of the one op `civ_op` (D157), written in the `verbs.pdl` grammar `VERB | name | page | trigger | args | what it does`. Refusal code 4 is the same code the existing verbs use; a bad ledger stays code 14. The tax/luxury/science split is NOT a new verb: the existing `rates` verb already turns a civ's trade into gold, luxury and science.

```
VERB | route  | yes | ui | unit      | a caravan standing in one of YOUR cities (not its home city) becomes a trade route home->here: one ROUTE row, the caravan is consumed; refused 4 for a non-caravan, a unit outside a city, a foreign city, the home city, a Manhattan distance under route_min_dist (wrapped east-west like citygap), a duplicate city pair, route_max_city routes already in that city, or after the game is won
VERB | market | yes | ui | unit      | a caravan standing in a FOREIGN city sells caravan_cargo cargo points at market_price gold each: one TRADE row, the caravan is consumed, the gold enters the treasury at the fold; refused 4 for a non-caravan, a unit outside a city, your own city (use route), a civ at war or not yet known, or after the game is won
VERB | buy    | yes | ui | city kind | pay cost(kind) x buy_gold_per_shield gold to finish a unit of kind in the city now: one BUY row; refused 4 for an unknown kind, a foreign city, a treasury that is short, or after the game is won
```

Notes:
- `build | city kind` keeps its grammar and gains `caravan` as one more kind (its cost is `caravan_cost`, its moves `caravan_mp`, its strengths `unit_caravan_att`/`unit_caravan_def`). No new verb is needed to make a caravan.
- `rates | civ lux tax sci` is reused unchanged for the gold share of trade.
- Every new refusal and result sentence is a TEXT row in `text.pdl`, at most 40 characters, e.g. `ref_no_caravan`, `ref_own_city`, `ref_short_gold`, `res_route`, `res_sold`.

## (b) Ledger rows

Each verb appends exactly ONE line, pipe separated like the existing rows, to `ledger.txt` (the only authority):

```
ROUTE | <unit> | <from_city> | <to_city> | <civ> | <turn>
TRADE | <unit> | <civ> | <city> | <other_civ> | <cargo> | <gold> | <turn>
BUY   | <civ> | <city> | <kind> | <gold> | <turn>
```

Field notes:
- `ROUTE` stores the FACT of the route only. It carries no gold: the gold a route pays is derived each endturn (see d).
- `TRADE` carries `cargo` and `gold` so the fold can apply the one-time payment; `other_civ` is the city's owner.
- `BUY` carries the gold spent and the kind finished, so the treasury and the unit list both fold from it.
- Reused rows: `NEW` (its `start_gold`), `RATES` (the split), `TURN` (the clock) and the production/unit rows that make the caravan. No new row kind is added beyond the two the sidebar plan already names plus BUY.

## (c) RULE rows

Reused rows (not guesses, all already in `rules.pdl`):

| pdl row | label |
|---|---|
| `RULE | start_gold | 50` | reused |
| `RULE | rate_sum | 10` | reused |
| `RULE | rate_max | 6` | reused |
| `RULE | rate_default_lux | 0` | reused |
| `RULE | rate_default_tax | 5` | reused |
| `RULE | rate_default_sci | 5` | reused |
| `RULE | cost_warrior | 10` | reused |
| `RULE | cost_settler | 30` | reused |
| `RULE | mp_settler | 1` | reused |
| `RULE | citygap | 3` | reused |

New rows, every one a GUESS (a starting number to tune; the sources give none):

| pdl row | label |
|---|---|
| `RULE | caravan_cost | 20` | GUESS |
| `RULE | caravan_mp | 1` | GUESS |
| `RULE | caravan_cargo | 10` | GUESS |
| `RULE | unit_caravan_att | 0` | GUESS |
| `RULE | unit_caravan_def | 0` | GUESS |
| `RULE | route_gold_base | 1` | GUESS |
| `RULE | route_gold_per_size | 1` | GUESS |
| `RULE | route_max_city | 3` | GUESS |
| `RULE | route_min_dist | 6` | GUESS |
| `RULE | market_price | 2` | GUESS |
| `RULE | buy_gold_per_shield | 2` | GUESS |

Formulas (op code, all inputs are the rows above):
- `route_gold(from, to) = route_gold_base + route_gold_per_size * (size(from) + size(to))`
- `market_gold = caravan_cargo * market_price`
- `buy_gold(kind) = cost(kind) * buy_gold_per_shield`

## (d) Derived and never stored

- A route's gold per turn: recomputed every endturn from the two cities' sizes and the route rows; the ROUTE line has no gold field.
- A civ's trade income: the sum of its routes' gold, for the panel and the score.
- The market price and the buy price: products of RULE rows and the cargo or cost, never written down.
- The caravan's cargo: a property of the kind (`caravan_cargo`), not stored on the unit.
- Route legality (distance, cap, duplicate pair): answered by `civ_op <ledger> legal <id>`, not stored.
- The Trade panel's lines and the route list: projections of the ledger, delete and regenerate (like `cells.txt`).
- The treasury total: a fold over `NEW`, `TRADE`, `BUY` and the endturn income, not a file.

## (e) Harness checks (each with a hand-computed expected value)

1. `route_gold_2_3`: a route from a size-2 city to a size-3 city; expected gold a turn = 1 + 1*(2+3) = 6.
2. `route_gold_1_1`: a route from size 1 to size 1; expected = 1 + 1*(1+1) = 3.
3. `route_gold_stable`: the same size-2 to size-3 route on turn 2; expected still 6 (no growth from the turn).
4. `route_same_city`: a caravan in its home city; expected refusal 4.
5. `route_foreign_city`: a caravan in another civ's city; expected refusal 4 (market is the verb there).
6. `route_no_caravan`: a warrior in a city; expected refusal 4.
7. `route_distance`: cities at (2,2) and (7,3) on a 40-wide map: |7-2|+|3-2| = 6, accepted (one ROUTE row); cities at (2,2) and (6,3): 4+1 = 5, expected refusal 4.
8. `route_cap`: a city that already holds 3 routes; the 4th; expected refusal 4.
9. `market_sale`: a full caravan in a foreign city; expected gold = 10*2 = 20, one TRADE row with gold 20, treasury 50 -> 70.
10. `market_own_city`: a caravan in your own city; expected refusal 4.
11. `buy_warrior`: treasury 50, buy a warrior; expected cost 10*2 = 20, treasury 50 -> 30, one BUY row; with treasury 19 expected refusal 4.
12. `rates_reuse`: rates 1 4 5 accepted (sum 10); rates 1 4 6 refused 4 (sum 11); rates 7 2 1 refused 4 (7 above rate_max 6).

## (f) Right-sidebar Trade panel

The panel is a data page: buttons plus read-only lines, every button one verb, every line derived from the ledger (sidebar rule). It sits in the right bar with the other world/relations panels.

Read-only lines:
- `Gold: <treasury>`
- `Rates: lux <n> tax <n> sci <n>` (from the RATES row)
- `Route: <cityA> -> <cityB>: <gold>/turn` (one line per route, derived)
- `Market: <market_price> gold per cargo`
- `Caravans: <count>`

Buttons:
- `Rates` -> the `rates` verb (edit the three tenths).
- `Route here` -> the `route` verb, shown only when `legal` says a caravan is in one of your cities.
- `Sell cargo` -> the `market` verb, shown only when a caravan is in a foreign city.
- `Buy <kind>` -> one button per kind with its gold price `cost(kind) x buy_gold_per_shield`.
- `Jump to city` -> the left jump bar's goto (a cursor only, no ledger row).

## Evidence

EVIDENCE | civ_rules.pdl | trade split: rates in tenths, the sum is always 10
EVIDENCE | civ_rules.pdl | citygap = the smallest Manhattan distance between two cities
EVIDENCE | civ_rules.pdl | terrain yields food/resources/trade
EVIDENCE | civ_rules.pdl | the treasury at the start
EVIDENCE | civ_verbs.pdl | one ledger row RATES
EVIDENCE | civ_verbs.pdl | the luxury, tax and science split of a civ in tenths
EVIDENCE | civ_state.pdl | the ledger is the authority; never delete, never hand-edit
EVIDENCE | civ_state.pdl | a PROJECTION of the fold, safe to delete
EVIDENCE | sidebar_plan.md | Trade: caravans and trade routes between cities, resource trading between civs, a simple market (buy and sell for gold).
EVIDENCE | sidebar_plan.md | no panel ships without its verbs as ops with RULE rows and a harness case
EVIDENCE | sidebar_plan.md | Each panel is a data page of buttons plus read-only lines, each button one verb, each line derived from the ledger.
EVIDENCE | civ_text_head.pdl | Rates must add up to 10
EVIDENCE | civ_text_head.pdl | No rate may be above 6

## Findings

FINDING | VERB | The route verb consumes one caravan and appends exactly one ROUTE row.
FINDING | VERB | The market verb sells a caravan's cargo in a foreign city and appends one TRADE row.
FINDING | VERB | The buy verb spends gold to finish a unit and appends one BUY row.
FINDING | ROW | ROUTE carries no gold, only the unit, the two cities, the civ and the turn.
FINDING | ROW | TRADE carries the cargo and the gold so the fold can apply the one-time payment.
FINDING | RULE | caravan_cost is GUESS 20 and follows the existing unit cost rows.
FINDING | RULE | route_min_dist is GUESS 6 and must wrap east-west like citygap.
FINDING | RULE | market_price is GUESS 2 gold per cargo point.
FINDING | DERIVED | A route's gold per turn is derived from city sizes and is never stored.
FINDING | DERIVED | The Trade panel lines are projections of the ledger that can be deleted and regenerated.
FINDING | CHECK | A route from size 2 to size 3 pays 1 + 1*(2+3) = 6 gold a turn.
FINDING | CHECK | A full caravan sold abroad pays 10*2 = 20 gold.
FINDING | CHECK | Buying a warrior costs 10*2 = 20 gold.
FINDING | PANEL | The Trade panel shows gold, rates, routes, market price and caravans.
FINDING | PANEL | Every Trade panel button runs one verb and the jump button only moves the cursor.
FINDING | RISK | The market needs a contact or peace rule that no given file defines yet.
FINDING | RISK | Caravans are strength 0-0 units and can be lost before they arrive.
