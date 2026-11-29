# Formulas and numbers from the reports (READ unless marked FITTED)

## Total Performance (q7 Balanced Scorecard, full text). READ, exact.
Total Performance = Financial Performance x Market Performance x Marketing Effectiveness x Investment in Future x Wealth x HR Management x Asset Management x Manufacturing Productivity x Financial Risk x Reputation. A negative indicator makes it 0.
**OBS check:** for all five firms in the real Q4 standings the product of the ten printed indicators equals the printed Total Performance (O-Qarbon 0.037, Thunder Bike 1.910 ...). Test `real Q4 standings` in `selfTests`.
- **Financial Performance** = ((net profit from current operations + gross profit) / 2) / total shares issued. Net profit from current ops = operating profit + investments in the future. Operating profit = gross profit - total expenses (quality, system improvement, advertising, internet, sales force, store, marketing research, shipping, excess capacity, depreciation, R&D; NOT interest or tax). Total shares = executive 25,000 + VC 25,000 + **loan-shark shares** (emergency loan / 100). Q6: (-146,702 + 550,715)/2/52,185 = 3.87.
- **Investments in the future** (per quarter) = cost to open new stores + R&D on brand features and brands + R&D licenses + quality improvements (quality costs - warranty costs) + system improvements + depreciation. Q6: 0+0+0+21,820+0+100,000 = 121,820.
- **Market Performance** = (average market share in the two target segments /100) x (percent of demand served /100). Stock-outs lower "served".
- **Marketing Effectiveness** = (average best brand judgment /100 + average best ad judgment /100) /2. Q6: brand (75+54)/2 = 64.5, ad (75+78)/2 = 76.5.
- **Investment in Future (indicator)** = (cumulative future investments / cumulative net revenues) x 10 + 1. Q6: 1,088,556 / 2,866,607 -> 4.797. Cumulative net revenue = sales revenue - rebates (2,877,875 - 11,268).
- **Wealth** = (retained earnings + common stock) / common stock = 0.737.
- **HR Management** = (compensation satisfaction/100 + (100 - turnover)/100 + morale/100) / 3, compensation satisfaction = mean of supervisor, worker, sales force satisfaction (82, 65, 86 -> 77.81), turnover 33, morale 65.
- **Asset Management** = (sales revenue - rebates + interest income) / total assets = 717,704 / 3,686,386 = 0.195.
- **Manufacturing Productivity** = (reliability judgment/100) x (percent of operating capacity used /100 - overtime share of capacity used /2 /100). Q6: 0.73 x (547/2,935 = 18.6%) = 0.136.
- **Financial Risk** = (equity / (equity + debt)) ^ 0.5.
- **Reputation** = survey score / 100 (0.551).
Q7 report values for O-Qarbon: 3.871, 0.025, 0.705, 4.797, 0.737, 0.701, 0.195, 0.136, 1.000, 0.551 -> 0.002. Best firm 35.654, industry average 18.050.
**OBS:** `scoreCalc` fed the Q7 inputs reproduces all ten within 1.5% and the total (0.0025 vs 0.002 shown; rounding of the inputs).

