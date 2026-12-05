# WU web: the WGU "Marketplace" business sim, as one HTML page (2026-11-28)

**Live page: https://jbro885wgu.github.io/wu-sim/** (repo: https://github.com/jbro885wgu/wu-sim, published from its root; this folder is the house copy).

`docs/index.html` is the whole app (no build, no server, no network). Open it in a browser or publish `docs/` as a GitHub page.

- **Design record for the next agent: `design/` (sources, formulas, decisions, assumptions and how to replace them, results, gaps, test recipe).**
- **New game follows the real quarter-by-quarter unlock:** Q1 set-up only (cash, no inventory, no product: design brands, schedule a store, buy printers), Q2 test market, Q3 internet and reports, Q4 R&D and investors; a Getting started checklist shows the quarter's real tasks; Final check blocks a submit that cannot work.
- **Parity:** scoring = the report's exact formulas (Total Performance = product of ten indicators); decision screens: company, goals and strategy, compensation, sales people, brands/R&D, price and priority, advertising/media, web/SEM/social, stores, capacity, overtime, system improvement, finance; reports: industry news, market share, competitors, demand impact factors, balanced scorecard, standings, ratios, graphs. Not built: segments and cities, ad copy and claims, full SEM engine, Conscious scorecard (see `design/06`).
- **Finished game:** "Continue the finished game" loads O-Qarbon after Q6 from the Q7 report PDFs (income statement, balance sheet, cash flow, all six quarters).
- **New game:** Q1 with 1.5M cash. **Save / load:** plain `.txt` with a checksum (an edited file is noticed). `#lab`, `#acct`, `#model` etc. deep-link to a page.
- **Rescue lab:** runs six plans from the current state side by side. **Model page:** nine self-checks run in the browser, including a control that must fail.
- **What is real and what is assumed:** supply side (printers, labor, overhead, excess-capacity charge, depreciation, stores, CD, emergency loan) is fitted to the reports and replays the Q6 income statement to within 0.1%. Demand response (advertising, price, reputation, stores) is an ASSUMPTION calibrated to Q6 sales; the dials are editable. Competitors are not simulated.
- **Finding (model-dependent):** the post-mortem's "cut marketing 50%" loses money in this model at every dial setting tried; growing volume into the idle printers (plan F) is the only plan that turns profitable. See the Rescue lab page.
- Publishing: copy `docs/index.html` to the root of the `wu-sim` repo (Pages serves the root of `main`).
