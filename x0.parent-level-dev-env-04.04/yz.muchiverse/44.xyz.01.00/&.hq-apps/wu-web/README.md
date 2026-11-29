# WU web: the WGU "Marketplace" business sim, as one HTML page (2026-11-28)

**Live page: https://jbro885wgu.github.io/wu-sim/** (repo: https://github.com/jbro885wgu/wu-sim, published from its root; this folder is the house copy).

`docs/index.html` is the whole app (no build, no server, no network). Open it in a browser or publish `docs/` as a GitHub page.

- **Finished game:** "Continue the finished game" loads O-Qarbon after Q6 from the Q7 report PDFs (income statement, balance sheet, cash flow, all six quarters).
- **New game:** Q1 with 1.5M cash. **Save / load:** plain `.txt` with a checksum (an edited file is noticed). `#lab`, `#acct`, `#model` etc. deep-link to a page.
- **Rescue lab:** runs six plans from the current state side by side. **Model page:** nine self-checks run in the browser, including a control that must fail.
- **What is real and what is assumed:** supply side (printers, labor, overhead, excess-capacity charge, depreciation, stores, CD, emergency loan) is fitted to the reports and replays the Q6 income statement to within 0.1%. Demand response (advertising, price, reputation, stores) is an ASSUMPTION calibrated to Q6 sales; the dials are editable. Competitors are not simulated.
- **Finding (model-dependent):** the post-mortem's "cut marketing 50%" loses money in this model at every dial setting tried; growing volume into the idle printers (plan F) is the only plan that turns profitable. See the Rescue lab page.
- Publishing: copy `docs/index.html` to the root of the `wu-sim` repo (Pages serves the root of `main`).
