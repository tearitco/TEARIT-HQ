# WU design record (read this first, 2026-11-28)

Why this folder exists: the page `../docs/index.html` is a reconstruction of the WGU "Marketplace" business simulation (the O-Qarbon bike company). Part of it comes from the school's own report PDFs, part is my assumption. A later agent with more reference material (more PDFs, screenshots, the real sim, a different run) should be able to tell which is which and replace the assumptions one at a time without re-deriving anything.

Labels used everywhere: **READ** = taken from a report PDF; **FITTED** = a constant solved so the model reproduces a number in the reports; **ASSUMED** = my choice, no evidence; **OBS** = I ran it and looked.

| File | What is in it |
|---|---|
| `01-SOURCES.md` | which PDFs were read, which were NOT, where they live |
| `02-FORMULAS-FROM-THE-REPORTS.md` | every rule and number taken from the reports, with the derivations of the fitted constants |
| `03-DECISIONS.md` | the design decisions (what, alternatives, why), in order |
| `04-ASSUMPTIONS-AND-HOW-TO-REPLACE-THEM.md` | each assumption, where it lives in the code, what evidence would replace it |
| `05-RESULTS-LOG.md` | what was run and observed, with dates |
| `06-GAPS-AND-OPEN-QUESTIONS.md` | screens and rules not built, contradictions in the data, next steps |
| `07-TESTING-AND-PUBLISHING.md` | how to run the tests, the save format, how the repo and the page are published |
| `test-drive.html`, `selftest-node.js` | the browser drive test and the node engine test (JS, no Python, no shell) |

Code map (all in `../docs/index.html`, one file, two script tags): `<script id="engine">` = pure functions (no DOM): `step` (one quarter), `scoreCalc` (the ten indicators), `demandOf` (the only demand model), `calibrate`, `STRATS` (rescue plans), `selfTests`, `saveText/loadText`. `<script id="ui">` = pages (`VIEW`), drawing, save/load buttons.
