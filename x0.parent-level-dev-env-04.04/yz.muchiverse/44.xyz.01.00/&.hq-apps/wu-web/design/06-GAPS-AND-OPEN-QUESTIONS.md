# Gaps and open questions

## Screens / rules the real sim has that are not built
The REAL city split of the sales force (a split exists since 2026-11-29 but it is an assumption) and the REAL per-city demand screen (a projection by city exists since 2026-11-29 but its split is an assumption); (stores and segment potential are built since 2026-11-29; the three segments are modelled only through brand segment and potential weight); brand design attributes (the Customer Needs table is shown but not used); designing new brands; the real Design an Ad / Check Ad Claims screens (ad copy is a choice of the need the ads stress, ASSUMED; extra ad dollars raise the overall judgment, ASSUMED), ad judgment per segment; Organic / Paid SEM mechanics and Number of Searches; web page management; quality inspection by component (a read-out of the fitted quality cost exists, no dial); production simulation and brand production; supervisor compensation as a decision; employee morale drivers (an Employee survey page shows the modelled values; the curves are fitted, there is no survey screen in the reports); Conscious scorecard; Stock History and Market Cap (the stock price); Players' Standings across quarters; Follow-up Study / Buy Market Research; the loss of demand "Competitors in City" detail; Demand Projection screens (current / next quarter).

## Contradictions and unknowns in the data (do not paper over)
1. ~~Q3 / Q4 "Total Demand" 403 / 225 did not match revenue~~ **RESOLVED 2026-11-28:** the "Quarter N" screens show quarter N-1 (see `02`). Q2 demand was 403 with only 177 built (stock-out), Q3 demand 225 = the ~227 bikes the revenue implies. Still unknown: the demand-projection formula (728 capacity for 403 bikes) and why Q3 demand fell to 225 beyond the ill-will rule.
2. ~~Store count mystery~~ **RESOLVED 2026-11-29:** stores are four cities with opening and running costs (see `02`); the model now reproduces all six reported store expenses exactly.
3. **Q7 report market performance 0.025 vs the worked example 0.03** (rounded shares 3 vs 2.5): the test uses the unrounded 2.5.
4. The post-mortem docs (`XO/31.Nov/nov-28/agy-28/3.wu-post-mortem`) conclude "cut and shrink"; the model says otherwise. Treat both as hypotheses until the demand screens (A1-A6) are read.

## Suggested next steps (cheapest evidence first)
1. Read the unread q3 / q4 PDFs listed in `01`; rebuild A1, A3, A6, A9 from them and re-run the Rescue lab.
2. Fit the demand curve to our own six quarters (spend vs units) with the Demand Projection series.
3. Add the three segments and the two target-segment shares (Market Performance uses them).
4. Replace rival growth with the actual per-quarter rival numbers if more profiles exist.
5. Then port the engine into the house (a C op + event pages per the house rules: every rule is an op, the ledger is the authority). The engine's pure functions are the spec.

## New-game gaps (2026-11-28 third pass)
- The real Q1 expense lines (store 136,000, brand design 60,000, loss 184,000) are not reproduced exactly: the model charges 60,000 to open a store and 34,000 a quarter to run it. The Q1 / Q2 store expense in the reports (136,000 / 134,000) with 1-2 stores suggests ~68,000 per store early; reconcile from the Open Stores screens.
- Q2 menu items not built: employee survey plan, inspection of key components (shown as the Quality page without choices), purchase of market research (no screen), a second store for Q3 is the Stores page only.
- Market research screens (price willing to pay, market potential, industry news Q1) lost their charts in the PDFs; only the customer-needs table is shown.
- Brand names, several brands per segment, brand attributes (customer needs) are not designable.
- Hire sales people is a total count, not per city.
- Segments and cities remain unmodelled; the Strategy page records the two target segments but the model does not use them.
