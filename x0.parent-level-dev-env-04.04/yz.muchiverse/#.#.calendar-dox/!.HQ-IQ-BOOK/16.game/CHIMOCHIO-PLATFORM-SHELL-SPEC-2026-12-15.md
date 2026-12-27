# Chimochio platform shell — chess.com-style setup, house layout menus (DRAFT, scratch)

Status: DRAFT spec for owner review, 2026-12-15. Nothing here is built; no live
file was touched. Game rules are NOT redesigned here: moves/captures/wins stay
with the ops + event pages of
`16.game/CHIMOCHIO-PLAYABILITY-DESIGN-DRAFT-2026-12-15.md` (draft ss.4-5,8;
house D92: no mechanic hard-coded in `game_core`). This spec only adds the
setup/clock shell around that game. Every undecided number is `TO-TEST` and
registered as PLAT-OD-* at the end; clocks themselves are PLAT-OD-1 (the draft
has none).

The owner-facing shape is chess.com's: pick a time control (bullet / blitz /
rapid / classical / custom), pick an opponent (vs computer level, vs human,
ELO matched), pick your army, play on a board with seat clocks, captured list
and resign/pass buttons, then result + rematch. The house shape underneath is
the "layout menus" stack below. Web (tearit-web) is a later dumb projection of
the same verbs (draft s.7, OD-13); it never decides legality.

## 0. House mechanisms used (evidence READ)

Two distinct house mechanisms exist; the spec uses both, for different screens:

