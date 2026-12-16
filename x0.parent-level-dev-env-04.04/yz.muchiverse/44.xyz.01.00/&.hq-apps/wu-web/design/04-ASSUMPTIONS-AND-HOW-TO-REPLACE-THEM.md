# Assumptions and how to replace them (everything ASSUMED, where it lives)

All in `<script id="engine">` unless noted. Replacing one: change the value, run `selfTests` (the Q6 replay must still pass), then the browser drive test.

| # | Assumption | Where | Evidence that would replace it |
|---|---|---|---|
| A1 | Demand reach = 1 - exp(-S / x0), x0 = 3,000,000; marketing carries over 40% a quarter | `DIAL0.x0`, `DIAL0.decay`, `demandOf` | Demand Projection (current / next quarter) PDFs; the per-quarter demand series of our own firm (Q2-Q6) with the matching spend |
| A2 | Internet dollar = 4 ad dollars in reach | `DIAL0.netW` | Organic SEM Results PDFs (clicks per budget) |
| A3 | Price: customers tolerate +10% over Q6 price, then lose demand with elasticity 3; below it a mild bonus (0.6, capped 1.25) | `DIAL0.wtp/elU/elD`, `priceG` | Price Willing to Pay (graphs lost), Price Judgment, Competitors' Prices |
| A4 | Reputation drives demand as (rep/55)^1.5 (capped 1.6) | `DIAL0.repExp` | Reputation history vs demand across quarters |
| A5 | Reach of stores: share of the brand segment's potential in OPEN cities + 25% web floor for the rest; segment potential used as a relative weight (city table itself is READ) | `coverage()`, `demandOf` storeF | Competitors in City, per-city demand (the q4 Detail-by-city profiles) |
| A6 | R&D feature = +7% demand and +3.5 brand-judgment points, max 6, cost 40,000 | `DIAL0.featW`, `K.featCost`, `bj0 + 3.5 x feat` | Brand Judgment, Product Review PDFs; the real price of a feature (Design Brand screen) |
| A7 | Ad design: 5,000 per ad-judgment point, permanent | `step` (`ns.adj`), ads page | Ad Copy Judgment, Design an Ad |
| A8 | Reliability = 55 + 18 x cumulative system improvement / 105,000 (one data point: 105,000 -> 73) | `rel()` | Reliability Judgment PDF, System Improvement screens |
| A9 | Worker satisfaction 70 + 21 x (pay ratio - 1); turnover 33 - 21 x (ratio - .765); morale target 65 + 30 x (ratio - .765), moves half the gap a quarter | `step` | Employee Survey Results, Employee Morale PDFs (pay vs satisfaction for all firms) |
| A10 | Productivity = 0.684 x pay-index^0.6 (cap 95%) | `prod()` | Production Productivity (q3) and Production Payroll |
| A11 | Rivals: Q2, Q3, Q6 are READ (after the report-label correction); Q4 and Q5 are geometric steps between Q3 and Q6 (ASSUMED); +3% a quarter after Q6; no reaction | `RIVQ`, `rivals()` | Players' standings per quarter, Competitors' Profiles for other quarters |
| A12 | Segment shares: one market, segment share = total share x 1.84 | `K.shareK` | Market Share by segment (q3 4.1 has the chart text lost; q4 Market Share Q3/Q4) |
| A13 | Media prices per placement, hire 3,000, lay-off 4,000, store opening 60,000, warranty 35.8% of quality cost for new quarters, tax 30%, conventional loan 2.5% a quarter | `MED`, `K`, `DIAL0` | the Hire Sales People / Open Stores / Major Media Placement screens |
| A14 | Market growth when offers improve: T = T0 x (sum attractiveness / base)^0.4 | `DIAL0.mkt` | Market Potential + total market series |
| A15 | Allocated history: the per-quarter split of future investments in Q1-Q5 (totals are exact: 1,088,556) | `history0().fut` | the per-quarter Balanced Scorecard drill-downs (q3, q4 have them) |

How to test an assumption without trusting it: Model page -> change the dial -> Rescue lab -> does the plan ranking change? Rankings that survive every dial are robust; the plan-F-beats-plan-B result survived x0 in {2M, 3M, 5M}, decay in {0.2, 0.4}, wtp in {0, 0.1}, elU in {3, 5} (OBS, see 05).

| A6 | Sales force split by city (8/8/6/5) and its effect on reach (^0.3, 0.5 to 1.25) | `BASEALLOC`, `ALLOCEXP`, `gfac()` | the per-city sales force in the Competitors in City / Hire Sales People screens |
| A7 | Ad copy effect: half the shortfall against the segment's best need | `adCopyF()` | Design an Ad, Check Ad Claims, ad judgment by segment |