## Supply side. READ or FITTED
- Printers: 8 units/day = 520 bikes/quarter, 240,000 each; options 0,1,2,3,4,5,7,10 (Set Fixed Capacity). Available the quarter AFTER purchase (Q1 buy -> Q2 depreciation starts). READ.
- Depreciation: 2,400,000 of printers / 24 quarters = 100,000. FITTED (matches 20k, 30k, 50k, 100k, 100k across Q2-Q6: printers x 10,000).
- Unit cost (Results of Manufacturing, Q6): O-Queen 190 materials + 47 labor + 17 overhead = 254; O-Qing 331 (+1 FITTED) + 47 + 17 = 396. READ. Check: 434 x 254 + 113 x 396 = 154,984 vs 154,989.
- Worker productivity 68.4%; effective capacity = planned x productivity (4,290 x 0.684 = 2,935). READ.
- Excess capacity cost = unused effective bikes x 64.24. FITTED: 153,411 / 2,388 = 64.24 = 47 + 17 (labor + overhead): workers on unused capacity are still paid.
- Overtime table (Overtime PDF, 901-bike plant): hours 0..4 -> bikes 617, 687, 749, 804, 851; productivity 73.0, 72.3, 70.9, 69.2, 67.2 %; labor/bike 71.16, 79.87, 87.88, 95.53, 103.13. READ; the model uses the ratios to the no-overtime row. Overtime is used only when demand exceeds normal capacity ("overtime hours used 0.00h" in Q6).
- Stores: 136,000 a quarter with 4 stores (Competitors' Profiles lists O-Qarbon with 4) -> 34,000 each. FITTED. Opening cost 60,000: ASSUMED.
- Sales force: 27 people, 30,974 a year, expense 218,393 -> people x pay/4 x 1.04461. FITTED (the 4.5% is training and benefits).
- Internet marketing 5,542 = 2 pages x 1,000 + organic SEM 2,000 + paid SEM 42 + 1 social x 1,500. The split 1,000 / 1,500 is FITTED to the total; the SEM figures are READ (Competitors' Profiles).
- Advertising 148,402: media placement counts and prices are ASSUMED so the total is exact (`MED` in the engine, residual 402 "ad production").
- CD 1.5% a quarter (12,000 on 799,999). READ. Emergency loan 5% a quarter (10,924 on 218,480), repaid next quarter, and **issues shares at 100** (2,185 loan-shark shares). READ.
- Rebates 0.4415% of revenue (3,129 / 708,833). FITTED. Quality costs 62.14 per bike, shipping 15.54 per bike (Q6 / 547). FITTED.
- Ill-will rule (Demand and Ill Will): net demand = generated demand x (1 - lost-sales % /100 /2). READ.
- Minimum cash + CD 300,000 (the quarter flow in the strategy report). READ.
- Tax: none was paid (losses); loss carry-forward 1,313,614. Rate 30% ASSUMED.
- Customer-needs index table by segment (24 needs x Recreation / Mountain / Speed): READ, shown on the Brand page, not used by the model.

## Rival data (Competitors' Profiles). READ
Total demand Q3 / Q4 / Q6 for the four rivals, price, stores, features, brands, pay, morale, reputation (Reputation PDF), web pages, social media, SEM, sales force. The model's `RIVQ` and `RIVP` tables are exactly these; Q2 (10% of Q3) and Q5 (geometric mean of Q4 and Q6) are ASSUMED, and growth after Q6 (+3% a quarter) is ASSUMED.

## Report-label rule (READ, found 2026-11-28 second pass)
**The sim's "Quarter N" report screens show the results of quarter N-1.** Proof: the q3 Sales screen ("Quarter 3") shows O-Queen revenue 137,764 + O-Qing 70,649 = 208,413 = the income statement's Q2 revenue; the Q7 final reports show Q6 (547 bikes, revenue 708,833). So the profiles printed "Q3" and "Q4" are the results of **Q2 and Q3**. The first build wrongly loaded them as Q3 and Q4 (fixed: `RIVQ`).

## Our own early quarters (READ, from the q3 screens = Q2 results)
- Q2: demand 403 bikes (O-Queen 283 = 70.2%, O-Qing 120 = 29.8%), but only 177 effective bikes could be built (planned capacity 260, productivity 68.2%): sold O-Queen 124, O-Qing 53; stock-outs 159 + 67 = 226 (56% of demand); utilization 100%; no excess capacity. Revenue 208,413. Market share that quarter 31% (ours), rivals 22 / 20 / 22 / ... (chart text partly lost).
- Q3: demand 225, revenue 295,080 (about 227 bikes, no stock-out). Ill-will rule: next-quarter demand x (1 - lost%/2) explains part of 403 -> 225; the rest (less advertising: 28,000 vs 40,000) is unexplained.
- Rivals grew from 57 / 288 / 290 / 252 (Q2) to 402 / 914 / 826 / 1,356 (Q3) to 5,880 / 9,534 / 11,892 / 5,670 (Q6) while stores went 1 -> 4, brands 2 -> 5-6, features 0 -> 4-6.
- Brand judgment is per segment (Recreation, Mountain, Speed): Q2 O-Queen 75 / 1 / 1, O-Qing 49 / 65 / 1; best rival Recreation 79 (City Breaker), Mountain 69 (Ultimate). So O-Queen is the Recreation brand, O-Qing the Mountain brand. Ad judgment likewise (GO-Queen 75 Recreation, GO-Qing 78 Mountain).
- Demand Projection screen: "operating capacity required to satisfy projected demand" 728 for 403 bikes (ratio 1.81, formula not recovered).
- Competitive Capacities (Q2): ours 16 units/day (2 printers), 25% used; rivals 8 / 16 / 8 / 24.

## Cities, stores and segments (READ, 2026-11-29, from q1 Open Stores and Market Potential)
Four cities. Cost to open (one time, paid the quarter you schedule it; the store opens the NEXT quarter) / cost to run (a quarter, once open) / 12-month potential demand by segment (Recreation, Mountain, Speed):
| City | Open | Run | Recreation | Mountain | Speed |
|---|---|---|---|---|---|
| Amsterdam | 136,000 | 44,000 | 5,468 | 3,447 | 3,659 |
| New York City | 200,000 | 62,000 | 5,114 | 4,757 | 3,826 |
| Rio de Janeiro | 90,000 | 17,000 | 4,194 | 3,177 | 1,942 |
| Bangalore | 84,000 | 13,000 | 3,491 | 2,438 | 2,447 |
**OBS check (exact):** scheduling Amsterdam in Q1, Rio in Q2, New York in Q3, Bangalore in Q4 gives store expense 136,000 / 134,000 / 261,000 / 207,000 / 136,000 / 136,000, which are the six reported quarters. The old "4 stores x 34,000" was a coincidence. With Amsterdam scheduled in Q1, the new-game Q1 loss is exactly 184,000 (the real Q1 net income) and cash is 36,000 (the real Q1 balance sheet shows 36,001). Test: `city store model reproduces ...` and `new game Q1 reproduces the REAL first-quarter loss`.
