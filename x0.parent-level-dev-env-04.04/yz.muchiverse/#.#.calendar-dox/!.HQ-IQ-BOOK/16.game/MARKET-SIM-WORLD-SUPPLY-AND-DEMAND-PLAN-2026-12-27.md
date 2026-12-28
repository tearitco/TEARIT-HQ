# World supply and demand: the plan (2026-12-27)

Status: step 1 is built (section 8); the rest is design. Labels: **OWNER** = said by the owner, **READ** = read in a file, **PROPOSAL** = our plan, **OPEN** = not decided.

## 1. The owner's words (OWNER, 2026-12-27)

> "is there no in house plan for this in wsr preferred documentation? i told the other agent supply and demand should be based on a global supply of all goods on planet, from data, and needs of consumers on planet. basic population pool and later they can be used as workers/ realestate customers etc."

So: supply is the planet's real supply of goods, taken from data. Demand is what the planet's consumers need. Consumers start as one population pool. The same people are later workers, real estate customers and more.

**OWNER, same day, after reading the plan:**

> "pop, and planetary resources for w/e universe will be set or default (like civ etc, its gonna be a sligthly bigger game in our hands than classic but we can have 2 modes thats best way 2 handle"

So: people and planetary resources belong to the chosen universe, which the player sets or leaves at the default (as in a civilization game). Our game is somewhat bigger than the reference, and the two live as **two modes**.

## 2. What was already written (READ)

| Where | What it says | State it claims |
|---|---|---|
| `WSR_PAL-PREFERED/SOCIETY-ECONOMY-ARCHITECTURE.txt` s.2, s.4, s.11 | population pool, aggregate by default; demand = population x per-person need; pool supplies labour; commodity list is data, the rest in one "bulk" bucket; start with wheat | planning |
| same, s.0.75 | where WSR and our design differ, offer a choice: `classic`, `new`, `learn` | standing rule |
| `WSR_PAL-PREFERED/docs/ECONOMY-INTENT.md` s.4, s.11 | jobs and unemployment feed demand; abstract and detailed modes; **prices only from matched orders, never a formula** | intent |
| `WSR_PAL-PREFERED/docs/OPERATING-INCOME.md` | goods market, household districts, wages, production that follows sell-through | the doc and code headers say parts are built (`ops/goods_quote.c`, `goods_settle.c`, `goods_sink.c`); not run by us |
| `WSR_PAL-PREFERED/docs/LONG-RANGE-SHAPE.md` s.5 | employees and homelessness come from facts that already exist, not new flags | long term |
| `08-roadmap/design-docs/DSR-SIMULATION-DESIGN.md` s.2, s.10 | food, water, clothes, shelter as commodities with a daily per-person need; shortage raises price, then founds producers | design, one step built in alpha |
| `16.game/EARTH-POPULATION-AS-ENTITY-PIECES-...-2026-12-20.md` | real places on the Earth page; people and buildings as pieces | partly built |

**Not found anywhere we searched** (tracked docs on this branch, and a phrase search of `claude`, `claude-alpha`, `kilo`, `grok`): supply measured as the **whole planet's** supply of goods **from real data**, and needs taken from data about real consumers. This document adds that.

## 3. PROPOSAL: three tables and a monthly balance

### 3.1 Data (rows, shared by every game, never copied per player)

- `GOOD | id | unit | world supply a year | source | data year`
- `NEED | good | amount per person a year | tier | price response | income response`
  tiers: survival (food, water, clothing, shelter, energy), comfort, luxury
- `POOL | region | people | working age | employed | income a person | source | data year`
- `BULK` one row for everything not yet tracked one by one

Every number carries its source and year. A number with no source is written as our guess.

### 3.2 The balance, once a game month

```
supply = capacity x how hard it is being run
demand = people x need x price effect x income effect
stock  = stock + supply - demand
price  : rises when stock covers fewer months than normal, falls when it covers more
capacity: grows after a delay when price is above cost, shrinks when below
jobs   = capacity / output per worker ; wages are the pool's income next month
```

The delay between price and new capacity is what gives cycles: supply cannot answer quickly, so prices overshoot and come back.

Two rules that must be tested: goods are conserved (made = used + change in stock), and money is conserved (wages and spending move, they are not created).

### 3.3 Conflict to settle first (OPEN)

`ECONOMY-INTENT.md` says no price formula, only matched orders. `SOCIETY-ECONOMY-ARCHITECTURE.txt` s.4 says a value formula times a supply/demand multiplier. The balance above is a formula. PROPOSAL: the balance is the `abstract` mode (fast, works for a whole planet), and matched orders stay the `detailed` mode, as `ECONOMY-INTENT.md` s.11 already allows two modes with the same income statement.

## 4. How the desk game (DSR) uses it (PROPOSAL)