A. **Layout windows as DATA** — `layout_window_op` compiles rows
   (`SOURCE/WINDOW/COLUMN/LIST/TEXT/BUTTON/EMBED`, header of
   `&.widgits/_shared-lib/ops/layout_window_op.c`) into `.xhtpm` + `.css` +
   `<window>_ui.txt` feed skeleton — all PROJECTIONS, byte-regenerable.
   Sample data: `@.apps/layout-studio/samples/window_layouts.pdl:1-37`
   (SOURCE rows name the game's verb, never run by the compiler, l.4-7;
   WINDOW/COLUMN/LIST/TEXT/BUTTON rows l.8-25; EMBED recursion l.32-37).
   Harness case `layout_windows` (`&.widgits/_shared-lib/harness/README.md:67`,
   101 checks) proves parse/compile/verify/refusals — and states plainly the
   renderer *drawing* the generated markup is NOT proven
   (`harness/cases/layout_windows.pdl:3`). Load-bearing gap, see PLAT-OD-7.
   Templates in `@.apps/layout-studio/templates/`: `menu.xhtpm` (sidebar =
   clickable list next to panel, both required or nothing draws, l.2; every
   item gets a nav number automatically, l.4), `hud-strip.xhtpm` ("the manager
   rewrites ui.txt; the layout never computes"), `confirm.xhtpm`,
   `status-panel.xhtpm`, `menu-search.xhtpm` (a `cli_io` field that must open
   EMPTY — but `cli_io`/`text_area` exist only in the hand-written dialect,
   `layout-studio/CATALOG.md:18-19`, NOT in layout_window_op rows).
B. **Title-screen pages** — `@.apps/0_the_title_screen/`: menus as board
   PAGES (`rooms.pdl` ROOM/CELL hotspot rows, CELL = page x y kind label verb
   arg), choices as DATA (`options.pdl` OPTION/GOTO/RULE rows — numbers live
   in RULE rows, never in C), verb manifest (`verbs.pdl` VERB rows; the stub
   verb "says not yet"), and `title_op show` writing `state/ui.txt` declared
   PROJECTION in `state.pdl` (FILE rows: LEDGER = `state/clones.ledger`,
   PROJECTION = ui.txt/driver feed, CONFIG = hand-written inputs).

Web reference: `&.hq-apps/tearit-web/docs/` — `index.html` cards under
`.opts`/`.card`, header nav built in `app.js:79` (`TA.header(...)` links),
and `arena.html`'s mode `<select>` + Open button + Join/Leave/Fill/FIGHT
button row. The web shell mirrors Screens 1-6 as pages with the same verbs.

**Authority rule for all screens:** pre-game choices are PREFERENCE (ui.txt
keys, safe to delete); the moment a game starts they are frozen into LEDGER
rows — draft s.6 `INIT/SEAT/SPAWN` plus proposed `CLOCK` (PLAT-OD-1). A
screen never stores game state; the manager op rewrites `ui.txt` from
`modes.pdl` + the ledger. Proposed op name: `chim_platform_op` (manager);
proposed event pages under `@.apps/chimochio/events/` (draft s.5 shape).

## 1. Screen 1 — Title / mode select

- **Mechanism:** A (`layout_window_op` DATA window `chim-title`), following
  the `menu` template shape; on web, the `index.html` card layout.
- **Layout rows (sketch):**
  `WINDOW chim-title | Chimochio | database-window | 1040x640 | chim_title_ui.txt | <chim_platform_op> | - | -`
  `SOURCE modes | chim_platform_op list-modes | md | id,label,bank_s,increment_s,players,win_kind | n_modes`
  `COLUMN chim-title nav 260px modes sidebar chim-nav` ·
  `COLUMN chim-title main grow=2 - panel chim-main`
  `LIST chim-title.nav modes ${md.label} -> 'chim_platform_op.sh' 'SELECT-MODE ${md.id}'`
  `TEXT chim-title.main hero "…one army per quadrant…"`, `BUTTON … play-btn PLAY`
- **State keys published:** `title`, `n_modes`, `sel_mode_id`, `sel_mode_label`,
  `sel_mode_hint` (e.g. "4 seats, last army standing"), `play_show` (empty
  until a mode is picked — the `${sel_empty}` show-condition idiom,
  `window_layouts.pdl:16-18`).
- **Verbs fired:** `ev_mode_select <id>` → `chim_platform_op select-mode`
  (ui.txt only, no ledger row); PLAY → Screen 2. Back/Close = template row.

## 2. Screen 2 — Time-control select (chess.com picker)

- **Mechanism:** A, window `chim-time`; the four chess.com bands as LIST
  groups over the same `modes` SOURCE (data in `modes.pdl`, this draft).
- **Layout rows:** sidebar LISTs labelled Bullet / Blitz / Rapid / Classical
  (each row = one MODE row: `1+0`, `3+2`, `15+10`, `45+45`…), panel TEXT
  `sel_clock_label` ("Bank 5:00, +3s per move — TO-TEST"), BUTTONs
  `no-clock` (friendly_none) and `custom-btn CUSTOM`.
  *Custom:* layout_window_op has no text field, so custom bank/increment are
  **stepper BUTTONs** (`bank-`/`bank+` ±30s, `inc-`/`inc+` ±1s, keys
  `custom_bank_s`/`custom_inc_s`) — proposal PLAT-OD-8; a hand-written
  `.xhtpm` with `cli_io` (menu-search template) is the alternative, at the
  cost of leaving the DATA dialect.
- **State keys:** `n_modes`, `sel_mode_id`, `sel_bank_s`, `sel_inc_s`,
  `custom_bank_s`, `custom_inc_s`, `custom_show`, `clock_hint`.
- **Verbs:** `ev_clock_pick <mode-id>`; `ev_clock_step bank|inc +n`
  (ui.txt only); CONTINUE → Screen 3; BACK → Screen 1.
  On START (Screen 4 end) the pick is frozen: `CLOCK | <mode-id> | bank_s |
  inc_s` ledger row (PLAT-OD-1). `bank_s=0` (custom unstepped) and any
  TO-TEST row are refused by the future case `chim_platform` — proposal.

## 3. Screen 3 — Opponent select

- **Mechanism:** A, window `chim-opponent`; chess.com's three cards.
- **Layout rows:** three sidebar LIST sections (or three TEXT headers +
  LISTs): `SOURCE opps | chim_platform_op list-opps | op | id,label,kind,level | n_opps`;
  "vs Computer" rows cpu_tier1..5 (level = draft OD-11 RULE tier, TO-TEST);
  "Pass-and-play" rows hotseat_2p/4p; panel BUTTONs `queue-btn FIND A HUMAN`
  and `elo-btn ELO MATCHED` with TEXT `queue_hint`.
  Hotseat seats: per-seat rows `P1..P4` each cycling human/cpu (draft s.6
  SEAT row kind/as-level) — buttons `seat-p1-kind` etc., keys `seat_p1_kind`.
- **State keys:** `n_opps`, `sel_opp_id`, `sel_opp_kind`, `sel_opp_level`,
  `seat_p1..p4_kind` (+`_level` for cpu seats), `queue_state`
  (`stub: not open yet — PLAT-OD-9`), `queue_show`.
- **Verbs:** `ev_opp_pick <opp-id>`; `ev_seat_set <seat> <kind> <level>`;
  `ev_queue_join` → **stub verb** in the title_op sense (says not yet, writes
  no ledger row) until identity/queue exist (draft OD-12/OD-13, PLAT-OD-9).
  CONTINUE → Screen 4. Frozen at start into draft s.6 SEAT rows (x seats).

## 4. Screen 4 — Army select (per seat)

- **Mechanism:** A, window `chim-army`, one LIST per seat (EMBED a reusable
  one-column seat window, the `bag-list` reuse pattern,
  `window_layouts.pdl:27-37`, depth 1 ≤ RULE max_depth 3).
- **Layout rows:** embedded window `chim-seat-army`:
  `SOURCE armies | chim_platform_op list-armies <seat> | ar | id,label,n_units | n_armies`;
  rows: `<seat> quadrant army (default)`, `v1 slice — 1 unit/seat` (draft
  s.8 step 3), later `custom pick`. Panel TEXT per seat: unit counts from
  `chim_board_op` (draft s.8 step 2 prints counts; raw quadrant split
  NW28/NE29/SW23/SE34 events, draft s.1 — *unit-filtered* counts wait on
  draft OD-1/OD-2, so `n_units` may legitimately read `TO-TEST`).
- **State keys:** `n_armies`, `sel_army_p1..p4`, `units_p1..p4`,
  `army_hint_p1..p4`, `start_show`.
- **Verbs:** `ev_army_pick <seat> <army-id>`; START GAME `ev_start` →
  writes `INIT | game | <id> | seed | <int> | rules_hash` + `CLOCK` +
  `SEAT`×n + `SPAWN`×n (draft s.6) via `chim_platform_op start`, then goes
  to Screen 5. Refused (non-zero, harness `chim_setup` draft s.8) while any
  OD-3 RULE row is missing — the platform must not bypass that gate.

## 5. Screen 5 — In-game HUD

- **Mechanism:** A for the frame, **B/board machinery for the board itself**:
  the board is the existing game projection (ledger replay → screen, draft
  ss.4,8 step 5), NOT a layout_window column of TEXT rows. The window is the
  `hud-strip` template grown up: sidebar seat clocks + captured, panel =
  board host. (`layout_window_op` cannot draw tiles; how the board host panel
  carries the board-viewer is PLAT-OD-7, same unverified gap as s.0.)
- **Layout rows:** `WINDOW chim-game … | COLUMN side 300px - sidebar`,
  `COLUMN board grow=2 - panel chim-board` (host), `COLUMN caps 260px - panel`;
  in side: TEXT rows `P1 ${clock_p1}` … `P4 ${clock_p4}` (template hud-strip
  idiom: values from ui.txt keys the manager rewrites), TEXT `turn_label`
  ("P2 to move"), TEXT `handover_label` (hotseat: "Pass to P2", empty for
  cpu/remote seats); BUTTON rows: `pass-btn PASS`, `resign-btn RESIGN`
  (confirm via `confirm` template shape), `trade-btn TRADE…` (see gap below).
  In caps: EMBED `chim-captured` — `SOURCE captured | chim_platform_op
  captured <seat> | cp | id,label | n_captured`, LIST `${cp.label}`.
- **State keys:** `clock_p1..p4` (mm:ss derived by replay, PLAT-OD-1;
  `-1` bank → key reads `no clock`), `turn_seat`, `turn_show_p1..p4`,
  `n_captured`, `captured_p1..p4` labels via repeat bind, `pass_show`,
  `resign_show`, `trade_show`, `handover_label`, `msg` (last refused verb
  reason — distinct codes per draft case `chim_move`).
- **Verbs fired:** board click → `ev_move` (`chim_move_op`, draft ss.4-5);
  `ev_capture` via the move; `ev_pass` (`chim_pass_op` proposal over draft
  PASS row s.6); cpu seats → `ev_ai_move` (`chim_ai_op` draft s.7) after the
  ledger TURN row; timeout/pass-out checked by `chim_win_op` (draft s.5).
  **Gaps flagged, not invented:** RESIGN has no draft ledger row (OUT kinds
  are `eliminated|stalemate`, s.6) — needs `OUT | P<n> | resigned` + RESULT
  reason (PLAT-OD-10). TRADE has no mechanic in the draft at all — button
  fires a stub verb ("trade: TO-TEST, PLAT-OD-11") until the owner designs
  one; a trade that moved units without a ledger row would be ghost data.
  Clock running rule (proposal, PLAT-OD-1/5): only the active seat's clock
  runs; own completed move adds increment; flag-fall consequence undecided.

## 6. Screen 6 — Result / rematch

- **Mechanism:** A, window `chim-result`, built from `status-panel` +
  `confirm` templates; web = arena-style winners line (`arena.html` `#res`).
- **Layout rows:** LIST `final` per seat (`${fn.seat} ${fn.label} ${fn.note}`),
  TEXT `result_reason` (last_seat_standing / objective_hold / stalemate /
  PLAT-OD-10 resigned / timeout PLAT-OD-5), TEXT elo lines (only when rated:
  `elo_p1` = "P1 1542 → 1557" from the draft s.6/s.7 `ELO` row via
  `chim_elo_op`; provisional seats show `unrated`, draft OD-12), BUTTONs
  `rematch-btn REMATCH`, `newgame-btn NEW GAME` (→ Screen 1), `title-btn
  TITLE`, `replay-btn REPLAY` (projection scrub, title `replay` verb
  precedent, `verbs.pdl`).
- **State keys:** `n_final`, `winner_label`, `result_reason`, `turns_played`,
  `captures_p1..p4`, `elo_p1..p4`, `elo_rated_show`, `rematch_show`.
- **Verbs:** `ev_rematch` (proposal: new `INIT` game-id only, same CLOCK/
  SEAT/army picks — never edits the finished ledger); `ev_to_title`;
  `ev_replay <turn>` (read-only derivation, no row written). RESULT row
  itself is written by `chim_win_op` (draft ss.5-6), not by this screen.

## 7. Flow, harness, open decisions

Flow: 1→2→3→4→5→6, BACK everywhere (menu template pattern), TITLE from 6.
Companion data: `modes.pdl` (this draft, scratch) — MODE/OPP rows are the
SOURCE data for Screens 2-3, so rebalancing a clock is a data edit, and
`layout_window_op verify` + a future pal case `chim_platform` (proposed:
missing RULE row refusal, TO-TEST mode refusal, custom 0-bank refusal,
INIT/CLOCK/SEAT/SPAWN freeze byte-check, sabotage: hand-edit `ui.txt` must
change nothing after replay) are the judges. On web the same rows render as
`arena.html`-style selects/buttons; the server-side `chim_*_op` re-checks
every verb (draft OD-13).

- **PLAT-OD-1** Clock authority: CLOCK ledger row + t_ms per TURN/MOVE,
  remaining derived by replay; active-seat-only countdown; Fischer increment
  on own move. (Draft has no clocks — owner must approve the extension.)
- **PLAT-OD-2** Every bank/increment in `modes.pdl` (bullet plausibly
  unplayable on 42×52 — playtest before enabling; harness must refuse
  TO-TEST rows for rated play until then).
- **PLAT-OD-3** 2-seat modes: which quadrants pair up (draft OD-1).
- **PLAT-OD-4** objective_hold mode rows (draft s.5 rule 2, default OFF).
- **PLAT-OD-5** Flag-fall: loss, draw, or seat-out-and-continue (4P)?
- **PLAT-OD-6** CPU tier→RULE mapping (draft OD-11), TO-TEST values in OPP rows.
- **PLAT-OD-7** Board host panel + generated-markup drawing unverified
  (`cases/layout_windows.pdl:3`): needs a live-window proof like
  `layout_op preview` before Screen 5 is called done.
- **PLAT-OD-8** Custom time entry: stepper BUTTONs (DATA dialect) vs
  hand-written `cli_io` xhtpm.
- **PLAT-OD-9** Human/ELO queue: stub now; identity is key-based per
  TEAR-IT wallet rules (draft OD-13), ELO formula/K = draft OD-12.
- **PLAT-OD-10** Resign ledger shape (`OUT … resigned` + RESULT reason).
- **PLAT-OD-11** Trade: no draft mechanic exists — design or drop the button.
