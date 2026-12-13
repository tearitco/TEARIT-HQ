# 02 — Architecture


- `AGENT-TOOLBOX-AND-CONTROLS.md` — **start here when you drive, test or commit**: every agent tool (commit_scoped, cpu_gate --stop-engines, bv_session_sync, growth_probe, xo_export, board_ctl freeze/thaw/engine-key, harness INCLUDE/SNAPSHOT) with its proof case, the three key paths, the board controls (Enter, Tab, 9, Esc-first, lock to hero) and the runtime files already capped.
- `PLAYTEST-DESK-AND-PCHQ.md` — how a book:page is playtested. Taskbar
  cell 9 (play / stop / reset) and the PC-HQ Player dropdown write
  the same `khtpm_play_mode.state.txt`. An entity's own play control
  is the individual test. `play_event.sh` is not this button.
- `CENTROID_GOLD_STD.md` — **the current gold-standard rendering
  architecture.** Read this before touching any khtpm-family
  renderer/manager code. Moved verbatim (`git mv`) from
  `44.xyz.01.00/CENTROID_GOLD_STD.md`.
- `XHTPM-PARSER-REFERENCE.md` — **complete xhtpm/khtpm feature
  inventory**: every tag/attribute, the `${var}`/`<repeat>`/`show=`
  template pipeline, `<module>` projector contract, every reserved
  `onclick` verb, the 4 layout modes, nav/focus model, CSS subset, a
  hard-limits table (buffer sizes + overflow symptoms), and a
  feature-gap matrix vs. tpmos chtpm. Does NOT cover performance/
  optimization — see `RENDERER-MODULARITY-AND-PERF-AUDIT.md` for that.
- `RENDERER-MODULARITY-AND-PERF-AUDIT.md` — audit of
  `khtpm_core_render.c` + the shared-lib files against
  `CENTROID_GOLD_STD.md`'s own rules AND a plain readability/reuse bar
  (not just the letter of the no-per-app-C rule): remaining `g_is_*`
  globals, copy-pasted logic, per-pixel/per-tick performance waste, and
  a concrete "could this convert to the ops/manager+projector pattern
  events-hq and pchq-board already prove out" assessment for `tp_main()`
  (TILE MODE). Audit only, nothing fixed as part of it.
- `BOARD-SIDEBAR-HOTBAR-AND-SELECTION-UI-2026-11-20.md` — **board chrome mastery** (left pin categories, sprite rows, last-pick as a feed key, hotbar vs game bar, empty tokens). Decision D98. Read before adding a sidebar to a board.
- `XHTPM-WINDOW-BUILD-GUIDE.md` — **how to build an HQ window the blueprintz way** (2026-10-20): the three-part shape (static template, manager, click side), why each technical choice, the palette and layout rules, cli_io arming, how to test headless then through the relay, the pitfalls hit, a new-window checklist.
- `BLUEPRINT-EVENT-PAGES-GUIDE.md` — **what a blueprint is, incl. common events and plugins** (2026-10-21): event package = IR + trigger + compiled pal + per-command wrapper, run by prisc, which execs C ops; the registry as the command vocabulary; game verb pages (`fire`, manifest, verbgen, safety net); three ways to edit through one write path; pitfalls; what a blueprint can and cannot do; checklist for a new game.
- `X11-HQ-LINUX-DEFAULTS.md` — how the house image, video, and audio windows get onto the Linux application list, and what is still missing before one of them can be the default instead of VLC. Document only. Not installed.
- `X11-HQ-APP-DESIGN-WISDOMS.md` — **"how it actually feels to build
  one."** §0 points at the runnable copy-paste skeleton
  (`44.xyz.01.00/&.hq-apps/_template-hq/`) and the five non-obvious
  must-haves (sidebar+panel ⇒ chrome + taskbar entry; `database-window`
  ⇒ persistent; `<repeat>` bind name = key prefix; `<module>` exec
  contract; the `&`-path / `sh -c` menu-row gotcha). Then the deeper
  layer: delegating the manager to a fresh agent, cross-app comms via
  published state, `dispatch()` verb blocks, buffer limits.
- `RENDERING-ORIENTATION.md` — how the khtpm merged binary actually
  works today (the "current, not-yet-ideal" companion to the gold
  standard).
- `TWO-PARSER-FAMILIES.md` — why chtpm_parser_pal and khtpm both exist,
  at a glance, and current migration posture.
- `INPUT-RELAY-PIPELINE.md` — how a click/keypress reaches the
  renderer, the relay files, nav_index/Tab-cycle design, LayDoc vs
  Elem/CSS.
- `STATE-AND-PDL-CONVENTIONS.md` — file-based state discipline, what a
  "manager" process is, PDL conventions, asset-path conventions.
- `LEGACY-GL-PIPELINE.md` — the older chtpm_parser_pal → GL mirror
  pipeline, for projects still on that path.
- `HTML-MEDIA-AND-SCRIPTING.md` — should a browser-type app get a
  separate HTML-specific parser, new img/video tag types, or reuse
  the existing generic `sprite=` mechanism? (Reuse it — no new parser,
  no new tags.) Also covers where Duktape JS execution should live
  (manager/op-side only, never the shared renderer) and cross-refs
  `07-install-and-ship/SECURITY.md` for the sandbox questions that
  raises.

- `reference/TPMOS-DIAMOND-render-chain.md` — **the "DIAMOND
  standard"**: a line-by-line dissection of the original 1.TPMOS render
  chain (`chtpm_parser.c` + `renderer.c`) — two processes, two
  append-only **size-growth** markers, one frame file, 60Hz both loops,
  input handlers write the marker and never call the composer. GOLD §8
  is the rule distilled from this; this is the worked example with real
  file+line citations and a gap table vs. khtpm's current `cli`
  terminal mirror. Read before reworking any marker / terminal-mirror
  path.

Condensed from: `44.xyz.01.00/CENTROID_GOLD_STD.md` (moved),
`#.#.calendar-dox/1.^V-hq/SKILLS.md` §2, `HOUSE_FAQ.md` (Architecture/
Files-Compliance/Nav-Input/Assets sections), `44.xyz.01.00/
!.HOUSE_STDS.md` §A.7/§B.
- `EVENT-ARCHITECTURE-ONBOARDING-2026-11-05.md` — START HERE for events: the four layers (clock, event pages, ledgers, projection), one traced path, where a new thing goes, and the traps hit so far; routes to the detailed docs
- `DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` — **ask this before building anything with two possible shapes** (owner 2026-11-05): the six-question test (one authority per fact, modular, scalable, long term, house shapes, cost/risk) and the decision log; D1 = how a chosen pet shows as possessed.
- `CODEBASE-AUDIT-MODULARITY-AI-CHAIN-2026-11-08.md` — **read for the real state of the AI / social / chain pipeline** (designed vs built vs tested), ranked red flags with evidence (new Python, wallet hashes, no AI callers, shell-per-event-step, copy-paste duplicates, untested ops, uncapped runtime files) and the backup-size analysis for `rezip-house.sh`.
- **PAL-CHAIN-STANDARD (drafted 2026-12-13, for owner approval):** `PAL-CHAIN-STANDARD-2026-12-13.md`. The cited standard was not on disk; this is written from the pal-chain C ops and the web `chain.js`. Blocks, hash, reward, signing, faucet, and what a trade needs (an existing TX row, no new verb).
- `PACK-OP-SHIPPABLE-ZIPS-HOW-TO-2026-12-13.md`: `pack_op` builds and verifies a shippable ZIP from a recipe (rmmc: `@.apps/rmmc/pack.rmmc.pdl`), safety excludes, harness case `pack_op`.