- **A game option**: `Economy: Classic` (today's behaviour, mirrors the reference game) or `Economy: Supply and demand`.
- The five traded commodities (crude oil, gold, silver, wheat, corn) take their price from the balance.
- A company earns its share of its industry's sales. Today's industries map like this: Food to food goods; Mining to metals; Utilities to power and water; Textiles to clothing; Household goods to household items; Shipping to the tonnage all goods move; Banking, Insurance and Software are services, measured in money rather than units.
- The search test the reference game has, "industry supply and demand improving", becomes real: demand is growing faster than capacity.
- A screen shows supply, demand, stock and people for each good.

## 5. Data sources (checked by web search 2026-12-27; nothing downloaded)

| Need | Source | Licence / note |
|---|---|---|
| food and farm goods | [FAOSTAT food balances](https://data.fao.org/catalog/dataset/2f264bb6-1238-459a-bf8b-0e2d0a16804a), 2010 to 2023 | [CC BY 4.0](https://www.fao.org/contact-us/terms/db-terms-of-use); some countries missing |
| metals and minerals | [USGS Mineral Commodity Summaries 2026](https://pubs.usgs.gov/publication/mcs2026) | US government work |
| crude oil and energy | [EIA International Energy Statistics](https://www.eia.gov/todayinenergy/detail.php?id=67844) | US government work |
| people | [UN World Population Prospects 2024](https://www.un.org/development/desa/pd/world-population-prospects-2024) | check the current revision and its terms |
| spending, income, manufactured goods, services | not chosen yet | OPEN |

"All goods on the planet" has no single data set. Services and most manufactured goods are published in money, not units, so they go in as money values or in the bulk row.

## 6. Build order (PROPOSAL, each step testable)

1. Data rows for the five commodities and the world pool; the balance as one C op that reads a folder; test: halve the wheat crop, the price rises and stock falls.
2. DSR option; the five commodity prices come from the balance; the supply and demand screen.
3. Company earnings from industry sales; the database search test.
4. Workers: jobs, wages, unemployment.
5. Real estate: homes, rent, the pool as customers.
6. Regions and governments, trade between them, currencies.
7. Individual citizens as pieces on the Earth page, only when watched.

House rules it must keep: every change to game state is a ledger row (no ghost data); C ops and `.pdl`, no Python; one op shared by DSR and WSR preferred, not two copies.

## 7. Open questions for the owner

1. Is real data only the **starting point** (the game then runs on its own), or should the game be refreshed from new data?
2. Price from the balance first, or from matched orders from the start (s.3.3)?
3. One **world** pool first, or regions or countries from the start?
4. Real Earth countries, or invented civilizations fed with real totals?
5. Which goods after the five traded ones?

## 8. Step 1 as built (2026-12-27)

- **Modes (owner: "classic or custom"):** Game Options, `Economy: Classic / Custom`. Classic is unchanged. Custom shows `Universe:`, `People:` (default, 50, 100, 150, 200, 300%) and `Reserves:` (default, 25, 50, 100, 200, 400%; oil and metals still underground only). All apply to the next new game.
- **Universe file:** `44.xyz.01.00/&.hq-apps/dsr/universe.pdl`: people and growth, and for each of crude oil, gold, silver, wheat and corn the yearly output and use, months of stock, years of reserves, build delay and demand response, with sources. Universes in it: Earth (default), Crowded, Lean, Rich; add a `UNI` line for your own.
- **Ledger:** a new game copies the chosen universe into `WORLD`, `WFLAT` and `WGOOD` rows, so a saved game keeps its world even if the file changes.
- **Balance:** `&.widgits/_shared-lib/world_balance.c` (integer, text-included by the desk; meant for WSR preferred too). The five commodity prices head for the price the world's stocks give.
- **Screen:** World Screen (under Game Options) shows the world supply and demand.
- **Tested:** desk cases `classic-game-has-no-world` and `supply-*`: the universe reaches the ledger; with half the wheat crop, stock falls from 4.1 to 0.9 months, the price rises from 5.00 to 8.72 and planting goes from 411 to 655 in ten months. A 50-year run of each universe stayed between 0.3x and 3x of the usual prices; Lean runs its mines and wells down and metals roughly double.
- **Not yet:** no jobs, wages, homes or regions; money is not yet conserved between buyers and sellers.

Answers to section 7: two modes, and the universe is set or default (questions 1 and 4). Still open: 2 (formula first is what was built), 3 (one world pool is what was built), 5.

## 9. Company earnings (step 2, 2026-12-27)

All links and numbers here are ours, chosen to be simple; change them as play shows.

| Industry | Follows | Better when |
|---|---|---|
| Mining | gold and silver (sells) | dear |
| Food | wheat and corn (buys) | cheap |
| Shipping, Utilities | crude oil (burns) | cheap |
| Household goods, Textiles, Software | nothing modelled yet | |
| Banks, insurers, funds | not tested | |

- **Custom only:** each month an industrial's earnings change by up to 0.5% of its book value, in step with how far the prices are from usual. Classic earnings are unchanged.
- **Screen:** Industry Projection shows the price, whether it is better than three months ago, and the monthly effect.
- **Search:** `Supply/demand up` keeps industrials whose situation beats three months ago (the reference help says banks, insurers and holding companies are not tested). Works in both modes.
- **Seen in a 40-year run:** in Lean, where metals stay about twice as dear, miners' book values end about three times Classic's; in Earth they end about a quarter higher. Food firms end about a tenth lower.
- **Not yet:** volume (a miner with a run-down mine sells less), wages, jobs, homes, regions.
