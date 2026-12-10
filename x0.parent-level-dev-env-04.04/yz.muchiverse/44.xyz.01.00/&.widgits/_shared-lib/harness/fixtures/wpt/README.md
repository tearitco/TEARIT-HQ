# wpt - vendored Web Platform Tests slice (2026-12-09)

First yardstick slice: upstream web-platform-tests files fetched from
github.com/web-platform-tests/wpt master on 2026-12-09, vendored under
fixtures/wpt/ mirroring upstream paths. ONLY local change: absolute
/resources/ script srcs rewritten to ../../resources/ so tests run from
file:// in a scratch tree. Upstream is BSD-3-Clause (see upstream LICENSE).

Tests (testharness-based only; reftests are a later slice):
- dom/nodes/ChildNode-before.html — 45 tests, all pass in Chrome (measured)
- dom/nodes/ChildNode-after.html — 45 tests, all pass in Chrome (measured 2026-12-09)
- css/css-flexbox/align-content-horiz-001a.html — 72 tests, all pass in Chrome (measured)
- css/mediaqueries/match-media-parsing.html — 34 tests, all pass in Chrome (measured 2026-12-09)
- css/css-grid/computed-grid-column.html — 1 test, pass in Chrome (measured 2026-12-09)
- css/css-grid/parsing/grid-area-computed.html — 35 tests, all pass in Chrome (measured 2026-12-09; srcs rewritten to ../../../resources/ and ../../support/)
- css/css-grid/parsing/grid-auto-flow-computed.html — 7 tests, all pass in Chrome (measured 2026-12-09; same rewrites)
- css/support/computed-testcommon.js — shared support lib for the computed-style tests (unmodified)
- css/cssom/CSS-supports.html — 11 tests, all pass in Chrome (measured 2026-12-09)
- css/selectors/has-where-computed.html — 1 test, pass in Chrome (measured 2026-12-09)
- dom/collections/HTMLCollection-own-props.html — 8 tests, all pass in Chrome (measured 2026-12-09)
- dom/collections/HTMLCollection-iterator.html — 6 tests, all pass in Chrome (measured 2026-12-09)
- fetch/api/headers/headers-basic.any.js — 23 tests, all pass in Chrome (measured 2026-12-09), run via locally generated headers-basic.any.html wrapper (upstream .any.js unmodified)
- fetch/api/headers/headers-normalize.any.js — 3 tests, all pass in Chrome (measured 2026-12-09, same wrapper pattern)
- fetch/api/headers/headers-combine.any.js — 6 tests, all pass in Chrome (measured 2026-12-09, same wrapper pattern)

Reftests (unmodified, self-contained; run via cases/nb_wpt_reftest.pdl,
chrome SHOT + img_op diff, threshold 0):
- css/css-flexbox/align-content-001.htm + reference/align-content-001-ref.html
- css/mediaqueries/aspect-ratio-001.html + css/reference/ref-filled-green-100px-square.xht

Run via cases/nb_wpt.pdl (NEEDENV NB_WPT_OK, chrome worker). The summary
probe reads section#summary innerText ("Found N tests X Pass ...").
