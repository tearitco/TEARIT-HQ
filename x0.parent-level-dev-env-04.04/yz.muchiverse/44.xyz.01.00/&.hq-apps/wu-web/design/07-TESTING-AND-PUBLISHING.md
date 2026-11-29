# Testing, save format, publishing

## Node engine test (no browser)
`node design/selftest-node.js` extracts `<script id="engine">` from `docs/index.html`, runs `selfTests()` and prints PASS / FAIL per check. Exit code 1 on any FAIL.

## Browser drive test
`google-chrome --headless=new --no-sandbox --allow-file-access-from-files --virtual-time-budget=8000 --dump-dom "file://$PWD/design/test-drive.html"` and read the `<pre id="o">` block. It iframes `../docs/index.html`, calls the page's own functions and prints PASS / FAIL lines (35 checks: finished game, save/load, the whole new-game Q1 to Q6 path, lab, every page). Use a FRESH `--user-data-dir` each time: the page autosaves to `localStorage` and a reused profile starts in an old game (a stale profile once gave screenshots of the wrong game).
Screenshots: `--screenshot=out.png "file://.../docs/index.html#bsc"` (`#<page>` deep-links any page; `#lab` also runs the lab).

## Save format (`WU-SAVE v2`)
Lines: `company=`, `scenario=`, `S|k=v|...` (state), `D|...` (draft), `I|...` (dials), `N|text` (notes, `\n` escaped), `T|k=urlencoded|...` (goals and strategy), `H|...` one line per quarter (the history row), `sum=<fnv1a hex of all lines above>`. A wrong checksum = the file was edited: the page asks before loading. v1 files load with missing fields defaulted.

## Publishing
The house copy `&.hq-apps/wu-web/docs/index.html` is the edit location. Publish: copy `docs/index.html` and `design/` into a scratch clone of `github.com/jbro885wgu/wu-sim` (never beside the house), commit with the GitHub noreply author, push `main`; Pages serves the repo root (`index.html`, `.nojekyll`). URL: https://jbro885wgu.github.io/wu-sim/ . Repo pinning to the profile is a web-only action (no API). No credentials or personal data in the repo.
