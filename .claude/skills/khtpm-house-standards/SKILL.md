---
name: khtpm-house-standards
description: Mandatory reading before touching any khtpm_core_render.c-family file, any *_manager.c/*_render.c pair, or any taskbar-launched window/menu in this house. Use whenever a task involves the khtpm renderer, a .chtpm file, a manager process, or CENTROID_GOLD_STD.md.
---

# khtpm/CENTROID house standards — read this before writing code

**Written 2026-09-01 after a real, concrete incident**: an agent (a
past instance of Claude, this same house) spent a full session
rewriting `network_browser_render.c` — hand-porting a `parse_chtpm()`
loader, hand-drawing `cli_io` state, reinventing nav-bracket logic that
already existed as a shared function (`elem_cursor_prefix()`) — while
the REAL, current, compliant version of that exact app had already
been built, live-tested, and was sitting unused in the same directory
(`button.sh`, launching the shared `khtpm_core_render.+x` against a
real manager). The agent had even read `button.sh` earlier in the same
session, wrote down what it did, and then kept fixing the wrong file
anyway. Root cause: it read `CENTROID_GOLD_STD.md` once and then
improvised, instead of working through the house's own living index.

**Do not repeat this.** Before writing or editing any code that
touches:
- `khtpm_core_render.c` or anything in `_.monads/_.livedesk-taskbar/ops/`
- any `<app>_manager.c` / `<app>_render.c` pair
- any `.chtpm`/`.css` file, or the generic `<cli_io>`/nav-index/
  layout-pass machinery
- any taskbar-launched window, menu, or HQ app

**you must read, in full, not skimmed**:

1. `#.#.calendar-dox/1.^V-hq/INDEX.md` — **the Tier 1 list**,
   specifically:
   - `CENTROID_GOLD_STD.md` (house root, `44.xyz❤️‍🔥️.../`) — the real
     rendering architecture rule.
   - `xperiments/khtpm-generic-dispatch-design.md` — **READ THE TOP OF
     THE FILE, not a description of it in another doc.** This is a
     living document with dated status updates; an older doc's summary
     of "what it says" can be stale the same day it was written (this
     happened — the `g_khtpm_modes[]` idea it originally proposed was
     rejected hours later, in the same doc, by the same date-stamp).
   - `TPMOS-COMPLIANCE-DEBT.md` — real, confirmed architecture
     violations, several involving this exact app family, including a
     near-identical mistake by an earlier agent instance. Its own
     **standing rule**: if a compliant pattern already exists for a
     sibling app, *stop and ask* whether to build the real thing now
     instead of patching around the gap — don't silently do the
     narrower literal thing just because that's what was asked.
   - `SKILLS.md` — general house operating judgment.

2. **Before touching a specific app**, grep the house for its own real
   launcher script (`button.sh`, `open_*.sh`) and read it fully — it
   may already point at a newer, compliant architecture than whatever
   `.c` file has the most obvious name. A launcher's own header comment
   documenting "this replaces the old X" is a real signal, not
   incidental color.

3. **A doc that cross-references another doc's status is not a
   substitute for opening that doc.** Treat any such summary as
   potentially stale the moment you read it. Open the referenced file
   and check its own latest dated entry at the top before acting on
   what it's assumed to say.

## The concrete, adopted answer for khtpm apps (as of 2026-09-01)

No per-app dispatch table, no `.so`/plugin loading, no linking to share
behavior across binaries — this house's standing rule everywhere, not
just here. Instead:
- A real, separate, compiled **manager** process owns business logic
  and publishes a plain-text or `.chtpm` projection.
- The **shared, generic** `khtpm_core_render.c` renders any app using
  its already-generic tag vocabulary (`window`/`panel`/`button`/
  `text`/`cli_io`/...) — zero new per-project C, ever again (this is a
  standing, explicit rule: no new `g_is_<project>` global, no new
  per-project dispatch branch in that file).
- Two real, generic capabilities make this sufficient for interactive
  apps: **live `.chtpm` re-parse on file change**
  (`reparse_chtpm_if_changed()`) and a **generic `<cli_io>` text-input
  element** (armed/typed/committed, with a real `XGrabKeyboard` while
  armed — required, or typing silently breaks once the pointer leaves
  the window under this desktop's focus-follows-mouse policy).
- A genuinely new, standalone app (not a mode of the shared renderer)
  is still real house convention when it's its own complete, small,
  self-contained binary (see `khtpm_choice_picker.c`-style precedent) —
  but it must still *actually parse* a real `.chtpm`+CSS through the
  real pipeline, never hand-build the `Elem` tree in C. There is no
  size/complexity exception to this — it was tried, and struck.

If you're about to write a bracket/nav-badge string, a `parse_chtpm()`
loop, or armed-input-state logic by hand: stop and check whether
`khtpm_render_core.c`/`khtpm_draw_core.c`/`khtpm_reparse_diff.c` (the
shared, text-included core files, `&.widgits/_shared-lib/`) already
provide it. They usually do.

## Element identity across reparse (2026-09-11)

`reparse_chtpm_if_changed()` no longer destroys and rebuilds the whole
`Elem` tree on every reparse — `khtpm_reparse_diff.c` (a real, keyed
tree diff/patch, same text-included-canonical-`.c` convention as the
other shared core files) patches matched elements in place instead,
behind `incremental_reparse=1` in `#.desktop/hq_ui.pdl` (live house-
wide as of this date). Full design: `08-roadmap/design-docs/
CHTPM-INCREMENTAL-REPARSE-DESIGN.md`; the house-wide rules this landed
are `CENTROID_GOLD_STD.md` item 9. The one thing worth knowing before
touching any `<cli_io>`: **`content=` seeds a field's editable
`input_buffer` (what typing/Backspace act on); `label=` is only ever
display text or a short prefix, never the same value as content=.**
Putting a field's real content in `label=` looks fine at a glance but
breaks Backspace (input_buffer never gets seeded) and, if you then
also set `content=` to the same value, visibly DOUBLES the text
on-screen (label draws as a literal prefix before input_buffer for
every cli_io — this is a real, already-hit, already-fixed mistake, not
a hypothetical one). Do not add a new `kh_*_reload()` bolt-on for a
new stateful element type — that pattern is obsolete; a new runtime-
state field needs one line added to `kh_diff_apply_template()`'s own
explicit preserve-list in `khtpm_reparse_diff.c`, not a new function.

## Adding a *layout* branch to `khtpm_core_render.c` (2026-09-06 incident)

**Real, concrete incident**: the "Chemicals+Compounds" periodic-table
picker was built on a brand-new `<sidebar style="display:flex">` scroll
branch in `layout_sidebar_panel()` — plus a bespoke `XK_Up/XK_Down`
handler and a new `g_default_poe_cols` global — when the generic
**swatch-grid path** (`<window class="palettes-pal database-window">`,
`<item class="swatch">`, ~line 4669) already rendered the exact same
shape (a wide scrolling tile grid + chrome) and is what the sibling
`palettes-rmmv.xhtpm` uses. The new branch also got three load-bearing
details wrong, each a real bug: it **translated** the whole laid-out
subtree to scroll (`kh_shift_subtree(sidebar, -scroll*row_h)`) instead
of clipping, so off-fold rows painted up over the pinned chrome; it
mutated the scroll cursor directly (one direction only) from a custom
key handler; and it nav-numbered invisible rows.

**Before adding any `layout_*` branch to this file:**
1. Grep for a sibling that already renders the same shape and route
   through it: `grep -n 'class="swatch"'`, `grep -rn sprite-grid-row`,
   `layout_scroll_region`, `layout_fixed_rows_and_scrolllist`.
2. If you genuinely must add a branch, it MUST:
   - **clip, never translate** — park off-screen children at
     `y = -100000` (every existing scroll path does this); a subtree
     that re-lays every frame must not be `kh_shift_subtree`'d as the
     scroll mechanism (that's for one-shot transients like a dropdown
     offset).
   - **not add key handling and not write a `g_*_scroll` directly** —
     every scroll cursor is owned by `generic_sbar_register()` + the
     generic `Page_Up`/`Page_Down` handler. A new grid needs zero new
     key code.
   - **nav-number only visible rows** (off-screen → `nav_index = 0`,
     out of `g_nav[]`).
3. `assign_nav_and_layout()` runs many times per frame — every mutation
   it makes must be idempotent (see the `khtpm-shared-layout-caution`
   auto-memory). A translate applied on top of a fresh layout is not.

Full writeup: `03-pitfalls/HOUSE_CODE_PITFALLS.md` #14 +
`02-architecture/RENDERER-MODULARITY-AND-PERF-AUDIT.md` addendum
2026-09-06.

**Scoped nav / `[^]` `[>]` (2026-09-03):** do not compact `g_nav[]`.
Read
`yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/09-appendix/HANDOFF-scope-nav-and-chtpm-port.md`
**§9** before touching `kh_apply_scope_confine`, `kh_elem_in_scope`,
or nav badges. Edit `&.widgits/_shared-lib/khtpm_draw_core.c` (the
ops copy is overwritten on build). Running windows do not pick up a
rebuild until relaunch.

## Driving/testing a khtpm_core_render.c window: use the relay, not xdotool

**Direct instruction, real incident (2026-09-05)**: an agent (this same
house) drove pdl-read/text-edit-hq/File-Explorer test windows this
session almost entirely via `xdotool key`/`xdotool click` — repeatedly
flaky (clicks not landing, keys not registering) — when a real,
reliable, house-standard input mechanism was already built into
`khtpm_core_render.c` itself and just never used. Full history of why
this convention exists (and three real testing-methodology bugs a past
agent made before finding it) is in
`#.#.calendar-dox/1.^V-hq/_.0.aigent-testing-k9.txt`, but do not wait
to discover it 900 lines in — read this section first.

**The mechanism, already live in every khtpm_core_render.c window**
(`poll_agent_history()`/`history_path()`, ~line 5885 as of 2026-09-05):
every running instance polls its own **per-process** relay file every
tick, real X11 input or agent writes both land through the exact same
path:
```
#.desktop/entity_menu_history/<pid>.txt
```
One line per event, appended (never truncate this file yourself —
it's cursor-based, append-only):
- `KEY_PRESSED: <decimal>` — printable ASCII 32-126 as the literal
  character; `13`=Enter, `27`=Escape, `8`=Backspace, `9`=Tab;
  `200`/`201`/`202`/`203`=Up/Down/Left/Right, `204`/`205`=PageUp/Down
  (arrow keysyms have no ASCII code, hence the reserved 200+ band).
- `MOUSE_EVENT: <button> <x> <y> <is_press>` — real clicks/wheel.
- A line starting with `#` is a no-op audit comment (still consumes
  the cursor past it, never dispatched) — use it to leave a "why" note
  inline in the file.

Find the PID from `ps aux | grep khtpm_core_render` (it's argv-visible
in the process list, or read it back from the window's own
`module_parent.pid` file next to its package dir).

**Before sending ANY digit for nav-jump, dump the frame first and read
the ACTUAL rendered nav numbers.** Nav numbering in this family is
**global/unified across every concurrently-open khtpm window**, not
reset to 1 per window — a freshly-launched window can legitimately
start at nav 11, 19, whatever other windows already claimed. Assuming
nav starts at 1, or that a single-digit code always means "item N," is
a real, confirmed mistake (see k9 doc's own "Rule 7" and the
h-ai digit-accumulator incident) — always verify against a live dump,
never hardcode an index across more than one action.

Order of preference, strict (matches k9 doc's own gate for this
binary family):
1. The relay file above, driving real dispatch/nav exactly like a
   human keypress would.
2. A cheap **text** state read (this app family's own published
   `<name>_ui.txt`, or a manager's action/UI files) to confirm what
   actually changed — cheaper and less ambiguous than decoding a PNG.
3. `dump_frame_png_op.+x <window-id> <out.png>` (direct binary
   invocation, not the in-window `'p'` key relay — an ARMED cli_io/
   text_area field consumes `'p'` as literal typed input instead) for
   real pixel-level/layout proof.
4. `xdotool`/XTest — **last resort only**, e.g. real mouse-drag physics
   the relay can't express. Reaching for it first is the exact mistake
   this section exists to prevent.

## Prisc + Ops Architecture — Orchestrating Game State (2026-09-27)

**When to use this pattern:** Page managers, event dispatchers, game loops, and any long-running process that coordinates world state through append-only ledgers.

This house uses **prisc+ops** for state orchestration. It is orthogonal to (and often paired with) khtpm rendering:

- **`.pal` files** are RISC-V assembly that coordinates main loops (NOT Tcl, NOT shell scripts). Prisc is a real RISC-V VM, not a script interpreter.
- **`ops/` binaries** are compiled C programs that do the real work (NOT shell scripts). Each op reads/writes state files independently.
- Pattern: one `.pal` file `exec`s multiple ops, sleeping and looping between ticks.

**Why this pattern exists:**
- Prisc+x is lightweight infrastructure already deployed everywhere in the house
- RISC-V assembly is unambiguous; C ops are testable and performant
- Append-only ledgers + cursor polling ensure idempotent event processing
- Each op is standalone; no shared state corruption across ticks

**What you MUST know before writing a page manager or game loop:**
1. `.pal` files ARE assembly code: `exec ./ops/my_op`, `sleep 16`, `j loop` — not Tcl, not shell
2. Path derivation in C ops: use `realpath(argv[0])` + manual path math with `strrchr()` to find parent directories (never `dirname()` without copying first — it modifies its argument)
3. Ops pattern: read cursors from marker file, poll ledgers from last cursor position, process entries, write updated cursors — this is idempotent
4. Append-only ledgers + cursor tracking: single source of truth for entities, events, animations (zero race conditions, zero lost events)

**See the full standard:** `#.#.calendar-dox/!.HQ-IQ-BOOK/02-architecture/PRISC-OPS-ARCHITECTURE.md`

**Common mistakes:**
- Writing `.pal` files in Tcl or shell syntax instead of RISC-V assembly
- Using shell scripts in `ops/` instead of compiled C binaries
- Hardcoding absolute paths (derive them dynamically from `argv[0]`)
- Not using append-only ledgers (leads to race conditions and lost events)

## Right click on something drawn in a window: the IN-GAME menu (JB 2026-12-29, after two failures in one day)
**Never** draw your own menu into the picture, and **never** open a separate menu window. Use what Tmojio and the editor board use:
1. A row `<row id="ctx" class="canvas-overlay-at ov-chrome ov-focus ctx-menu" show="${ctx_visible}">` with `<overlay src=".../state/ctx_menu.chtpm" inner="page"/>` and an `ov-close` item; the window's `vars` include `state/ctx.txt` (`ctx_visible`, `ctx_x`, `ctx_y` in canvas pixels). Nav numbers and keys come free.
2. The canvas's owner writes `ctx_menu.chtpm` (header item `sprite-inline sprite-big` with the entity's sprite, its name, then rows) on a right press it reads from `canvas_click.txt` (fifth field = button).
3. Give the canvas class `own-menu` so the window does not also open its default menu.
Worked example: `&.hq-apps/voice-light` + `&.widgits/listener/ops/office_menu.c`; also `@.apps/tmojio/ops/tmojio_driver.c` (`open_cmd_menu`).
**Proof:** a real right click, a photo of THAT window showing the menu inside it, and a row driven from the keyboard. Before any UI: find the house's existing widget for it (`grep` the layouts) and reuse it.

## Scrubbers, sliders, volume, playheads: NUMBERED STEP ROWS (JB 2026-12-30, said after an agent guessed wrong)
The house has **no drag slider**. A value the user moves is: a `<bar>` (shows it; click = jump, `onClick="... %FRAC"`) **plus numbered step items** that nav can reach, the same shape as the scroll thumb's `^` / `v` (`generic_sbar_register()` in `khtpm_core_render.c`) and Settings' volume `-` / `+` (`&.widgits/taskbar-settings/taskbar-settings-pal.xhtpm`).
- Playhead: `<` and `>` items. Volume: `-`, the bar, `+`. Each is a plain `<item>` with an `action` verb, so it gets `[ ]NN.` by itself.
- Do NOT hide the stepping on arrow keys of a focused bar (arrows move between rows) and do NOT draw your own badge on the bar. Both were tried and rejected.
- Layout: items with a CSS `width` share a line; a `<bar>` with no width takes a whole line and follows the window size. Never give the main bar a fixed width: windows open at whatever size the user left them.
- The mouse wheel over a `%FRAC` bar steps it (renderer, `kh_bar_scrub`).
- Worked example: `&.hq-apps/video-player-hq` (`.xhtpm`, `.css`, verbs `back fwd voldown volup volume` in `ops/video_player_manager.c`).
**Before building ANY control:** find the house's existing one (`grep` the layouts and the renderer), say which one you are copying, then build.

## Top bar, clicks and input mode (JB, 2026-12-30)
- **In is always the first cell on the left of a top bar.** `In: ON` = keys drive the scene; `In: OFF` = the typing line has them.
- **A new project starts from the rpg-edit window template**: its top bar (In, book, page, menu, db), not a layout of your own.
- **The house click setting applies to every control** (taskbar Settings, "Click: 2-step", `click_two_step` in `#.desktop/hq_ui.pdl`). Never give one control its own one-click exception; it confuses.
- **Stress-test on a hidden screen before JB tries it**: arrows with In on and off, typing and Backspace, leaving a typing line, view keys, menus, with the house click setting. Say what was not covered. Never test on his screen or in his live window.
