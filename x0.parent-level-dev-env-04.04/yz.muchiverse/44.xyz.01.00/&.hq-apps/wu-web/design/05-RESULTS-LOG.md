# Results log (OBS = I ran it and read the output)

## 2026-11-28 deck
- Ten real photographs opened and read (new-game start, final check blocking, Q1 result -168,000, Q2 price page, scorecard, competitors, rescue lab, model self-test 21/21, assumptions, GitHub design folder). Found and fixed two page defects while photographing: new-game price page said "Q6 price"; lab table clipped (labels now wrap).
- Audio verification is in the build report (see the XO folder note in D20).

## 2026-11-28 third pass: new-game experience
- Engine self-tests now 21/21 (added: new-game Q1 loss exactly 168,000 with 2 stores, 2 printers, CD 800,000 and two brands; Q1 cash 52,000; a CONTROL that skipping brand design changes the quarter by exactly 60,000; Q2 auto stock 500,000 with the 2 scheduled stores running at 2 x 34,000; a CONTROL that with no brand ever designed Q2 sells 0 vs 80).
- Browser drive test: 25 checks, all PASS, including: Q1 menu has no price / ads / hire / scorecard / competitors / lab; bottom bar has no revenue or Total Performance in Q1; Submit blocked until a brand is designed; all 7 tasks tick; Q1 loses exactly 168,000; Q2 opens price / ads / hire, still hides scorecard and web; Submit blocked until prices are set; Q3 opens web and reports; balance sheet balances every quarter; R&D opens from Q4.
- Found while testing: in Q1 the share formula divided 0 by 0 (no sales, rivals at 0) and the 402 "ad production" constant was charged with no ads; both fixed.
- Screenshots read: Getting started and Brand management for a new company.

## 2026-11-28 second pass: demand screens
- Read Demand Projection, Brand Judgment, Ad Copy Judgment, Sales, Results of Previous Quarter, Competitive Capacities. They give structure (judgments are per segment; Q2 was capacity-limited with 56% stock-out) but NOT the demand function: the charts and the projection formula did not survive the PDF text.
- **Found and fixed an off-by-one:** the sim's Quarter N screens show quarter N-1. The rival series is now Q2 = 57/288/290/252, Q3 = 402/914/826/1356. Q6 and the whole replay are unchanged (self-test 16/16 still pass).
- Our own history now explains the finished game: we LED at the start (31% share, 403 bikes wanted in Q2) but could build only 177 (2 printers), so 226 bikes of demand were lost; ill will and a thinner marketing budget followed while every rival added stores, brands, features and web presence.

## 2026-11-28 build
- **Engine self-tests: 16 of 16 pass** under node (`selftest-node.js`) and in the browser (Model page). They include: Q6 replay (units 434 + 113, revenue 708,833 exact, COGS within 0.2%, excess capacity within 1%, advertising / internet / sales-force rebuilt exactly, net income -256,486 vs -256,522), a CONTROL (3 stores must fail the net-income check), the scorecard replay (all ten indicators within 1.5%, total 0.0025 vs 0.002), a CONTROL (10x fewer shares changes Financial Performance), the real Q4 standings identity (product of ten = total, 5 of 5 firms), balance sheet balances for 8 quarters with a printer purchase and an equity raise, stored history sums, cumulative future investment 1,088,556, and the overtime table.
- **Browser drive test: 16 of 16 pass** (`test-drive.html`): boot, submit a quarter, save text, load, hand-edit flagged, non-WU text refused, new game, balance sheet each quarter, lab runs six plans, model page all PASS, all 37 page entries render with no `undefined` or `NaN`, v1 save accepted, 200% operating capacity does not crash.
- **Rescue lab, finished game from Q7, 8 quarters, default dials (Total Performance at Q14 / last-quarter net income):**
  A do nothing 0.001 / -272k (takes emergency loans, utilization 19%); B post-mortem plan 0.002 / -126k; C right-size only 0.012 / -104k; D right-size + marketing +40% 0.027 / -77k; **F rescue like the rivals 0.475 / +489k (cumulative +2.93M)**; G = A. The real rivals score 11 to 36, so even the best plan is far below them; the finished game scored 0.002.
- **Reading:** the post-mortem's "cut ads and sales force 50%" loses in this model at every dial setting tried (it shrinks gross profit while stores 136k, depreciation 100k and research 15k stay). The scorecard explains why: Manufacturing Productivity = reliability x capacity used (19% -> ~97% when right-sized, x5) and Market Performance is share-based; neither improves by shrinking. The lever that matters most in the model is volume into the idle printers via the channels the rivals use (internet, features, pay). **This conclusion rests on assumption A1-A6**; see `04`.
- Dial sensitivity (earlier model version, same ordering): plan F beat plan B for x0 in {2M, 3M, 5M}, decay 0.2, wtp 0, elU 5; it was profitable in all of them.
- Published: https://jbro885wgu.github.io/wu-sim/ (HTTP 200, header link present, screenshot read).

## 2026-11-29 cities and segments
- Found the real store model in the q1 Open Stores / Market Potential screens (four cities, opening and running costs, potential by segment). Engine self-tests 22/22 (added: the six reported store expenses reproduced exactly; the new-game Q1 loss is now exactly 184,000, the real Q1 net income, cash 36,000 vs the real 36,001). Browser drive test 25/25 after updating it to the city flow. The finished-game replay is unchanged (net income -256,486 vs -256,522).

## 2026-11-29 read-out pages and the in-house Rescue lab
- New pages: Demand projection by city, Employee survey, an advertising-judgment card on Ads and a quality inspection card on Quality. They show numbers the model already computes; the city split of demand, the 25% web reach (`WEBF`) and the ad-judgment rule are ASSUMPTIONS and say so on the page. A page that printed NaN (a missing dial) was caught by the drive test and fixed. Browser drive test: 32 checks, all PASS. Engine self-tests unchanged (22/22).
- In-house: `wu_op rescue <plan> <quarters>` ports plans A-D and F; the house case `wu` (38 checks) pins each against the web engine.

## 2026-11-29 sales people by city and ad copy
- Both added, both ASSUMED and neutral at the default. Engine self-tests 24 PASS (new: lopsided split 547 -> 369, worst ad need 547 -> 511, defaults neutral). Browser drive test 35 checks PASS (new: hire page split, ad copy card, save/load of the new draft keys). House case `wu` 42 checks PASS: the C op reproduces 369 and 511 and the unchanged 547, and plan F is unchanged (357,400 in quarter 9).
