# 🪤 HOUSE_CODE_PITFALLS.md

Real, live-confirmed problems and their real fixes/diagnostic paths.
Not theory — every entry below was actually hit, actually diagnosed
with evidence, and actually fixed (or explicitly still-open) in this
house. Read this BEFORE re-diagnosing something that "looks broken" —
several of these produce symptoms that look exactly like a code
regression but aren't.

---

## 1. A relaunched process can still be running the OLD binary

**Symptom:** you edit code, rebuild, relaunch — and the fix doesn't
seem to take effect, or an old bug you already fixed "comes back."

**Real cause:** `pkill -f <pattern>` is not reliable against this
house's own emoji-laden, star-globbed paths (`44.xyz.01.00/`,
`_.monads/_.livedesk-taskbar/`, etc.) — it silently fails to match in
some shells/environments, confirmed live more than once this session.
A `pkill` call that reports success (or reports nothing, which looks
like success) can leave the old process running untouched. The next
`nohup ... &` you run then launches a SECOND instance alongside the
still-alive first one, and whichever one you happen to be testing
against might be the stale one.

**Real fix / procedure:**
1. Never trust a single `pkill -f` call. After it, run
   `ps aux | grep <binary> | grep -v grep` and confirm **zero** results.
2. If anything remains, `kill -9 <exact PID>` each one individually.
3. Only THEN relaunch, and re-confirm exactly one process exists before
   testing anything.
4. Better: use the real house reset command below instead of manual
   kills at all.

## 2. The real way to restart the taskbar/entities is `button.sh reset`, not manual kills

**Location:** `$.crypts/button.sh` (house root).

`bash $.crypts/button.sh reset` does the whole job correctly in one
shot: kills every known taskbar/entity process by a real, maintained
pattern (`khtpm_strip_parser`, `khtpm_taskbar_manager_main`,
`khtpm_hq_render`, `tp_desktop_window_rgb`, etc. — see its own
`KHTPM_PAT`), rebuilds the khtpm binaries fresh, then relaunches
everything via `crypt_autostart.+x` against `autostart.pdl`. Manual
`pkill`+`nohup` sequences are how pitfall #1 above happens — prefer
this real command instead of reinventing the kill/relaunch cycle by
hand.

## 3. Runtime state files under `#.desktop/*.txt` are NOT reset by a source rollback

**Symptom:** `git reset --hard` to a known-clean commit, rebuild, and
something *still* behaves like the old, buggy code — e.g. an entity
spawns at a bizarre screen position, or a feature that was supposedly
removed still seems "on."

**Real cause:** `#.desktop/*.txt` (camera mode/state, one-map-active
flags, armed flags, etc.) are runtime **data**, not source — `git
reset --hard` only touches tracked source files. A file like
`desktop_camera_mode.txt` or `desktop_camera_state.txt` left non-zero
from an earlier testing session survives untouched across the reset
and gets re-read by the freshly-rebuilt-but-clean binary, producing
behavior that looks exactly like a live regression.

**Real fix / procedure:** when a feature is torn out or reverted,
explicitly reset any `#.desktop/*.txt` files it wrote to their real
default values (usually `0` or `1`, matching that file's own
`load_*()` fallback) as part of the same cleanup — don't assume a
source rollback also cleans runtime state.

## 4. External screenshot capture (`scrot`/PIL) is unreliable for verification

**Symptom:** a screenshot shows a window as black/empty/missing
content that you know should be there (or vice versa — shows stale
content that should have changed).

**Real cause:** `scrot`/external `XGetImage`-on-root capture is a
snapshot of whatever the window manager/compositor has actually
composited at that instant — it can race with a window's own redraw,
get occluded by something else briefly on top of it, or simply be read
one frame too early/late. This house's own `!.HOUSE_STDS.md`-adjacent
testing guide already documents this exact failure mode for a
DIFFERENT reason (concurrent real human use) — it applies just as much
to plain timing races with no human involved.

**Real fix / procedure, in order of preference:**
1. **Text state** — read the app's own frame-history/state file
   directly (e.g. `#.desktop/khtpm_strip_frame_history.txt`, a debug
   dump command) instead of a picture. Cheapest, fastest, least
   ambiguous.
2. **Direct window image** — `XGetImage`/python-xlib's
   `window.get_image()` on the SPECIFIC window ID you care about (not
   the root window), which reads that window's own real content
   regardless of what else is on screen. Still can race a redraw in
   flight, but immune to occlusion.
3. **The app's own frame/PNG dump**, if it has one (`dump_frame_png()`
   family) — reads its own offscreen buffer directly, immune to both
   occlusion AND compositor timing.
4. Plain `scrot`/external capture — last resort only.

Whichever method: **allow real settle time** after any edit+relaunch
before capturing evidence (see #5) — a capture taken too fast is
indistinguishable from a real bug until you retry with a longer wait.

## 5. "It's broken" immediately after an edit+reset can be a pure timing race, not a real bug

**Real, live example:** adding a submenu `<row>` to the taskbar's
"network" header button, then immediately checking the live rendered
header, appeared to make three OTHER header cells vanish entirely.
Reverting the change "fixed" it. This looked exactly like a real
structural parsing bug — a subagent even produced a plausible-sounding
theory for one (a 256-element array overflow) — but re-applying the
byte-identical change and checking again a bit later (after more
settle time) showed all cells rendering correctly, no revert needed.
The array-overflow theory was independently checked and disproven
(real element counts were ~29-83, nowhere near the claimed 256) — it
was a fabricated-sounding rationalization for a symptom that had a
much more mundane cause.

**Real fix / procedure:** after any edit + rebuild + `button.sh
reset`, wait at least 2-3 real seconds before capturing verification
evidence, and if a change "looks broken," **retest once cleanly with a
longer wait before concluding it's a real regression** — don't revert
and don't write up a root-cause theory based on a single fast check.

## 6. Relay files are keyed by package PATH, not PID — a stale command can be inherited by a brand-new process

**Real, live, confirmed bug:** `crypt_autostart.c`'s own
`quit_current_livedesk()` writes a plain `CLOSE\n` into every
registered entity's `interact_relay.txt` as a graceful-shutdown
attempt, before its own hard-kill sweep runs. If the OLD process for a
given pal got killed before it ever polled and consumed that line, the
stale `CLOSE` is still sitting in the file. The relay file itself is
named after the package's real directory PATH, not any particular
PID — so when a brand-new process for that SAME pal starts up moments
later, its own very first poll tick reads that leftover command and
dutifully closes itself. Symptom looked like "some entities randomly
fail to survive a reset" — confirmed via each pal's own `history.txt`
showing `WINDOW_OPEN` immediately followed by `INJECTED: CLOSE` a
second later.

**Real fix:** truncate a pal's `interact_relay.txt` immediately before
(re)spawning it — not a timing delay (which only narrows the race
window, it doesn't close it). This enforces the relay's own real,
already-existing "write once, consumed once" contract at the one point
a killed-before-consuming process could otherwise violate it. See
`livedesk_spawn_desk()` in `khtpm_taskbar_manager.c` for the real
implementation.

## 7. A static, hand-maintained entity list WILL drift from the real active desk

**Real, live, confirmed bug:** `$.crypts/autostart.pdl` had its own
separate, static list of `LAUNCH` rows for which entities to relaunch
on reset. The real active desk's own `.pdl` (e.g. `office.pdl`) is a
DIFFERENT file with the real, current entity list — nothing kept them
in sync, so a newly-placed tile that only existed in `office.pdl`
silently never survived a reset.

**Real fix:** don't maintain two separate lists. The manager's own
startup (`ktb_init()`) now reads whichever session/desk is genuinely
active and spawns its real entity list via the same proven
`livedesk_spawn_desk()` logic a live desk switch already uses —
`autostart.pdl` now only needs to launch the tool-bar itself. Any
future per-entity static list anywhere in this house should be treated
as a real drift risk unless something keeps it mechanically in sync
with the real source of truth.

## 8. An `.chtpm` ACTIVATE button's submenu content must be a real tag-tree CHILD, not a sibling

Already documented in `khtpm_strip_header.chtpm`'s own header comment
(STRUCTURE NOTE), worth repeating here since it's an easy trap: a
button that should have a working popup needs its `<row>${var}</row>`
content nested INSIDE it (`<button ...>` ... `</button>`), never as a
sibling after a self-closing `<button .../>`. `is_descendant()` walks
`parent_index` chains — a sibling row can never resolve as a
descendant of the button that's supposed to open it, and the popup
silently never maps (zero elements found, not a crash, not an error).

## 9. Delegated subagent findings need independent verification, especially confident-sounding root causes

**Real, live example:** a Haiku subagent, asked to root-cause the
"network menu breaks other cells" symptom above, confidently reported
a specific line number and a specific fix (bump `LAY_MAX_ELEMENTS`
from 256 to 512) with a plausible-sounding mechanism. It was checked
against real, previously-measured element counts (~29-83) and found to
be simply wrong — not malicious, just an ungrounded rationalization
that happened to sound structurally reasonable. The real cause (per #5
above) was a timing artifact, not a capacity bug at all.

**Real fix / procedure:** treat a subagent's root-cause claim as a
hypothesis, not a fact, especially when it includes a specific numeric
threshold or line number "explanation" — spend the 60 seconds to
verify the concrete evidence it cites (in this case: re-check the real
element count) before applying its suggested fix.

## 10. Prefer real relay-file injection over `xdotool`/screenshots for driving/testing a taskbar or khtpm window

Already the house's own documented standard (see
`_.0.aigent-testing-k9.txt`, sections "SCOPE ADDENDUM 2026-08-26" and
the two-relay-layer note for `khtpm_strip_parser`/
`khtpm_taskbar_manager`) — repeating the short version here since it's
easy to reach for `xdotool`/screenshots out of habit instead:

- `#.desktop/livedesk_agent_relay.txt` — parser-layer, real
  digit/Enter/Escape/printable ASCII, resolves clicks/keys the same
  way a real human input would (`#.desktop/harnesses/
  khtpm-livedesk-taskbar/nav.sh`, needs `HOUSE=<house_root>` set as an
  env var — it defaults to `$PWD` otherwise, a real, easy-to-hit
  footgun if you `cd` somewhere else first).
- `#.desktop/strip_history.txt` — manager-layer, already-resolved
  decimal action codes (`KSC_HQ_HEADER_BASE`+n for a header cell,
  `KSC_HQ_ITEM_BASE`+n for a submenu row) — use for isolating
  manager-side logic from parser rendering specifically.
- Only reach for `xdotool`/XTest/external screenshots when the above
  two are genuinely insufficient (e.g. real mouse-drag physics) — see
  the k9 doc's own explicit "order of preference," direct instruction:
  "u should always try that before using xdo tool."

## 11. Don't add a new mode's data-loading logic INSIDE the shared parser/renderer file - it creates reference drift

**Real, live example:** `khtpm_core_render.c`'s own
`dbhq_load_actors()` reads a real PDL data file
(`&.widgits/db-hq/data/actors.pdl`) directly from inside the shared,
"hard boundary" parser/renderer file - not hardcoded string literals
(the content itself is real, file-based, compliant with the house's
core rule), but the LOADING code lives in the same shared file every
other mode's rendering also lives in, instead of a separate manager
process. Compare to db-hq's own **Common Events** tab, which IS fully
split - a real, separate `khtpm_hq_manager.c` owns the scanning/
business logic and only talks to the shell through a real state file.

**Why this matters / the real risk:** every NEW mode that needs its
own data is tempted to add its own inline loader function to the SAME
shared file (`dbhq_load_actors()`, and possibly siblings for Classes/
Skills/Items/etc. - not yet fully audited). Each one ends up with its
own slightly different assumptions about file format/paths, all living
in one file nobody owns end-to-end - a real, compounding drift risk,
not a hypothetical one. It also makes the "hard boundary" file bigger
and riskier to touch with every mode added, the opposite of the
house's own stated goal for that file.

**Real fix / procedure:** when a new HQ-style window mode needs real
data, give it its own real, separate manager process (matching
`khtpm_hq_manager.c`'s own shape) that reads that mode's own real data
files and publishes a real, simple state file - the shared renderer
only ever reads that published state generically (via
`reusable_slot()`, per SKILLS.md §2's own house standard), never
parses the mode's own source data directly. Before writing a NEW
inline loader in the shared file, check whether the mode you're adding
should instead get its own manager, the same way you'd check `build_*.sh`
for a `cp` line before editing a file that might be a copy (see #1
above) - it's the same class of "check the real convention before
adding to the pile" discipline.

**Real follow-up, not yet done:** an audit pass across
`khtpm_core_render.c` (and other manager/ops files in this
house) to find every OTHER inline data-loading function that should
have been a separate manager from the start - `dbhq_load_actors()` is
the one already found; there may be siblings. See `au-31.md` for the
real, dated todo list this finding produced.

---

## 12. Default-mode chrome/layout: a style set directly on the live struct is invisible - it MUST be a real CSS rule, and TWO draw paths exist, not one

**Real, live example:** co-lab-hai's "Menu" dropdown (`class="dropdown-
child"`) and the default-mode chrome "X"/"!" pair
(`g_default_close_elem`/`g_default_fullscreen_elem`) both hit variants
of this exact same mistake, independently, in the same session -
confirmed to be a real, repeatable pitfall class, not a one-off typo.

**Symptom A (the dropdown):** a real, correctly-computed `<item
class="dropdown-child">` was given a real background/border color
programmatically and STILL drew as invisible/transparent text over
whatever content already sat underneath it.

**Symptom B (the chrome X/!):** db-hq's own close button renders as a
real, visible bordered box (`[ ] 46. X`); the default-mode "X"/"!" pair
render as plain floating text with no border at all, even after being
given the identical `style.has_border_color = 1` struct fields db-hq's
own `g_dbhq_close_elem` sets directly.

**Real cause (one root cause, two symptoms):** `khtpm_core_render.c`'s
default/popup redraw path (`redraw()`, non-db-hq/events-hq branch)
does NOT call the shared `render_tree()`/`draw_elem()` pipeline
directly against the live Elem tree. It serializes the tree to a real
text frame file (`dbhq_serialize_frame_subtree()` /
`dbhq_serialize_frame_elem()`), then repaints ENTIRELY from that file
(`dbhq_paint_frame_line()`), which builds a FRESH temporary Elem per
line and calls `css_compute_style()` on it from scratch using only
tag/id/classes - `dbhq_serialize_frame_elem()` only ever writes tag/
id/classes/label/sprite/onclick/nav_index/active/x/y/w/h/target_id/
input_buffer to that file. **Any style field set directly on the live
struct (a raw `elem->style.has_bg_color = 1` etc.) is real in memory
for exactly one frame, then silently discarded** - it was never one of
the fields that made it into the file, so the repaint never sees it.
Only a real CSS rule (matched by tag/id/class, computed fresh from the
SAME real stylesheet both the live tree and the temp Elem share) can
survive this round trip. db-hq's own `g_dbhq_close_elem` gets away with
a direct struct assignment because db-hq mode uses the OTHER real draw
path entirely (`dbhq_redraw_content()` calls `draw_elem()` directly
against the live struct, no frame-file round trip) - copying db-hq's
own code shape into default mode looks identical and compiles clean,
but silently does nothing, because default mode is on the other path.

**Real fix / procedure:**
1. Before setting ANY `elem->style.*` field directly on a struct this
   file owns, check which real draw path the current mode actually
   uses: `render_tree()`/`draw_elem()` directly against the live tree
   (db-hq/events-hq), or serialize-to-file + `dbhq_paint_frame_line()`
   (default/popup mode, `co-lab-hai`/`chat-hai`/`open-hai`/entity-menu
   popups alike). Grep the mode's own redraw function for
   `dbhq_serialize_frame_subtree` before assuming a struct assignment
   will show up.
2. If the mode uses the frame-file path, the fix is a real CSS rule in
   `entity_menu_default.css` (id selector for one fixed element like
   `#chrome-close`, class selector like `.dropdown-child` for a
   reusable pattern) - AND `css_compute_style()` must actually be
   called with the element's real `id` (not `NULL`) for an id selector
   to ever match; passing `NULL` for id is itself a second, silent way
   to make an id-selector CSS rule never match anything.
3. Any NEW generic default-mode capability that needs its own real
   z-order (drawn on top of/after something else) must be added to
   BOTH real places that already implement `<title>`'s own defer-to-
   last pass - `render_tree()` in `khtpm_draw_core.c` AND
   `dbhq_serialize_frame_subtree()` in `khtpm_core_render.c` - fixing
   only `render_tree()` has zero effect for every default-mode
   sidebar+panel app, which is most of them.

**See also:** `07-install-and-ship` (layout/chrome section, if split
out later) for the window-POSITION half of this same debugging session
(db-hq/events-hq anchor to their own fixed, safe corner position -
`100,100`/`120,120` - instead of reading the shared, drag-tracked
`hq_ui.pdl` `window_x`/`window_y` every OTHER default-mode window used
to inherit verbatim; a wide sidebar+panel window inheriting whatever
position a totally different, narrower popup last left itself in is a
real, separate way chrome can end up looking "off" that has nothing to
do with CSS at all).

**Real follow-up #1 (same debugging thread, found right after #12's own
fix landed):** a real border rendered, but the "!"/"X" LABEL still sat
outside the box, to its right, instead of inside it. Real cause: the
default-mode chrome buttons were sized `btn_w = 32` - enough for a bare
"X" glyph alone, but `draw_elem()` always prepends the real
`[ ]NN.` nav badge before ANY label (its own 2026-09-02 comment: "always
draw `[ ]N.` when nav_index>0 - digit-jump and AI control need the
visible brackets"), so badge+label together overflowed the narrower
box. db-hq's own real close button (`g_dbhq_close_w`) is already
`scaled(56)` for exactly this reason. **Lesson:** any bordered/boxed
nav-numbered element must be sized for `[ ]NN.` + its real label
together, never for the bare label alone - measure against the widest
real nav_index this house's own windows reach, not just the label text.

**Real follow-up #2 (same thread):** the fixed safe-corner anchor
(`g_win_x=80,g_win_y=80`) worked immediately for co-lab-hai but had
ZERO effect on open-hai/chat-hai - they stayed at the shared
`hq_ui.pdl` position. Real cause: the first attempt applied the anchor
once in `main()`, gated on `find_by_tag(g_window, "sidebar")` finding
real content in the renderer's ONE-TIME initial `.chtpm` parse - but
open-hai/chat-hai's own manager writes its real `<sidebar>`/`<panel>`
content on its first live tick, not before; a fresh launch (especially
right after a bootstrap-restore, which logs "lost its `<module>` tag -
restoring from bootstrap") can have the renderer's initial parse race
ahead of the manager's first real write, seeing an empty/placeholder
tree with no sidebar or panel yet - the `find_by_tag` check silently
found nothing, so the override never fired, and nothing after ever
re-checked. **Lesson:** a check that only runs once, against a
renderer's INITIAL parse, is not reliable for any mode whose real
content is written by a separate manager process after launch - anchor
this kind of one-time default inside the function that already
re-detects real content on every tick / every live reparse
(`layout_sidebar_panel()`'s own `g_default_has_sidebar_panel` latch,
here), never inside the one-shot `main()` startup sequence.

**Real follow-up #3 (2026-09-23, a different session, same root cause
class):** co-lab-hai's own long agent messages cut off at ~255 chars
no matter what - four separate, individually-correct-in-isolation
fixes to the DIRECT draw path (`render_tree()`/`draw_elem()` in
`khtpm_draw_core.c`: `Elem.label` size, wrap-width padding drift,
`label_decoded[]` size, floor-vs-ceiling `max_lines`) each verified
against real live data and each had ZERO visible effect. Real cause:
co-lab-hai is default/popup mode, so none of that code was ever being
exercised for its actual repaint - the real bug was two INDEPENDENT
`char foo[256]` buffers inside `kh_serialize_frame_elem()`/
`kh_paint_frame_line()`'s own frame-file round trip (the write-escape
and read-unescape steps), completely separate from `Elem.label`'s own
struct size. **Sharper lesson than step 1 above:** don't just check
which path a window uses ONCE at the start of a debugging session and
then trust that memory for every fix that follows - if a fix to the
"identified" path has no visible effect after a live rebuild+retest,
STOP and re-confirm which path is actually live for this specific
window before writing fix #2 in the same file, rather than continuing
to patch plausible-looking buffers in the same wrong place. A
`fprintf` placed at the ACTUAL draw call site the window uses (proven
by watching it fire, not assumed) would have caught this after fix #1,
not fix #4.

## 13. A `${var}` value with a bare `"` hangs the xhtpm parser at 100% CPU — the window never maps, looks "WM-related"

**Symptom (2026-09-05, direct live report "some x11-hq windows
(pdl-read) wont open from the tb-sub menu anymore ... WM related?"):**
pdl-read launched from the taskbar toys submenu but no window ever
appeared. The `khtpm_core_render.+x` process was alive, pinned at
**100% CPU** (`ps` state `Rs`), `/tmp/pdl-read-pal.log` empty, and
**plain `kill`/SIGTERM did not stop it** (needs `kill -9` - the loop
never reaches a signal check). Every OTHER X11-HQ window launched
fine, and pdl-read's own template/manager/`button.sh` had no recent
commits - so it read as WM / environment / "an old bug resurfaced".
It is a parser bug, and it is deterministic given the input.

**Do not chase the wrong layer.** Reverting the recent fullscreen fix
(`bb8ac63d`) changed nothing. Bisecting the shared renderer back
several commits changed nothing. The hang reproduces at every renderer
revision - it is driven purely by what pdl-read's manager publishes.

**Root cause (gdb-traced):** infinite loop in `parse_element()`'s
child loop in `khtpm_core_render.c`, hit during `parse_chtpm()` in
`main()`, **before `XMapRaised`** (hence: process alive, no window):

```c
for (;;) {
    skip_ws(&p);
    if (!*p) return p;
    if (p[0]=='<' && p[1]=='/') { ... return ...; }
    p = parse_element(p, e);        /* never advances */
}
```

`parse_element()`'s first line is `if (*p != '<') return p;` - it
returns `p` **unchanged** for any byte that isn't a tag opener. The
loop then calls it again on the same byte, forever.

**How non-`<` text ends up mid-stream:** `kh_substitute_vars()`
splices a `${var}` value straight into the raw template text *before*
parsing (`parse_chtpm()`, ~line 1293). pdl-read's manager publishes a
doc page into `content="${page_text}"`. That page body contains a bare
`"` (e.g. a Markdown  `"(CORRECT)"`  quote). `parse_attr_value()`
(which just scans `"` ... `"`) ends the value at that inner `"`; the
rest of the page body spills into the stream as raw text; the first
`>` in it (a Markdown `> ` blockquote) closes the mangled tag - and
now there is prose where a child element is expected. Pages with no
`>` after the stray `"` happened to parse (the tail got eaten as junk
attributes up to EOF), which is exactly why it looked intermittent -
short doc pages hid it, one long one exposed it.

**Fix (committed, branch `fix/xhtpm-parser-infinite-loop`):**
guarantee forward progress in the child loop - if `parse_element()`
returns without consuming a byte, skip that byte. The parser is then
robust to any not-well-formed input instead of spinning. The deeper
correctness fix (escape `"`/`<`/`>`/`&` in a `${var}` value spliced
into a quoted attribute, so `content=` text isn't truncated at the
first `"`) is a separate change.

**Rule:** any hand-rolled recursive-descent parser whose input can be
influenced by external data (a manager's published `${var}` values,
here) must guarantee the cursor advances every iteration of every
scan/child loop - a "return unchanged on unexpected byte" leaf plus a
"call until it returns a close tag" loop is an infinite loop waiting
for one malformed byte.

**Diagnostic notes that cost real time (worth their own reflex):**
1. `pkill -f pdl-read-pal.xhtpm` (or `pkill -f pdl_read_manager`) run
   from an interactive shell **kills the shell running the command** -
   the pattern string is in that shell's own `argv`, so `pkill -f`
   matches it. A command that "cannot time out" exiting 143/144 is
   this. Put the launch+kill in a **script file** invoked by name, or
   build the pattern so the literal isn't on the command line
   (`P=$(printf 'pdl%s' '-read-pal')`), or match the binary
   (`pkill -f 'khtpm_core_render[.][+]x .*pdl-read'`).
2. Backgrounding a never-exiting render as `( "$BIN" ... & )` with a
   pipe keeps the calling harness blocked on the inherited stdout fd
   until *its own* timeout. Use
   `setsid "$BIN" ... </dev/null >log 2>&1 & disown`.
3. `ptrace_scope=1` (the default here) blocks `gdb -p` on a process
   that isn't your descendant, and there's no passwordless sudo to
   lower it. Workaround: run the target **as gdb's own child** -
   `gdb -batch -ex 'set startup-with-shell on' -ex 'run <args>' BIN`,
   with a `( sleep 7; pkill -INT -x gdb ) &` beside it to break in and
   dump `bt`. `set startup-with-shell off` made the render fail to
   find its own template - leave shell startup **on**.
4. `<window>` here has no `WM_NAME`, so `xwininfo -root -tree | grep`
   for the app title finds nothing even when the window is mapped -
   grep the expected **geometry** (`560x480`) instead.
5. `<module>`-spawned managers are orphaned when you `kill -9` their
   parent render; repeated test launches pile up dozens of idle
   `pdl_read_manager.+x`. Sweep them (`pkill -9 -f pdl_read_manager`)
   between test rounds, same as pitfall #1's "confirm zero first".

---

## 14. A new scroll/grid/nav "branch" in the shared renderer that TRANSLATES a laid-out subtree (instead of clipping it) breaks header-pinning and thumb direction — reuse the existing scroll path

**Symptom (live report, 2026-09-06, periodic-table element picker):**
pressing **Down** in a scrollable tile grid (a) scrolled the window's
own chrome/header row off the top of the window ("header should always
stay pinned"), and (b) moved the scrollbar thumb the **wrong**
direction (up). "This bug has never happened before" — correct: it was
new code.

**Real cause — three separate house-standard violations in one new
branch** (`layout_sidebar_panel()`'s `<sidebar style="display:flex">`
path + a bespoke `XK_Up/XK_Down` handler + a new `g_default_poe_cols`
global, all added to `khtpm_core_render.c` for this one picker):

1. **Translate, not clip.** The branch laid the whole 118-tile grid
   with `css_layout_pass()` and then did
   `kh_shift_subtree(sidebar, -scroll * row_h)` to "scroll" it. Nothing
   in the default/popup paint path (`kh_serialize_frame_subtree()` /
   `kh_paint_frame_line()`) clips a region to its own box — it draws
   each `Elem` at whatever `y` it carries. Rows scrolled above the fold
   got small/negative `y` values that land **inside the chrome strip
   band** (`content_top`-relative) and painted right over the pinned
   close/minimise/fullscreen chrome. Every *existing* scroll path
   (`layout_scroll_region()`, the swatch-grid path at ~line 4669,
   `layout_scroll_sprite_grid_row()`) instead **positions only the
   visible rows** and parks the rest at `y = -100000` — the chrome is
   drawn in its own later pass and is never touched. `kh_shift_subtree`
   is for a one-shot transient (a dropdown offset), not for a region
   that re-lays every frame.

2. **Direct cursor mutation outside the clamp, one direction only.**
   The bespoke arrow handler did
   `if (row < g_default_sidebar_scroll) g_default_sidebar_scroll = row;`
   — it can only ever *decrease* the scroll cursor, and it writes the
   global directly instead of going through `generic_sbar_register()`'s
   own clamp. Pressing Down moved focus to a lower row; when that row
   index came out `< scroll` (focus outside `[nav_lo,nav_hi]` makes
   `row` negative) the cursor was yanked toward/below zero → thumb
   jumps up. There was no code path that ever scrolled the grid
   *down*. The house already has the right input: `Page_Up`/`Page_Down`
   (handled generically at ~line 6961, adjusting whichever region's
   cursor `g_focus_nav` sits in) plus the `generic_sbar` `^`/`v` nav
   arrows + wheel. A new grid needs **zero** new key handling.

3. **Nav-numbering invisible items.** `kh_assign_nav_subtree()` numbers
   *every* actionable descendant regardless of visibility. Every other
   scroll path only assigns `nav_index` to rows that are actually on
   screen (off-screen → `nav_index = 0`, out of `g_nav[]`, not
   focusable). Numbering all 118 let `kh_nav_step()` walk focus onto
   tiles scrolled out of view — "navigation broke."

**The reuse that was already there and already used by a sibling app:**
the RPG-Maker-Tiles palette (`&.widgits/palettes/palettes-rmmv.xhtpm`)
is the *same shape of thing* — a wide scrolling tile grid with chrome —
and it renders through the **generic swatch-grid path**
(`<window class="palettes-pal database-window">`, tiles as
`<item class="swatch">`), which already gives: width-derived column
count, a clipped scrolled grid, one `generic_sbar_register()` thumb +
nav `^`/`v` arrows, chrome in its own untouched pass, and a
function-local `static` scroll cursor. Nothing new in the shared file.

**Real fix applied:** kept the generic `flex-wrap` support in
`css_layout_pass()` (that *is* a legitimate, reusable flexbox-engine
capability), but rewrote the `<sidebar display:flex>` scroll block to
follow the existing pattern — **clip by hiding off-fold tiles at
`y = -100000`**, shift only the visible band, and **nav-number only
visible tiles** — and **deleted the bespoke `XK_Up/XK_Down` handler and
the `g_default_poe_cols` global** entirely (scroll is `Page_Up/Down` +
sbar arrows + wheel, exactly like every other region).

**Rule (add to the reflexes in pitfall #11):** before adding a *layout*
branch to `khtpm_core_render.c`, grep for an existing sibling that
renders the same shape (`grep -n 'class="swatch"' ; grep -rn
sprite-grid-row ; layout_scroll_region`) and route through it. If you
genuinely must add a branch: it MUST (a) clip by hiding off-screen
children at `-100000`, never translate a subtree that re-lays every
frame; (b) leave every scroll cursor owned by `generic_sbar_register()`
+ the generic `Page_Up/Down` handler — no new key handling, no direct
`g_*_scroll =` writes; (c) nav-number only visible rows. `khtpm-shared-
layout-caution` (auto-memory) already says it: `assign_nav_and_layout()`
runs many times per frame — every mutation it makes must be idempotent,
and a translate-on-top-of-a-fresh-layout is not.

---

## 15. `kill(getppid(), SIGTERM)` to "end the session" actually kills `systemd --user` and logs the whole desktop out

**Symptom (live report, 2026-09-07):** clicking **HQ → `X.quit`** logged
the user out of the entire graphical session, back to the display
manager. They only wanted it to close the house tabs + desktop
entities.

**Real cause:** `khtpm_taskbar_manager_main.c`'s `hq_quit_requested`
handler (the only caller — `#.desktop/livedesk_taskbar.pdl`
`hq_menu_5_cmd = quit`) did, on top of the correct
`ktb_quit_and_save(s)` (close entities + unlink pidfile):

```c
#ifndef _WIN32
pid_t ppid = getppid();
if (ppid > 1) kill(ppid, SIGTERM);   /* <-- */
#endif
exit(0);
```

The comment claimed it "mirrors tp_taskbar.c's quit branch", but
legacy's spec is only *"CLOSE relays + pid unlink"*
(`#.livedesk/livedesk-editor-design.md` line 149) — nothing about
killing a parent. And **`getppid()` is not a house session
supervisor.** This house launches the taskbar manager with
`setsid`/`nohup … &`, so it is reparented — verified live, its parent
is **`systemd --user`** (or `init`). `kill(getppid(), SIGTERM)` there
SIGTERMs `systemd --user` → the whole user session ends. The
`ppid > 1` guard only spares PID 1; it does nothing for the session
manager, a login shell, a terminal, or anything else that happens to
be the parent — so the "polite" path this code was written for
basically never happens, and the destructive one always can.

The sibling quit path already did it right: `KSC_CLOSE_QUIT` (the
strip's own `[X]` button) is just `ktb_quit_and_save(s); g_running = 0;`
— no parent kill, exits cleanly through `main()`'s tail.

**Fix (2026-09-07):** both `hq_quit_requested` blocks in
`khtpm_taskbar_manager_main.c` now do `ktb_quit_and_save(s);
g_running = 0;` — identical to `KSC_CLOSE_QUIT`. `X.quit` closes
everything and stops the strip; the user stays logged in. Logout stays
its own explicit, labelled action (USER menu → Logout → `user:logout`
→ `userpal_logout.+x`).

**Rule:** never `kill(getppid())` (or `kill` any pid you did not
`fork()` yourself) to "tidy up" or "end a session". A process does not
own its parent, and under `setsid`/`nohup` the parent is whatever the
OS reparented it to. To stop your own event loop, clear your own run
flag (`g_running = 0`) and let normal teardown run. Session lifecycle
(logout, session-end) belongs to the explicit, named action for it —
never as a side effect of a "quit"/"close" button.

---

## 16. `kh_substitute_vars()` XML-escapes every `${var}` in a quoted attribute — but `apply_attr()` only *decodes* a hand-maintained list, so a new attribute silently gets `&amp;`

**Symptom (live report, 2026-09-08):** the RPG-Maker-Tiles palette
(and any sprite-grid palette) rendered an **empty grid** — layout
correct, all 32 tiles positioned, but no image blitted.

**Real cause:** since `experiment/xhtpm-attr-var-escaping`,
`kh_substitute_vars()` XML-escapes (`&`→`&amp;`, `"`→`&quot;`, `<`/`>`)
any `${var}` value it splices **inside a template-level `"..."`** — a
correct fix for pitfall #13 ("a bare `"` in a `${var}` hangs the
parser"). The re-parse then stores the escaped text verbatim, and
`apply_attr()` is expected to `decode_entities()` it back. But
`apply_attr()` only decodes an **explicit, hand-maintained list**:
`label`, `onclick`/`action`, `backspace_action`, `content`,
`drop_action`. `sprite=` and `src=` were never added.

This house's own directories are literally `&.widgits/` and
`&.hq-apps/`. A projector feeds `sprite="${t.sprite}"` where
`${t.sprite}` = `".../&.widgits/palettes/sprites/..."`, so `e->sprite`
ends up `".../&amp;.widgits/..."` — a path that does not exist. Every
`hq_sprite()` blit silently fails (no error, blank tile). `label=` on
the same element was fine (it's on the decode list), which is exactly
why it looks like "only the sprites broke".

**Fix (`d71f73e9`):** `decode_entities()` the `sprite=` and `src=`
values in `apply_attr()`, same as `label=`/`action=` already do.

**Rule:** any time you add a new attribute to `apply_attr()` whose
value can come from a `${var}` (i.e. basically any attribute a
projector or `<repeat>` fills), it MUST `decode_entities()` the value
— or accept that a `&`, `"`, `<`, `>` in that value will arrive
XML-escaped. The two sides (`kh_substitute_vars` escape ↔
`apply_attr` decode) must be kept in lockstep. Better long-term:
decode once, generically, for every attribute value at the top of
`apply_attr()` and drop the per-attribute calls — deferred as too
broad a change to make while chasing a live bug, but it's the real
fix for this whole class.

---

## 17. `remove(path)` before `rename(tmp, path)` in a "write-atomic" helper opens a no-file window every write — a file-relay consumer paints one blank/grey frame

**Real, live-caught 2026-09-09** (user: "sometimes during a move
render, the screen goes all grey for 1 frame"). `bv_render_3d.c`'s
`write_file_atomic()` did:

```c
fclose(f);                          /* tmp is complete */
remove(path);                       /* <-- path now MISSING */
if (rename(tmp_path, path) != 0) { ... }
```

The `remove(path)` was a **Windows-only** necessity (Win32 `rename`
won't overwrite an existing dest). On POSIX `rename(2)` replaces an
existing file **atomically** — the `remove` there only creates a
window, once per frame, where `path` does not exist. Any consumer
that `stat`s / `fopen`s the file in that window (here khtpm's
`kh_draw_canvas` reading `rgb_frame_3d_overlay.raw` + its
`.receipt.txt`, ~30×/s during a camera move) sees ENOENT for one tick.

**Fixes (`a4504430`):**
- Producer: `#ifdef _WIN32` around the `remove(path)`. POSIX path is
  just `rename(tmp, path)` — no gap.
- Consumer hardening: `kh_draw_canvas` read the receipt for the frame
  size and, on a mid-write `w/h == 0` tick, `return`ed early — but
  `redraw()` has *already cleared the window buffer*, so returning
  leaves the canvas box showing the cleared background (grey). The
  "keep the last frame" behaviour only holds if the consumer actually
  **re-blits** its cached image every call. Fixed to fall through with
  the cached `c_w/c_h` and re-blit the last good `XImage`; it only
  fills a flat colour when nothing has ever been decoded.

**Rules:**
- A "write-atomically" helper on POSIX = write `tmp` then `rename` —
  **never `remove(dest)` first**. Guard any `remove(dest)` as
  `#ifdef _WIN32`.
- A consumer that repaints from a file another process writes must
  **re-blit its last good copy on every frame** where the read fails
  or looks partial — never skip the paint (the surrounding redraw has
  usually cleared the target already).

---

## 18. A "restore a stale registry line" self-heal that checks a stale in-memory snapshot can create the exact duplicate its own dup-kill logic then SIGTERMs — killing the only real process

**Real, live-caught 2026-09-13** (user: "no bookstack still", then
"theres nothing external to house quiting booktstack it must be in
house. it must be researched and fix. also i keep seeing weirdly
that it redraws then quickly dissapears"). An entity (`book-stack`)
opened a real window, painted a real first frame, then died within
about one second — every single time, on every restart, with zero
crash evidence anywhere (no core dump, `strace -p` blocked by this
environment's `yama.ptrace_scope`). Not a crash at all: the entity's
own manager was sending it a real `SIGTERM`.

**Root cause:** earlier the same day, a real, correct fix
(`ec77a18f`) added `ktb_self_heal_active_desk_registry()` — a
periodic self-heal that restores a registry line for any active-desk
pal it finds genuinely alive via a real `/proc` identity scan but
missing from `#.desktop/livedesk_open.txt`. Its "is this pal already
in the registry" check compared against `s->tabs[]`, a snapshot
`load_tabs()` had taken once at the *top* of that same tick — not the
live file. If the entity's own process self-registered (its real,
separate, one-time startup write) in the narrow window between that
snapshot and the self-heal's own check, self-heal had no way to see
it and appended a **second, genuine duplicate line naming the exact
same live PID**. `load_tabs()`'s own dup-kill logic (real, correct,
needed for an actual zorder-respawn leftover with two DIFFERENT live
PIDs for one entity) saw the entity name twice on its very next read
and SIGTERMed the "duplicate" — which, since both lines named the
*same* PID, meant killing the only real process there was. A crash-
shaped symptom with zero crash: a race between two writers to one
shared file, one of them checking a stale copy of "what's already
there."

**How it was actually found — not guessed:** static reading (checking
every `kill()`/`SIGTERM` call site, checking for stale-registry-line
theories) got close but never confirmed WHO was sending the signal.
The real unlock was upgrading the entity's own `signal(SIGTERM, ...)`
handler to `sigaction()` + `SA_SIGINFO`, so the handler could record
the sender's real PID (via `info->si_pid`) with async-signal-safe
`write(2)` before the process died. The very next occurrence named
the sender directly: the entity's own taskbar manager process. One
real signal, caught once, ended what static analysis alone could not.

**Fixes (`b5443a67`):**
- The self-heal's restore-write is now a single pass **inside the one
  real registry lock**, re-checking the *live* file directly (by real
  cmdline identity, not just a name match) instead of trusting the
  stale snapshot — the duplicate can no longer be created.
- A second, related bug found while writing that fix: the naive fix
  (just call `livedesk_read_open()` again to re-check) would have
  acquired/released the *same shared, process-wide lock fd* from
  *inside* an already-held lock — silently dropping the outer lock
  the instant the nested call returned, leaving the write after it
  unprotected again. **A lock helper that caches one fd per process
  is not safely nestable** — a function that already holds the lock
  must never call another function that also acquires/releases it;
  inline the read instead.
- The `SA_SIGINFO` signal-sender diagnostic was kept permanently, not
  removed after use — cheap, silent when nothing fires it, and it's
  what actually cracked this bug in one shot.

**Rules:**
- A self-heal / restore function that decides "is X already present"
  before writing a shared registry must check the registry **itself**,
  fresh, at write time — not a snapshot taken earlier in the same
  tick by a different, unrelated read. Two real, independent writers
  to one file is exactly the shape where a stale snapshot creates a
  duplicate the OTHER writer's own correct logic then reacts to
  badly.
- When a process dies with no crash evidence (no core, no coredump
  tooling available, nothing in its own history/log right before the
  silence), suspect an external signal before suspecting internal
  code — and get real proof (`SA_SIGINFO` + `si_pid`, or equivalent)
  instead of guessing from source reading alone. A signal handler
  that only sets a flag is blind to *who* sent it; upgrading it costs
  nothing and turns "reaches the loop then vanishes, no evidence" into
  a one-shot, conclusive answer.
- A cross-process lock built on ONE cached, reused file descriptor per
  process (`flock()` on a static fd) is not reentrant-safe across
  function boundaries the way a real mutex might read as — never call
  a second lock-acquiring function while already holding that same
  lock; inline the read/write instead.

---

## 19. A "re-check on every reparse" path that never gates on its own already-computed change flag re-does full work on every unrelated tick — including a periodic, content-free one

Direct live report (2026-09-13): "all options in tb and bottom bar
disappear... top reappeared, but not bottom for a while... there was
no change so why did this happen? even if it is idle or slow cpu, it
shouldn't do that." The taskbar strip's `reparse_chtpm_if_changed()`
computes `peer_changed` (a real mtime check on the bottom dock peer's
own static `.xhtpm` template) up front, specifically so callers can
skip peer work when the peer hasn't changed — then never checked it:
both the incremental-diff-success branch and the full-rebuild fallback
branch unconditionally called `parse_chtpm()` on the peer template
every single time EITHER of the OTHER two trigger conditions fired
(`vars_changed` or the header's own mtime), including a periodic,
completely content-free tick that isn't even about the peer at all.

The strip's own `kh_focus_debug.log` showed this tick firing exactly
once a minute, driven by the taskbar's clock/date display's own
`strftime()` update republishing state - hours of consecutive
`INCREMENTAL_REPARSE ok removed=0` lines, a genuinely successful
no-op diff every time. The peer re-parse riding along on every one of
those was pure waste: a real disk read + parse of a file that (per
this same file's own long-standing comment) never changes again after
boot, repeated once a minute forever, and every one of those was a
fresh, independent chance to hit the exact class of transient-read
race ("bottom tb missing entities") this symptom has already been
chased down and patched **four separate times** this same week, each
time via a narrower, different specific mechanism (a dead pid, a
double-registration kill, an ENOENT race, a content-hash instability
window) - never by simply asking "does this really need to run again
right now."

**Why this is easy to miss:** the guard variable already exists,
already has the right name, already gets computed at the top of the
function for exactly this purpose - it's very easy to read the
function as "of course it's gated" without checking that every call
site downstream actually consults it, especially once the function has
grown multiple branches (incremental success / diff failure / full
rebuild) that each independently re-implement "now update the peer
too."

**Rules:**
- When a function computes a `*_changed` flag specifically to gate
  expensive work, grep every place that does the expensive work and
  confirm each one actually reads the flag - a flag computed but not
  consulted is worse than no flag at all, because it looks correct on
  inspection.
- A periodic, content-free re-publish (a clock tick, a heartbeat, any
  "nothing really changed" republish) exercising a code path is not
  free just because the path reports success - if that path does
  real I/O (a fresh `parse_chtpm()`/disk read) for a sub-part that
  didn't actually need re-checking, it's real, recurring, avoidable
  cost AND an avoidable new roll of the dice against the same known
  transient-failure class, running forever, once a minute, for no
  reason.
- Before adding a fifth patch to the same recurring symptom class,
  check whether an earlier, unrelated-looking "unconditional" call in
  the same function is simply doing more work than it needs to -
  simplifying away needless repeated work can close a whole class of
  timing-dependent bugs that patching the failure mode itself, one
  occurrence at a time, never fully closes.
- When a report says "there was no change, why did this happen" and
  "even under idle/slow CPU it shouldn't do that," take both halves
  literally: find the actual trigger (here, a once-a-minute clock
  republish, confirmed via the existing debug log - not guessed), and
  don't accept "it's just slow sometimes" as an explanation without
  evidence a human can point to (a log line, a timing number).

---

## 20. "Only touch it when it actually changed" is a real fix for ONE flag but a real regression if a sibling window's data comes from the SAME source and was relying on the flag you just narrowed

Direct live report (2026-09-14): "sword and castle aren't on bottom
toolbar... they were there for last 15 minutes. then vanished. its the
same bug we had before." 5th occurrence of the exact "vanishing bottom
tb entities" bounty (`04-bugs/bug_bounty.md`) - but the mirror image of
pitfall #19 above, not a repeat of it. #19 was the peer re-parsing TOO
OFTEN (riding along on unrelated ticks). The fix for that narrowed the
peer's own gate to `peer_changed` — a real mtime check on the peer's
*template file* specifically, reasoning (correct, in isolation) that
the template is static and never touches disk again after boot.

What that reasoning missed: `khtpm_strip_bottom.xhtpm` (the peer) is
almost entirely `<repeat count="${n_tabs}">` — its RENDERED content is
100% driven by the same live vars data (`n_tabs`/`tab_N_*`) the
HEADER's own `vars_changed` marker-gate (`930fd9ba`, the real fix for
the ORIGINAL version of this bug) already tracks. Narrowing the peer's
own gate to "only its template file" silently un-coupled it from that
marker again — for the peer specifically, not the header — because
"template" and "content" look like the same thing for a static window
but are NOT for one built entirely out of `${var}` substitution. The
header kept self-healing on every real data change; the peer quietly
went back to "never, since the template never moves," and nobody
noticed until an entity sat still long enough for the divergence to be
visible (data correct, tab list frozen on whatever was last drawn).

**Rules:**
- When two sibling render targets (a header + a peer window, a main
  view + a preview pane, etc.) are ever unified onto ONE real change
  signal to fix a bug, treat that unification as a single fact about
  BOTH of them — a later "let's only refresh X when X's own source
  actually changes" optimization on just one of them needs to ask
  "does X's own source fully capture every way X's rendered content
  can go stale," not just "does X's template file's mtime move."
- A `<repeat count="${var}">`-shaped template has NO static content of
  its own to have an mtime-relevant "own source" — gating its refresh
  on its template file's mtime is gating on a signal that structurally
  cannot ever fire again after boot. If a window's total content is
  synthesized from vars, its correct "own change" signal IS the vars
  signal, full stop — there isn't a narrower, cheaper one to find.
- Before narrowing a shared/unified change-gate for one specific
  consumer "to avoid unnecessary work," grep every OTHER consumer of
  that same broad flag and ask whether any of them structurally has no
  independent staleness source of its own (i.e., are 100% var-driven)
  — those consumers cannot be narrowed away from the broad flag without
  silently losing all future self-healing.
- This bounty's own history (5 occurrences, `04-bugs/bug_bounty.md`)
  is itself evidence for a general rule: a narrow, targeted fix for
  THIS specific detection gap is not the same as the symptom class
  being closed — each fix has closed one real, distinct mechanism and
  the next one found a different one. Don't declare "fixed once and
  for all" language true just because the CURRENT known mechanism is
  patched; verify the fix against the actual live data path (marker
  growth, published vars, a PNG frame dump), not against "the code now
  reads right."

---

## 21. "Self-heal the CONTENT of a window" and "self-heal the EXISTENCE of that window" are two separate bugs — fixing one says nothing about the other

Direct live report (2026-09-14, ~1hr after pitfall #20 above, same
session): "the bottom toolbar is completely gone. i think it died
again. we have to prevent this bug." Looked exactly like another round
of the same bounty (`04-bugs/bug_bounty.md`'s "vanishing bottom tb
entities" entry) - it was not. A raw `xwininfo -root -tree` dump
(real X server ground truth) showed the header window present, the
bottom bar's own separate X Window entirely absent - while the process
was alive, ticking normally, and its own data was 100% correct
(`n_tabs=2`, right labels, `DOCK_TICK` logging every ~10s like
nothing was wrong).

The fixes earlier that same day (pitfall #20, marker-gate coupling)
were all about `g_dock_peer` - the PARSED DATA/tree for the bottom
bar's content. This bug was one layer lower: `g_dock_peer_win` - the
actual X Window the content gets drawn INTO. Both are set exactly
once at startup (`if (g_dock_peer) { XCreateWindow(...) }`, runs
before the event loop, never revisited), and BOTH are the same real
shape ("a one-time decision with no later recovery") - but they are
two structurally independent single points of failure, not one. A
fix that makes the content self-heal (re-parse on every real vars
change) does nothing to protect the window that content gets drawn
into if THAT was the thing that failed to get created.

**Rules:**
- When a resource is built in two layers - a container (window/
  buffer/connection) and content that gets loaded/drawn/written into
  it - a "does this need to be redone" self-heal check on the CONTENT
  layer does not imply the CONTAINER layer is self-healing too. Ask
  the question separately for each layer: "if the container itself
  were missing right now, would anything notice and rebuild it, or
  would content-refresh logic just keep quietly succeeding into a
  handle that doesn't correspond to anything real?"
- A raw ground-truth dump (here, `xwininfo -root -tree`; elsewhere a
  `/proc` scan, a real DB query, a socket check) beats trusting a
  process's own internal log/state when diagnosing "X is gone but the
  process seems fine" - the process's own logs (`DOCK_TICK` firing
  normally) can be entirely truthful about ITS OWN state while still
  being wrong about whether the thing it's drawing into still exists.
- The safe way to add a recovery check for a resource that's normally
  built once at startup: factor the real creation code into one real,
  reusable function (not copy it into a second "recovery" copy that
  can drift from the original), call it once at startup AND on a
  cheap per-tick liveness probe (here, `XGetWindowAttributes` - a
  real existence+validity check, not a guess) from the main loop.
  Keep it a genuine no-op on the common case (resource already exists
  and is valid) so the check itself never becomes a new source of
  per-tick cost or risk.

---

---

## 22. A numeric IPC contract between two separate binaries is only as safe as its LEAST-updated copy of the constant it depends on

Direct live report (2026-09-15): "it keeps jumping ahead when mouse
clicks bottom tb, to next nav." Spent most of a session chasing this
as a click-coordinate/race bug in the renderer (`khtpm_core_render.c`)
- reordered the event loop, added debug logging at the actual
hit-test - and proved, with a real log line, that the renderer's own
click handling was matching the correct item on every single click.
The bug was never there.

Real root cause: the taskbar manager (`khtpm_taskbar_manager_main.c`,
a SEPARATE binary/process from the renderer) decodes a focus-echo code
the renderer sends it (`6000 + g_focus_nav`, `dock_relay_focus_code()`)
using its own `KTB_STRIP_N_CELLS` constant to figure out which
bottom-bar tab that nav number refers to. That constant was hardcoded
to `15` and never updated when the header template
(`khtpm_strip_header.xhtpm`) gained a 16th real cell at some earlier
point - the renderer's own idea of "how many header cells" is always
computed live from the actual template, so it was correct; only the
manager's copy had drifted stale. Every focus-echo round trip was
silently off by exactly one tab from that point on, and the manager's
own (wrong) answer got applied BACK over the renderer's own (correct)
click on the very next reparse - so from the outside it looked exactly
like the click itself was wrong.

**Rules:**
- When two separate processes/binaries agree on a numeric protocol by
  each hardcoding the SAME count/offset independently (not by one side
  deriving it from the other, or both reading one shared source), that
  number WILL drift the moment either side's real data changes and the
  other isn't touched in the same commit - there is no mechanism
  forcing them to move together, only discipline, and discipline
  fails silently here (no crash, no error, just one-off-wrong output).
- If a bug's symptom is "the position/value is wrong," check both ends
  of every process boundary the affected data crosses BEFORE assuming
  the bug lives in whichever process the user is looking at. The
  renderer was the visible, clickable thing; the actual stale constant
  was in a different binary the user never directly interacts with.
- A real log/debug line placed exactly at the suspected fault point
  (here, the click hit-test loop) that PROVES the suspected component
  innocent is worth more than another round of static reading -
  narrowing "which of the two processes" beats continuing to guess
  inside the one you already suspect.
- The actual fix: collapse the duplicated literal to ONE real macro,
  defined once, that every consumer (including array sizes that used
  to carry their own independent "matches the constant" comment)
  derives from - not a second, better-commented hardcoded copy. A
  comment saying "matches KTB_STRIP_N_CELLS" next to a literal is not
  a guarantee, just a promise nothing enforces; the array literal
  drifted anyway despite exactly that comment already being there
  (see the old `cell_id_pos[15] /* matches KTB_STRIP_N_CELLS */`).
- Longer-term architectural note (from the same conversation, not yet
  acted on): this whole class of bug is a direct cost of an IPC
  protocol built from bare integer code RANGES (`KSC_TAB_BASE 2000`,
  `KSC_SHORTCUT_BASE 3000`, `KSC_SET_FOCUS_BASE 6000`, etc.) that both
  sides must independently know the boundaries of, rather than a
  self-describing contract (named events, or the receiver asking the
  sender for the count instead of assuming it). The magic-range
  convention is simple and debuggable (a human can read a bare number
  in a relay file) but it is exactly this bug's own root cause,
  structurally, and will recur again for any other range unless/until
  it's replaced.

---

## 23. No custom X error handler means ANY X protocol error (a bad Visual/Drawable depth match, anywhere) silently exit(1)s the whole process — "it just disappears" is a real X error, not a crash you'll see

Direct live report (2026-09-15): "clicking cursword now deletes it
from screen !? it used to draw a yellow circle around it." Burned a
huge amount of investigation before finding the real cause: a full
wholesale swap of `tp_main()` (the entire tile/entity-mode function)
against a known-good 09-04 snapshot did NOT fix it — proving the bug
wasn't in that function at all, despite it owning 100% of cursword's
own click-handling, arm/disarm, and shape-mask code. A taskbar-manager
dedup-check revert (a real, separate, correct fix for a different
concern) also didn't fix it. Neither swap/revert helped because the
actual bug lived in neither of those places.

**Real root cause, found only via a live `strace -f -tt -e trace=all`
on the actual click**: no signal was ever delivered to the process.
It called `exit_group(1)` on itself, and the syscall trace right
before that showed the real reason printed to stderr:
```
X Error of failed request: BadMatch
Major opcode: RENDER, Minor opcode: RenderCreatePicture
```
`khtpm_core_render.c` installs no custom `XSetErrorHandler()` — so
Xlib's own DEFAULT error handler runs on any synchronous X protocol
error, which prints the error and calls `exit(1)`. This is true for
EVERY khtpm-family window, not just cursword — any BadMatch/BadValue/
etc. anywhere in the codebase kills the whole process silently, with
no crash dialog, no core dump (even with `ulimit -c unlimited` set, as
cursword's own launcher already does — a clean `exit()` produces no
core, only a real signal-death does), and no stack trace. From the
outside this looks EXACTLY like "the window just disappeared," not
like a crash — there is no visible difference between "closed
cleanly" and "X error killed it" unless you strace it live.

The actual BadMatch: `popup_draw_text()` (a shared helper used by
every popup/context-menu/debug-text draw in the file) hardcoded
`DefaultVisual(dpy, screen)`/`DefaultColormap(dpy, screen)` — correct
for every normal-depth window, but cursword is the one entity in the
house with a real 32-bit ARGB visual (`have_argb_visual`), and its
own debug-log lines (drawn ONLY while armed — never reachable via
right-click, which is why right-click always worked fine) pass its
32-bit ARGB pixmap into this function. `XftDrawCreate()` on a 32-bit
Drawable with a 24-bit Visual is a genuine, unconditional depth
mismatch — BadMatch on RenderCreatePicture, every single time.

**Rules:**
- If a khtpm-family window "just disappears" with no error dialog, no
  taskbar entry, nothing — do NOT assume it's a click-handling/logic
  bug in whatever function visibly owns the feature. First rule it in
  or out with a live `strace -f -tt -e trace=signal,exit_group,kill`
  (cheap, fast) — a real `exit_group(N)` with NO preceding signal
  means the process exited itself, which immediately rules out "some
  other process killed it" AND directs you to look for a `return`/
  `exit()` path, not a kill/SIGSEGV. If that's inconclusive, a full
  `-e trace=all` on the next repro shows the real stderr output
  (including any X error) in the syscalls right before the exit.
- A full-function swap against a known-good reference version is a
  valid, fast way to RULE OUT a function (if the bug survives an
  identical swap, it's proven to live in something that function
  calls, not the function itself) — but don't stop there assuming
  it's disproven the whole file. This bug lived in a shared helper
  defined OUTSIDE `tp_main()`, called both by `tp_main()` and by
  completely unrelated default-mode code — the swap correctly proved
  "not `tp_main()`'s own logic" while the real bug sat one call away.
- Any function that creates an `XftDraw`/calls `XRenderCreatePicture`
  against a caller-supplied `Drawable` must not assume that Drawable
  matches the screen's default Visual/Colormap/depth — query the
  Drawable's REAL depth (`XGetGeometry`) and pick a real matching
  Visual (`XMatchVisualInfo`) when it differs, exactly the way
  `draw_glyph_rgb()`'s own real vis/cm parameters already had to (see
  that function's own header comment — the exact same lesson, learned
  once already for a different function, and still missed here).
  `popup_draw_text()` is now fixed generically (any depth mismatch,
  any future ARGB caller), not just patched for cursword specifically.
- Real, still-open house-wide follow-up (not done as part of this
  fix, flagged here so it isn't lost): installing a real custom
  `XSetErrorHandler()` across khtpm-family windows — even just one
  that logs the error to a real file before calling exit — would have
  cut this entire investigation from most of a session down to minutes,
  and would apply to every future X protocol error, not just this one
  call site. Xlib's default handler's exit-with-no-trace behavior is a
  real, house-wide blind spot, not unique to cursword.

---

*Append new entries here as they're found — this file exists so the
next session doesn't re-discover the same mistake from scratch.*

## 24. One process's stuck `XGrabKeyboard` silently kills the keyboard for EVERY window — and looks like each window's own "focus bug" (2026-09-20)

**Symptom (csv-hq, but any armed field/grid/nav could show it):** mouse
clicks work; arrows, Enter, Esc and typing do nothing; the window shows `^`/`#`
as if armed. Logs: `GRAB key=... rc=1` (`AlreadyGrabbed`), later `late-retry
gave up`. A passive listener (`XSelectInput` KeyPress|FocusChange on the
window, no grab) sees `FocusIn mode=NotifyWhileGrabbed(3)` and **zero
`KeyPress`**. A throwaway third-party client also gets `AlreadyGrabbed`.

**Real cause:** the Cursword pal (`khtpm_entity.+x`, running since 00:41)
took a deliberate display-wide `XGrabKeyboard` when armed and never released
it, because its `kh_ungrab_kbd()` tested a file-scope `dpy` that is **always
NULL in the pal process** (tile/entity mode opens its own local Display - see
the `khtpm tp_main globals footgun` note) - so every release was a silent
no-op. Every key went to that pal. Fixed with `g_kbd_dpy` (`2c1301ab`). Restart
the pal to drop an already-held grab.

**What sent us the wrong way (about two hours):** `override_redirect`
(`livedesk_override_redirect.pdl=true` really is a separate documented bug -
still fix it), missing `WM_HINTS`, the dock's stale grab, `ding.js`, a
"Mutter/XWayland lies" theory. A 5-variant window-property test on the real
display proved window properties did not matter. **Relay/Xephyr tests all
passed** because relay injection bypasses grabs - this is the
`relay-testing-may-mask-real-focus-bugs` rule again, so a passing agent test
proved nothing here.

**Rules:**
1. Any helper that ungrabs must use the SAME `Display*` that grabbed. A helper
   reading a global that "tile mode never sets" is a no-op - grep every
   `XUngrab*`/`XCloseDisplay`/`dpy` use in `khtpm_entity.c` for this.
2. **Before touching window flags or focus code for a "keyboard is dead"
   report, prove whether some client holds the keyboard:** a tiny probe that
   calls `XGrabKeyboard(root)` and prints the return code (`Success` = nobody
   holds it; `AlreadyGrabbed` while a real X window has focus = someone does).
   Note a native Wayland window (your terminal) having focus also makes this
   read HELD - test with an X window focused.
3. Find the holder without ptrace (Xwayland isn't attachable): XRes lists
   clients->PIDs; XRECORD with `delivered_events` KeyPress..KeyRelease plus one
   XTest key tap prints the receiving client's `id_base`. Details in
   `X11-AND-SESSION-PITFALLS.md` (2026-09-20 entry).
4. `kh_focus_debug.log` now records `x_focus` and `_NET_ACTIVE_WINDOW` on every
   HQ click and logs a failed dock grab - read it first next time.

---

## 25. A wait that does not sleep pegs the CPU, and this machine cannot take that (2026-09-30)

**Symptom:** the desktop freezes or the session dies while a board or a
daemon is running. It looks like a random crash. The box is a weak CPU.
One core at 100% for long enough is a crash of the whole house. The
codebase does not matter if the machine is down.

**Real cause:** a poll loop with no sleep, a `sleep(0)` / `usleep(0)`, or
a sleep that the loop skips because it treats its own write as new work.
`bv_render_3d.+x --daemon` sleeps 30ms (`BV_IDLE_POLL_USEC`) only on the
idle branch. If `pchq_board_view.txt` looks changed on every check, that
branch never runs and the daemon renders as fast as it can. The same
class of bug is pitfall 13 (a bare quote spinning the xhtpm parser) and
the leaked engine stacks in this chapter's index.

**Rules:**
1. Every wait sleeps. Do not add a new `sleep` or `usleep` on a path that
   can be skipped, and do not add one shorter than the sleeps already
   next to it. This daemon's idle poll is 30ms. The dock canvas is 16.7ms
   while active and 150ms while idle. `khtpm_entity.c` idles at 200ms.
2. A loop must not treat a file it just wrote, or a file rewritten every
   tick by the window, as a reason to skip the sleep.
3. Do not start a second `bv_render_3d.+x --daemon`, projector, or
   orchestrator to "see if it works." An old one keeps the CPU after the
   window is closed. `proc-mon` (`mon` on the taskbar HQ menu, or
   `sh 44.xyz.01.00/&.hq-apps/proc-mon/mon_scan.sh list`) shows strays.
   Kill those by pid. Do not `pkill -f` a pattern that is also your shell.

The 3D daemon's 30ms wait now runs at the bottom of every pass, including
after a frame. A shared `house_wait_us` so the next loop cannot hide its
sleep in an else is an open bounty, not a header yet
(`04-bugs/bug_bounty.md`, "one house wait"). `house_wait.h` did land
the same day. The 2026-10-09 board walk is pitfall 26, not this one.


## 26. A bigger board makes every pixel walk the whole map (2026-10-09)

**Symptom:** opening the 3D board, or dumping one frame of a Doom page,
heats the machine until the session dies. It looks like a GPU crash.
The box rebooted. Uptime after the incident was minutes, and
`bv_render_3d` was not running anymore.

**Real cause:** `frame_max_steps` was `board_w + board_h + z_count + 32`.
At a 64-wide board that is a short walk. At 256 it is a few hundred
steps per pixel, and the canvas was 2101×948. Fog already hides past
48 cells (`view_fog_end=48`), so the extra steps never reached the
picture. The daemon then slept only its 30ms floor and took the next
frame. `house_wait.h` stops a loop that skips its sleep. It does not
stop a frame whose own work is the peg.

**Real fix:** the CPU walk stops at `fog_end + 8` and never walks more
than 96 cells. The GPU walk has the same fog stop and a 96-step cap
(it was 320). After a frame slower than 30ms the daemon calls
`house_wait_us` for as long as that frame took, then the normal floor.
The guarded binary was compiled and installed. It was not launched.
Do not start `bv_render_3d.+x` to "see if the guard works" until the
dry cost below is in the safe band.

**Profile before a run:** `sh &.widgits/board-viewer/ops/bv_cost_before_run.sh`
reads the caps out of the source and the last scene receipt. It does
not start the renderer. `proc-mon` only sees a process that is already
alive, so it is the check after a launch, not the check before one.


## 27. A wall window on the middle course is one voxel too low (2026-11-06)

**Symptom:** the door's top pane looks right, the wall rock is three
cubes again, and the panes face the right way, but every other window
sits one voxel too low.

**Real cause:** the door transom is the top cube of a three-cube wall
(y 3.05–3.90). The rim `FACE` rows were written at y 2.05–2.90 because
that is the middle of the column. The middle course is wall, the same
as the two cubes of the door. A window matches the transom, not the
middle of the rock.

**Real fix:** the window course is the third cube, the same numbers as
the door transom. `FACE` y is 3.05–3.90. Do not pick a band by eye
when one pane is already approved. Count courses from the floor:
1 and 2 are the door, 3 is the window, then the 0.1 roof cap.

## Manager waits for a child that writes to the manager's own pipe (found 2026-10-08, video-player-hq)

A manager that spawns a decoder (`ffmpeg ... pipe:1`) and reads its output from a pipe froze for good the first time it had to switch videos: it sent SIGTERM and called `waitpid` while still holding the pipe's read end, the decoder was blocked in `write()` into that full pipe, so it could not exit, so the manager never returned (wait channel `do_wait`; the audio child stayed a zombie). **Rules:** close your read end of the pipe *before* waiting for the child; never call `waitpid` on a child without a timeout (SIGTERM, poll `WNOHANG` ~300 ms, then SIGKILL); reap every child you spawn. Diagnose with `ps -o stat,wchan:20` and `ls -l /proc/<pid>/fd`. Fix and context: `&.hq-apps/video-player-hq/README.md`.

## One board shows sky-coloured seams the others do not: look at what THAT board writes that the others do not (found 2026-11-08, Teropoly)

**Symptom:** at a low 3D camera, one-pixel dotted/solid lines across a solid floor, in exactly the sky colour (135,180,220), between rows of floor. The owner's remark was the whole diagnosis: "civ-rpgce and the petslike family do not show it". **Cause (two parts):** (1) the Teropoly page wrote a third `cells.txt` value (per-cell DEPTH, ring 3 / interior 2) that no other board writes, so columns had unequal thickness; (2) the shared voxel walk in `bv_raymarch.frag` ran an exact ray/box test on a cell it had just entered, and when that failed by a rounding error it ended with NO hit, so the pixel showed the sky. **Fix:** plain `floor,wall` rows in the page generator, and fall back to the walk's own entry distance and face in the shader (`bv_gpu_seam` guards both ways; the pre-fix shader is a fixture that must still leak).
**Rules this adds:**
1. When one project shows a rendering artifact and its siblings do not, diff what each WRITES (the data), before touching the shared renderer. The deviation was in our generator, not in "the engine".
2. A hit test that can fail must not mean "no hit" for a cell the walk has already entered; fall back to the walk's own geometry.
3. Reproduce a graphics bug OFFLINE (headless EGL scene, `bv_gpu_seam_test`) before poking the live window: seconds per answer, a negative case for free, no engine-reload ambiguity (CPU-OPTIMIZATION-PITFALLS 31).
4. Count artifacts with a C op on a region that excludes HUD text and the horizon (`img_sky_seams.+x`), with a pre-fix frame as the positive control; never with a shell loop (CPU-OPTIMIZATION-PITFALLS 30).
5. A driver that sets the world's desk must keep asserting it while a game runs: another writer (the editor's board launcher) can rewrite `desk_id` afterwards and the 3D players vanish with the game still "running" (`dsk_driver` launcher-race check).

## 28. Two maps in one minimap, and a campus parked on one cell (2026-11-11)

**Symptom:** `book:centroid` `page:test` shows what looks like two minimaps. `page:live` is a raised green square or a thin brown strip. The agent then treats the harness line as "the island is done", or blames a hot browser for the CPU.

**Real cause:** the test `cells.txt` was 32 by 33. Rows 0–23 are the building island. Rows 24–32 were sky (`0,0,0`) plus a second grass nub, and the minimap paints every row, so the second nub sits under the first map inside one frame. The live sheet was 16 by 16. `mech_new_op` parks each slice at page column 8, row 6, so twelve buildings stack on one corner. `EXTRUDE | W | 4` on grass cells lifts grass. The Islands picture the owner means is book `rpg-edit-hq`, page `start`, not a book named `edit`. The page menu was bound to `n_room` (Bank, Store, Hotel), not `n_desk_opts` (`test`, `live`).

**Real fix:** crop the stray rows and set `height=24`. Grow `page:live` to the blueprint `GRID | 72 | 52` and write each island ellipse and each `BUILD` box at its plan x,y. Observed 2026-11-11: 1940 land cells, 216 wall cells. Grow `cells.marker` by one byte or the maker keeps the old sheet. Do not move the camera. Do not `board_ctl recover`. Do not apply `SCALE | cell_blocks | 4` to make the page fit. Do not add a generator per building. Proof is a dump of the open editor: `XO/31.Nov/nov-10/grok/27.test-one-minimap.png` (one map) and `28.live-land.png` (the lobes, dirt edges, one minimap of the campus). The camera was still at 8,8,1, which is sky beside the lobes, so that 3D shot shows the near plates, not the cathedral mesh. The factory roster (`passed=146`) is the buildings as ledgers. It is not this picture. The short path for the next Grok is `13.agent-coms/GROK/WEAKNESSES-2026-11-11.md`.

**Same day, later.** The island that was `page:live` is now page `small`. Page `live` is a copy for the castle. Slot 35 is a flat orange tile. A wall of it is the solid slab, and the same slot was painting the dirt column under the house because a cell with both a floor tile and a side tile used the side tile below the floor. The shader now uses the side tile only above the floor (`bv_raymarch.frag`, commit `976e2feb3`). The engine reads that file when it starts. Slots 12–15 are little castle drawings, so they are roof caps, not the wall fill. Do not apply scale 4 to `small`. Scale 4 is how `live` grows for the palace, and it is not applied yet. Key `126` on the board relay wakes a frame and also opens the harness menu. Do not send it to refresh the picture.

## 29. The whole island is one weapon-shop tile (2026-11-11)

**Symptom:** page `live` is the right size, and the cliff sides are dirt, but the top is the same picture on every cell: a sword lying on wood, with a green stripe. No forest, no field, no pond.

**Real cause:** the atlas is 16 columns of 24 px. The first row is terrain (slot 1 grass, 2 dirt path, 3 water, 4 sand). The bottom row, slots 32 and up, is objects. Slot 33 is a sword on a shop counter. `land_op` used 33 as "grass", 32 as dirt, 36 as a road, 41 and 42 as other biomes. The top face of a cell is the floor slot, so every grass cell showed the sword. The cliff face stayed the rock slot, which is why the sides looked like dirt while the top did not.

**Real fix:** terrain floors come from the first row only. Grass 1, roads and building pads 2, pond 3, fields 4, pale ground 5. The frame around a building is still wall slot 36, which is the cliff, and only on the outline. Regenerated `live` from seed 11, scale 7. A count of floor slots after that run: 1 = 49524, 2 = 22000, 3 = 655, 4 = 2404, 5 = 21931, and slot 33 = 0. Do not pick a floor slot from the bottom row because a crop of it looks green.

## 30. The minimap is a 256 board on a page that is bigger (2026-11-11)

**Symptom:** the corner map does not match the camera. The yellow eye sits on the right edge, and the island in the corner is not the island in the view. HUD `pos` can still say 8,8.

**Real cause:** the painted minimap copied cells into `g_mm_r[MAX_BOARD_DIM][MAX_BOARD_DIM]` and skipped the copy when either side was over 256. Page `live` is 504 by 364, so the corner fell back to the glyph board, also cut at 256. The eye was then clamped to that board. One pixel per cell of a 504 page is also bigger than `minimap_max_px` (160), and the old draw returned without painting when the result was wider than the window.

**Real fix:** `bv_minimap_box` scales a page that does not fit. The eye uses the same fraction of the full page and is clamped only when it is actually outside. A 16 desk still uses 8 px per cell (128 px). A 504 by 364 page at max 160 is 160 by 115, and cell 400 is pixel 126, not the right edge. Harness `minimap_fit`. The letter grid stays 256. The camera is not moved. Mode 0 (`bv_render_2d.c`) had the same drop on a desk that has `map.png`: it floored the scale at 1 px per cell, then returned when that box was wider than the window. Centroid `live` has no `map.png`, so key `0` took the letter grid and never called that function at all. It now calls the same fit with a 200 px long side (rpg-space does this with `minimap_follow` 0, the whole land), and a desk with only `cells.txt` draws that page in the corner. A 504 by 364 page is 200 by 144. `VIEW | view_2d_minimap | 0` still turns it off, and a page that already fills the window still draws none.

## 31. A harness case that is not registered in harnz does not exist for the owner (2026-11-16)
**Found by the owner, 2026-11-16, and then measured:** 258 case files in `&.widgits/_shared-lib/harness/cases/`, **32** registered as `HARNESS | ... | CASE | ...` rows (`@.apps/*/harness.pdl` and `#.desktop/harness_menu.pdl`), so **226 cases cannot be found or run from the Tools menu / the harnz and tests windows**. The general-purpose dev cases (the "pre-design:office" book is where they belong; its `harness.pdl` has `GLOBAL | no`) are the worst: the phone, app-edit, tsc, stock+x, window_place, layout_studio and many more were written and run by agents with `prisc+x name.pal` and never offered to a human. Four of them were mine this week (`phone_layers`, `stockx_ledger`, `stockx_fetch`, `appstore_local`; registered 2026-11-16).
**Why it is bad:** the owner drives and trusts what he can SEE in the Tools list; a case only an agent can run is a test the owner cannot re-run, cannot show, and cannot notice is red. It also hides coverage (258 vs 32) so nobody knows what is guarded.
**Rule (from now):** a new case is not done until it has a `HARNESS | <id> | <book> | CASE | <label> | <case> | - | - | no | <what it proves>` row in the right book's `harness.pdl` (general dev work: `@.apps/pre-design/harness.pdl`, book `office`), in the same commit as the case. The commit message states the row.
**Fix soon (owner: "fixed soon"), plan:** (1) a C lint op in the harness (`harness_register_lint`, run by a case like `py_lint`/`spawn_lint`: it lists every `cases/*.pdl` not named by any CASE row; baseline file of today's 222 names that may only SHRINK, never get a new name); (2) register the backlog in batches by area (phone, stock+x, app-edit, chain, csv, centroid, harness infrastructure...) with a one-line "what it proves" taken from each case's own header comment; (3) group them in the menu by prefix so 258 rows are not one flat list (the launcher already has `-- tests --`; a per-area page or a submenu is a design question for the owner); (4) cases that need a live window or the network stay out of the menu or carry a label saying so.
**Measure with:** `cat @.apps/*/harness.pdl '#.desktop/harness_menu.pdl' | grep '^HARNESS' | awk -F'|' '$4 ~ /CASE/ {gsub(/ /,"",$6); print $6}' | sort -u` against `ls &.widgits/_shared-lib/harness/cases/*.pdl` (2026-11-16: 258 on disk, 32 registered).
**Addendum 2026-11-16 (owner: "I only see one harnz; open it up and see for yourself"; I opened the real window and the op's list):** harnz and tests are DIFFERENT lists. `harnz` = ACTION rows (a tool that DOES something to the page); `tests` = CASE rows (a check that can fail). Registering cases (the 4 above) therefore never adds a harnz: the harnz window showed exactly ONE row (`stamp this page`, the example). House-wide there were only **9 ACTION rows** (1 in pre-design, 8 in centroid). The design tools agents actually use all session (`app_check`, `layout_check`, `phone_op list`, `store_op catalog`, `dump_frame_png_op`, `cpu_gate`, `commit_scoped`, `xo_export`, the lints) are bare ops with no row. Registered now (read-only, no target needed, run through the real `pick`, seen in the window as rows 2 and 3): `phone: app store catalog`, `phone: list open phones`. NOT registered yet because an ACTION has no way to take a TARGET (a package folder, a window id, a file): `app_check`, `layout_check`, `dump_frame_png_op`; the harnz window's own "+ new harnz (needs a target)" says the same. **Design question for the owner:** give ACTION rows a typed target (pick from a list, or a prefilled field).
**Second trap, same session:** the Tests list shows the LAST STORED RESULT of each case (`results/<case>.txt.verdict.txt`), it does not rerun. `stock+x: quote op [1 FAIL]` was a night-old file from before a fix; a fresh run gave PASS 17. A red or green in the menu needs the file's time next to it.
**Backlog registered, 2026-11-16 (done by a Haiku sub-agent, checked by me):** the 222 unregistered cases now have `HARNESS ... CASE` rows in `@.apps/pre-design/harness.pdl` (237 CASE rows, grouped by area, 10 marked "(live)"; the existing rows are byte-identical, 0 lines deleted). **It broke the menu first:** `harness_menu_op.c` capped ONE book file at `MAXR 48` rows and, past that, printed "too many rows" and wrote NO list at all, so the live Tools menu for `pre-design:office` was empty until I raised the cap to 400 (rebuilt; `harness_menu` 60, `tools_menu` 86, `taskbar_harness_menu` 30, `office_tools` 12, `plugz_hq` 64 all pass; 239 test lines listed). Lesson: a bulk data change needs the CONSUMER run on it before it is called done (the sub-agent flagged it; it did not check the live list). **Still open:** one flat list of 237 tests is hard to use (group or page it: owner decision), the shrink-only lint (`harness_register_lint`) is not built, and each row's last result is only as fresh as its last run (most of the 222 have never been run from the menu).

## 32. A reader of a file another process rewrites must not trust ONE bad read: the minimap flashed a different crop for one frame (2026-11-17)
**Symptom:** the corner map (and for that frame the whole 3D scene) glitches for one frame, then recovers. Owner: "sometimes minimap weirdly glitches for 1 frame to a different crop size". **Real cause (proven by a scratch run, not guessed):** `pieces/world_01/state.txt` is rewritten in place by other processes (clock daemon, menu input, chunk generator) while the engine reads `map_id` and `desk_id` from it every frame. A read that lands mid-rewrite sees an empty value, and five readers treated that as "no page": `maker_ground` went false, the 3D scene went to sky and the map sized itself from the 256-cell glyph board. Blanking `desk_id` for one frame in a scratch copy reproduced it (the old engine's frame differed, then stayed glitched).
**Fix = the OLD hardened reader rules, no new mechanism (owner: "use old hardened standard instead of new things like flock"):** `CENTROID_GOLD_STD.md` "Atomic state-file publish" and pitfall 17 already say a reader whose read fails or looks partial re-uses its last good copy and only acts on a value that persists. `bv_world_ids()` in `bv_render_3d.c` does that for every reader of `map_id` / `desk_id` (last good pair per file, a bad read is trusted only after 100 ms; time, not call count, because several readers run in one frame); `maker_load_base` also keeps its last good page dir when the new one has no `cells.txt`. Result in the same scratch run: the whole frame (3D and map) is byte-identical to the good frame, and a blank that lasts 3 s is accepted as a real change. Nothing was added to the writers (they keep their existing `flock`; this fix does not touch or depend on it).
**Rule:** any engine reader of a state file that other processes rewrite goes through one hardened accessor, never a bare `read_kv_str` per call site (grep: `bv_world_ids`); harness `minimap_fit` has source checks (wiring plus three negatives for a bare read), not a behaviour test; the behaviour recipe is in `16.game/CENTROID-TEST-AND-LIVE-2026-11-06.md` "Minimap one-frame glitch".

## 33. An engine fix does not reach an OPEN board until its session is recreated: "it regressed" is usually a stale engine copy (2026-11-17)
**Symptom:** a fix that was rendered, tested and installed does not show in the owner's window ("snow and roads are not showing again", "the minimap glitches again"), and the same page looks right in a scratch render. Three times on 2026-11-16/17 a correct fix looked like a regression for this reason.
**Real cause (READ and measured):** `button.sh` copies `ops/` into `pieces/sessions/<id>/ops/` when a board SESSION is created (`cp -r "$SCRIPT_DIR/ops" "$SESSION_DIR/ops"`, line ~60), and `bv_dispatch.c` starts the engine as `ops/+x/bv_render_3d.+x --daemon` RELATIVE to the session, so every respawn (the engine exits by design after 270 s idle) runs the SESSION'S copy. Installing a new binary into `&.widgits/board-viewer/ops/+x/` changes nothing for a session that already exists. Measured 2026-11-17: the running engine's exe was the session copy of 23:17:58 (252,304 bytes, flat-colour minimap, click-crop bug, torn-read glitch); the installed fixed binary of 00:00 was 256,720 bytes.
**How to tell in 10 seconds (do this BEFORE believing "regressed" or "fixed"):** `PID=$(ps -eo pid,args | grep '[b]v_render_3d.*--daemon' | awk '{print $1}'); E=$(readlink /proc/$PID/exe); ls -la "$E" &.widgits/board-viewer/ops/+x/bv_render_3d.+x; cmp "$E" &.widgits/board-viewer/ops/+x/bv_render_3d.+x`. A path under `pieces/sessions/` that differs from the installed file = the window runs old code.
**How to deploy a fix:** install the binary (copy to `.swap`, `mv` over; never while testing in a way that kills a running engine), then RELAUNCH the board so a new session is created (kill the window and its stack by exact pid, run the app's `button.sh run`, or the house reset). Owner standing permission 2026-11-17: "reset it if u need always" (an agent may relaunch to deploy or test; still never kill by pattern, never touch the top and bottom bars' process except through `run_khtpm_strip.sh boot`). After the relaunch re-run the exe check above and take a photo.
**Rules:** (1) every report that says "fixed" names which engine copy was verified (installed binary or the session's); (2) a photo of the owner's window is only evidence for the code in THAT session's copy; (3) a scratch render with the installed binary proves the code, not the owner's window; (4) idea to remove the trap (not built): refresh the session copy when `bv_dispatch.c` respawns the engine, because a respawn is already a restart (needs the design-choice test and a decision-log row first).

## 34. A relaunch opened Teropoly, not the page the owner was on: `state/last_book.txt` had not been written since 2026-11-08 (2026-11-17)
**Symptom:** after a board relaunch the editor opened `book:Teropoly page:board` (In: off) instead of `centroid:live`. Owner: "if theres a weird thing make sure the last book page opens".
**Real cause (READ):** two trackers existed and were not connected. `#.desktop/last_pchq_book_page.txt` is written continuously by `pchq_board_projector` (accurate, but the editor launcher does not read it and every pc-hq board shares it). `@.apps/rpg-edit-hq/state/last_book.txt` is what `board/open_board.sh` resolves (`editor_open=last`), and its only writer is `edit_last.sh save`, which no normal code path called (only a harness case), so it stayed at `deskopoly / board` from 11-08 19:15. The launcher then rewrote the engine's `world_01/state.txt` from that stale row.
**Fix (existing verb, no new mechanism):** `open_board.sh` now calls `edit_last.sh save` with the page this editor has open (`map_id` and `desk_id` of its own persisted `pieces/world_01/state.txt`) just BEFORE it resolves; a page that no longer exists is refused by `save` and the older row is used. Harness `edit_last` 12 (source checks for the save, the source file and the order, one negative; with the old launcher put back three checks fail). NOT restored by a relaunch: the selector cell, the camera position and the In: switch (a relaunch lands on the default selector 128,128 and In: off; the camera can sit over empty sky until the xelector moves or the minimap click-to-move exists).
**Rule:** a "last X" row must have a writer that runs on every normal exit path, and the reader should prefer the live persisted state over an old row; check the row's mtime before trusting it. When you relaunch for the owner, say which page it came back on and verify it with a photo.

## 35. A new session drew its first frame at another window's size; a relaunch landed on the book's default desk (2026-11-17)
**Two glitches found while verifying a relaunch (owner: "notice any bugs or glitches? doc and fix them" and "first frame of the hud started with font 2 big out of frame").**
1. **First frame at the wrong size (READ + RAN).** The engine takes its frame size from the window's `pieces/display/board_view.txt` (session copy) and falls back to the shared `#.desktop/pchq_board_view.txt`. A fresh session has no session copy until the window lays out (here it appeared about 95 s after the session was created); the engine drew frame 1 from the shared file (717x430, another board's) and the window stretched it, so the HUD text and the corner map came out too big and partly outside the frame. Worse, the daemon chose its size file ONCE at start, so it stayed on the shared file for the rest of the session. This is also the likely cause of the earlier unreproduced "first frame minimap off scale" report. RAN in a scratch session: old engine frame = 1233240 bytes (717x430) even after the session file said 1127x741; new engine draws no frame until the session file exists, then exactly 3340428 bytes (1127x741). Fix: `bv_wait_session_size` (up to 15 s, then the shared fallback) before the startup `render_one_frame()`, and the loop re-resolves the file until the session copy is the one in use. Harness `minimap_fit` 63 (order check + a negative; sabotage with the wait removed fails the order check).
2. **Relaunch landed on `centroid:test` although the last book said `live` (RAN).** `open_board.sh` appended `CONFIRM_START_MAP` and `CONFIRM_SET_DESK` in one printf; START_MAP regenerates the book on its default desk and finishes AFTER SET_DESK. SET_DESK alone works (tested). Fix: START_MAP, wait until `world_01/state.txt` names the book (max 40 s), settle 6 s, then SET_DESK. Verified by a real relaunch: the state shows `centroid:test` for about 15 s, then `centroid:live`, and stays. Harness `edit_last` 16 (order, no single line with both, negative; the old launcher fails three checks).
**Rules:** a producer that resolves an input file at start must re-resolve it when a better one appears, and must not publish before its true input exists; two commands whose second depends on the first finishing are not sent in one write. Also: `pgrep -f <name>` in a tool command matches the tool's own shell (it returned bash); use `pgrep -x` (exact process name) and compare `/proc/<pid>/exe`.

## 36. A relaunched editor opened on empty sky: the default selector was the middle of the 256 glyph board, not of the painted page (2026-11-17)
**Symptom (owner: "if u see bugs/glitches in frame as we go doc/fix them"; seen in the first photo after the S0 relaunch):** `centroid:live` is 504 x 364 with the island in the middle, but a fresh session's HUD read `pos 128,128,1`, so the camera looked at open sky and a small hero stack. **Cause (READ):** `bv_render_3d.c` read `selector_x/y` from `bv_state.txt` with the default `board_w / 2` of the glyph board (256 wide), and a fresh session has no saved selector. **Fix:** on a painted page (`maker_ground`) the default is the page's own middle (`g_mk.w / 2`, `g_mk.h / 2`, page up to 512); a saved selector still wins. RAN in a scratch session: old engine `pos 128,128,1`, new `pos 252,182,1`. Harness `minimap_fit` 73 (wiring and a negative; sabotage with the old default fails three checks). **Not fixed here:** the xelector piece (`xelector_01/state.txt`, pos 8,8 on that session) and the selector in `bv_state.txt` can still disagree on a fresh session; which one the camera follows depends on the mode (UNKNOWN whether this causes any other visible effect).
**Rule:** a default taken from one board's size is wrong for every page of another size; take defaults from the page that is actually loaded.

## A copied game board lost `In: ON` because its projector pinned a leaked engine session (2026-11-22, D117/D118)
In the Voxel, Robot Trap Auto and Teario-Play windows `In: off` never turned `In: ON` for a human (only the session relay worked, which agents used). The click ran the right action; the window was bound to the WRONG board-viewer session: `pchq_board_projector` started before its own engine registered, took the latest EARLIER live session of the project from `ledger_peers` (a leaked one, directory still there) and cached it for ever. Fix in the shared projector (re-check the cache for 240 s) with harness `in_session_follow`. Two more things surfaced and are fixed the same day: (1) Esc did not release a possession on these boards (nobody published `<board>/state/esc_first.txt`; the projector now does, once per possession), (2) the xelector (outline, HUD `pos`) stayed behind when a possessed desk token moved (engine `desk_token_cell`, harness `token_follow`).
**Rule:** when a window "does nothing", first compare the session the window names (`<board>/state/ui.txt bv_session=`) with the newest session of that project, then the action. A cache that is only invalidated when its target disappears pins a leaked target. Click behaviour differs by board: the first click on an UNFOCUSED tab only focuses it in Teario-Play but activates it in Voxel and RTA, so `relay_drive tap` (two clicks) toggles twice there; read the key log of the session (`pieces/keyboard/history.txt`) to see what was really sent.

## The possession cursor trailed the moved token by one step: two reads of `events.txt` in one frame (2026-11-22, D119)

**Seen:** RTA, HUD `pos 2,11,1` while the car was drawn at 3,11; it settled a frame later. **Cause (reproduced, harness `token_follow` case `midframe-write-*`):** the engine read the desk `events.txt` twice per frame, once in `load_xelector()` (`desk_token_cell`, the HUD pos and outline) and later in `maker_read_events` (the drawn car). The game driver rewrites the file atomically once per move; a rewrite landing between the two reads leaves the cursor on the old cell and the car on the new one (observed with the test hook: cursor 1,1, car 3,1). **Fix:** `ev_snap_take()` reads the file once per frame before `load_xelector`; both readers parse that copy (`fmemopen`), so one frame cannot disagree with itself. Cost: one read instead of two. **Rule:** a fact the frame uses twice is read once; a test for a race injects the write with a compile-time hook (`-DBV_TEST_HOOKS`, env `BV_TEST_EV2`) and keeps a `-DBV_NO_EV_SNAP` negative build. Not proven: the live RTA window (no windows opened in this work).

## A new event type "does not draw": the engine's 128-box and 80-model GPU caps were already full, and my screenshots could not show it (2026-12-07, D226)
`bv_render_3d` silently drops a box past `BV_GPU_MAX_BOX` (128) and a model past `BV_GPU_MAX_MODEL` (80); the rmmc island already used 128/128 and 80/80 before my new rows, so a `tree:` control and a `cloud:` row both vanished. Three screenshot rounds were wrong in different ways (stale frame because the idle engine renders only when woken; `bv_look` takes GAME order, `scene_shot` look: keys take WORLD order; a "difference 133" that was Asa's idle animation; a known-good control never run). Read `scene_report.txt` FIRST (`gpu_box_full`, `boxes_before_events`, `boxes_by_kind_*`), then use `board_probe_op` (see skill `rpg-space-board-driving`, "Seeing a board frame: the toolbox"). A count of pixels in a PREDICTED region beats any eyeball, and a CAL row beats any claim.

## A khtpm window's centre goes blank after a click and "comes back on its own": a flex-row page with a footer relaid out to width 0 (2026-12-10, fixed in `khtpm_render_core.c`, commit 30fec7b78)
**QUICK CHECK, if you see it again (blank centre panel; sidebar, tabs and bottom bar still drawn; starts at a click or focus change; heals at the next content rebuild or relaunch):**
1. **Is it this bug?** Read the window's own frame file `#.desktop/entity_menu_frame_<pid>.txt` (pipe-separated, fields 9..12 = x y w h). If the big panel row (`panel|detail|...` or the grow column) has `w=0` while its siblings are normal, it is this class. Pixels alone prove nothing: a blank PNG is also what a missing var or a hidden `show` looks like.
2. **Is the binary fixed?** The fix is the `KH_FLEX_FOOTER_SKIP` macro in `&.widgits/_shared-lib/khtpm_render_core.c`. An OPEN window keeps the OLD renderer until it is relaunched (`ps -o lstart` of the window against the mtime of `ops/+x/khtpm_core_render.+x`). Relaunch the window by exact pid, never `pkill -f` (it kills your own shell).
3. **Run the judge:** harness case `flex_footer` (11 checks, headless, no window). It builds the renderer from source and fails if a footer takes row space.
4. **Workaround (only this one is verified):** a content rebuild or relaunching the window heals it until the next click. No css workaround was tested; do not guess one (an explicit footer width would make the footer take that much row space). Fix the renderer instead.

**Cause (MEAS: gdb on a scratch debug build, then a headless frame dump):** the page is `display:flex; flex-direction:row` with children sidebar (200 px), a `flex-grow` panel and a `<footer>`. A footer has no css width, so the flex loop sized it from its own previous `c->w`: 0 on pass 1 (panel gets 579), then the dedicated footer layout sets `footer->w` to the window width, so on every LATER pass (any focus change calls `assign_nav_and_layout` again) the footer counted as 779 fixed pixels, `remaining` hit 0 and the panel got width 0. A content rebuild re-parses the tree and resets `c->w`, which is why it healed.
**Wrong turns to avoid:** (a) blaming the periodic load-tick rebuild: idle frames stayed healthy for 30 s with rebuilds still firing, and patching it out would have removed the only healer; (b) blaming the data: `ui.txt` was published atomically and was valid in every version; (c) trusting a screenshot taken right after a rebuild as the cause (a rebuild right before it was the cure, not the cause).
**Rules:** (1) a layout pass must not read a size an earlier pass WROTE for a child that has no css size; pass N must equal pass 1 (idempotent, see `khtpm-shared-layout-caution`); (2) a bug that "heals itself" has a healer: find what runs at the moment it heals; (3) layout bugs are found fastest by reading the rectangles, not the picture: the window writes them every frame (`entity_menu_frame_<pid>.txt`, or `--headless` writes `ascii_frames/<pid>.<n>.objects.pdl`), and `gdb -batch` with a breakpoint on `css_layout_pass` printing its arguments finds the pass that goes wrong (build a `-g -O0` scratch copy through `cpu_gate`; the installed binary has no debug info).
**Full write-up and measurements:** `13.agent-coms/HAIKU/RENDERER-BLANK-CENTRE-HANDOFF-2026-12-10.md` sections 12 to 14.

## "The keys do nothing" in the editor: the window did not have keyboard focus, and my own test run tripped the CPU guard (2026-12-13)
**Keys.** A physical key (and `xdotool key`) goes to the window that has X KEYBOARD FOCUS, not to the window under the pointer. During the In-mode test `xdotool getwindowfocus` said `0xe00003` (another window), so `]`, arrows and Home did nothing, yet the same keys worked at once after `xdotool windowfocus <editor id>` (`]` moved control from Ava to Asa, 3 Right arrows moved Asa 143 to 146, Home twice reset her to 142,100; film XO `32.Dec/dec-12/2.in-mode-real-keys-proof-en-voice-ja-subs.mp4`). Check order when "keys do nothing": (1) `xdotool getwindowfocus` equals the editor window? (click an empty spot of the editor once); (2) `In: ON`; (3) a chat field is not armed (it takes the keys); (4) only then the game: possessed (`xelector_01/state.txt possessed_id`), the ledger replays, the driver is the new binary. The relay shortcut (`interact_relay.txt`, `bv_keys`) proves the game, NOT the keyboard path: say which one a test used. `xdotool key --window <id>` sends a synthetic event to that window and also works for a quick check.
**Guard.** I ran four harness cases back to back (`rmmc_follow`, `rmmc_verbs`, `rmmc_helm`, `rmmc_keysheet`) with no `cpu_gate` around the loop while a browser was busy: the CPU guard acted at 08:48:20 (busy 94 percent, house 76 percent, Chrome 386 percent) and ended 49 house processes, LyfeDesk included. That is OUR footprint (AGENTS: "a guard kill is a finding in our own footprint"). Rule for me: one case at a time, each through `cpu_gate ... run`, and never a `for` loop of cases.

## video_op: `deck` is the SLIDE-deck mode, `render` is the film-from-photos mode (2026-12-13)
I fed a `file | seconds | spoken | subtitle` manifest to `video_op deck`, which reads TITLE/slide rows: the film came out as slides titled "6" with the photographs missing, the Japanese text was read aloud (92 s), and the Japanese caption was tofu. Nothing in the docs or the op was broken (git history: only the 2026-12-11 subtitle column change). For photographs: make `<dir>/manifest.txt` plus `<dir>/snapshots/<files>` and run `video_op render <ABSOLUTE dir> --captions` (a relative dir fails in the concat step). Always open a frame of the finished film (ffmpeg -ss 3 -frames:v 1) before copying it to XO.

## The 3D view is pinned and nothing moves it: a debug camera left on (2026-12-13)
Symptom (owner): the editor board stays on the same picture while the character walks; `i` free roam and wasd change nothing; rpg-dust is fine. Cause: `<package>/pieces/system/cam_look.txt` had `look_on=1` (written by `board_ctl look` on 2026-12-07 16:27 and never switched off); the engine's DEBUG CAMERA (`bv_render_3d.c` ~4163) replaces EVERY camera mode, so the scene report's eye stayed at 160.5,34.5,126.5 whatever the walk or the keys (the HUD and the stored pan numbers still changed, which hid it). Found by comparing the engine's own `scene_report.txt` eye with rpg-dust's, then listing files only the editor package had. Fix: `look_on=0` (backup in tear-live-backups/2026-12-13-claude/cam_look.txt.before); measured afterwards: follow eye 148.5 to 140.5 when she walks 8 cells, free roam eye 108.5,79.5 to 105.5,74.5 with w/a. Prevention: the rmmc driver now shows a pink hint when look_on=1. RULE: a debug override that persists in a runtime file must be switched off by whoever set it (`board_ctl look` off), and any "camera does not move" report starts with `cat pieces/system/cam_look.txt` and the scene_report eye. Film: XO dec-12 `4.camera-follow-and-free-roam-proof-en-voice-ja-subs.mp4`.

## rmmc: the KNOWN-GOOD playable state, and "the day/night is stuck" (2026-12-13)
**Reference copy (owner: "we would hate to lose this").** `/home/no/tear-live-backups/RMMC-KNOWN-GOOD-2026-12-13.zip` (sha256 in the `.sha256` file beside it; `RESTORE.txt` and `files/` inside): ledger, both map folders, the driver source and binary, the editor keybinds and gamekeys, `cam_look.txt` (off), `last_book.txt`, `pal_side` and the engine binary. In the live editor page `rmmc-0000` is a second copy of the same world with its own ledger (`ledger_0000.txt`, a copy of the 0001 ledger at that moment), so a broken 0001 can be compared with it. Test of a good state, in this order: editor focused (click once); `]` takes Asa; arrows walk; the engine's `scene_report.txt` eye changes when she walks (NOT 160.5,34.5,126.5); `i` then `w` moves the eye. Before any change to the driver, keybinds, engine or ledger: re-run that test after it.
**Day/night "stuck" is not a bug.** Since D237 (2026-12-08) the sky and the HUD clock follow the GAME minute: every walking move is one turn and adds 10 game minutes (measured 19:00 to 19:40 over four moves), a day is 144 moves, the clock is derived from the ledger (a projection), so it does not run by itself and it does not change while you stand still. It reads night because my test sessions walked about 120 moves from 12:00 and the clock reached 19:00 and later; it returns to day after about 60 more moves, or by sleeping (Shift+Q in a bed at night). Before D237 the sky followed the desktop clock, which is what the owner remembers. If a "cycle" is wanted per key press the rate is the one number in the DAYLIGHT rows / `rmmc_sun_op` call (day_minutes).

## Pets/chat voices went silent: edge-tts is refused by Microsoft (HTTP 403), not a window conflict (2026-12-13)
Owner: no voice from rpg-edit or rpg-dust any more. Measured: the newest spoken file in `@.apps/rpg-edit-hq/state/audio` is 2026-11-08 and in rpg-dust 2026-10-28 (weeks before any of today's work); a direct `edge-tts --voice en-US-AnaNeural --text "voice test"` fails with `WSServerHandshakeError 403` from `wss://speech.platform.bing.com`, so no NEW phrase can be synthesized (only cached wavs could still play); the audio sink is fine (default sink bluez, not muted, 58 percent). The two windows do not conflict with each other. `net_say.pdl` has `ENABLED | 0` (clock-driven pet speech shipped OFF). Fix path (NOT built): the house TTS is Kokoro on debil (presentations doc); pets' speech needs a Kokoro backend or another local voice in place of edge-tts, as an op behind the same cache. Until then a spoken-voice test needs a CACHED phrase, and "no voice" is not a regression of this week's camera/driver changes.
**CORRECTION of the entry above (same day, owner asked "was it Kokoro before?").** I tested the wrong tool: pets in the petslike boards (rpg-edit, rpg-dust) have spoken through OFFLINE Kokoro since 2026-10-14 (commit 281c400c5, `pet-trainer/ops/pet_tts_local.py`, `petslike_core.c` speak() line ~822 calls it, not `edge-tts`), and that path WORKS: `rpg_edit_hq.+x pet_says ember "voice test" "Hello, this is a voice test."` made a new wav (491 to 492 files) with `flag_voice=1`. No git change overwrote it. What is missing is the TRIGGER: a pet speaks only when a greet page fires `pet_says` (pets meeting each other) while a viewer is open (`viewer_kinds()` and `page_is_up()`), and the rmmc book has only Asa and Ava, no pets and no greet pages; the clock-driven `net_say.pdl` is `ENABLED | 0`. So "no voice" on the rmmc page is expected; switch to a pets book to hear them. Do not test TTS with `edge-tts` (403 since 2026-10-12): use `pet_tts_local.py` or the verb.

## 2026-12-21 session pitfalls (editor windows, feeds, daemon, globe camera)
The full list (20 entries: engine launcher that survives a reset, orange/black close-up, shared game feed, daemon owner, eased camera, page reload marker, 2048-shape cut, show_pointer) is in `16.game/EARTH-POPULATION-AS-ENTITY-PIECES-ROADMAP-AND-TIMELINE-2026-12-20.md` section 5p. Read it before touching `open_board.sh`, `open_pchq_board.sh engine_up()`, `petslike_core.c` watchdog, a game driver feed, or a jump camera level.

## First-person camera "floating, upside down, off the map, only sky" after the FIRST STEP (2026-12-24, found by the owner before me)
**Cause (RAN, from the engine debug log `eye=80.65 38310034.58 85.20`):** in `bv_render_3d.c` the rule "a rig whose events.txt index field is a level L stands at lift L-1" (D184, rmmc) also fired for Doom rows, whose index field is a WALK CLOCK STAMP (milliseconds, 100000 or more; see the 2026-12-23 `rig_walk_ms` note). The body, and with it the pinned eye, was drawn about 38 million blocks up the moment the marine took a step. A standing body was fine, so every standing photo passed. Fix: apply the level rule only when `index < 100000`.
**Why I missed it:** I only photographed a body that had not moved. A first-person or camera test must include MOVING: press an arrow three times, then photograph, then read `scene_report.txt` `eye=` (a y outside roughly -50..50 is a bug on its face).
**Guards to keep:** (1) every camera acceptance = standing photo AND after 3 steps AND after a turn (`q`/`e`) AND after a page change; (2) read `eye=` in `pieces/display/scene_report.txt` and fail on a huge value (add it to the harness case when the engine has a headless frame: `bv_gpu_seam_test`); (3) an events.txt field can hold a stamp or a level: check which writer owns the field before using it as a level; (4) the third-person view hid the same bug as a vanishing body.
**Related traps found the same night:** hidden head/torso must be chosen BY PART INDEX, not by shape (a shape test broke when the arms were moved inward); the rig faces its last step, not the camera, so a first-person body must face the camera's cardinal; the MakeHuman mesh twin of the possessed body must not be drawn from inside its head; a window keeps its engine copy, so a camera fix needs a NEW window.

## OC-agent day on debil (2026-12-15): stale binary, lost header, assets one level up, worker paths
**The long confusion, in one line:** tsots/map071 3D showed generic red-brick tiles and 2D showed no event sprites for hours; every "fix" that only restarted the editor changed nothing, because nothing was wrong with the map, the session, or the render mode.
1. **Per-machine binaries go stale silently.** `&.widgits/board-viewer/ops/+x/bv_render_3d.+x` on debil was built 2026-10-18 while `bv_render_3d.c` was last committed 2026-12-14 (binaries are gitignored, `*.+x`). The Oct binary raymarched fine but never got months of maker-atlas work, so 3D fell back to generic voxel texture. RULE: before diagnosing any renderer/window behaviour, compare binary mtime + md5 against source mtime (`stat` both). Rebuild via `cpu_gate ... run` with the exact line from `board-viewer/scripts/build.sh` (-O3 -march=native -DBV_HAVE_GPU -fopenmp ... -lEGL -lGLESv2), install to canonical AND the live session copy; a running daemon holds its binary "Text file busy" — kill that exact pid first (from `ps`, never `pkill -f` a pattern that also matches your own shell command line: that killed the agent's own shell 2026-12-15).
2. **A header can exist in one copy of the house and not in another.** `bv_render_3d.c` includes `mk_side_place.h`; the file was in house-mirror but missing in TEARIT-HQ, so the rebuild failed while a diff showed both `bv_render_3d.c` copies identical. RULE: when a build says a house header is missing, search the other copy before inventing one; restore + commit (done: `390c7961f`).
3. **Art lives one level above the house folder.** `#.NNEST_ASSETS/` sits at the repo root, outside `44.xyz.01.00/`. A copy made from the house folder only resolves no art -> generic tiles. 2D `bv_render_2d.c` looked up event sheets only in `tsots-characters/`; tsots events use `rmmv-www-img/characters/` (fallbacks added 2026-12-15). 3D event sprites read pre-cut 16x24 `tsots-characters/frames/<sheet>_<idx>_<dir>_<frame>.rgba`; frames for map071/016/017/063/052 were missing and were generated from the sheets (ffmpeg crop+scale, REDOABLE: RPG sheet 12x8 grid, $ sheets 3x4, dir 2/4/6/8 -> rows 0/1/2/3). Desk pictures resolve separately via `assets.pdl` + `_shared-lib/asset_ptr.c` (D202) — that part was never broken.
4. **Free-worker jobs (`oc_job_op`) fail on paths, not models.** Absolute task/input paths -> `oc_job_op: unsafe task path`; paths must be relative to the job dir and the "house" argument must be that job dir. Even then both 2026-12-15 jobs failed (models returned no output; one printed `Host key verification failed` from an ssh transport). S1 was finished as a deterministic extract and judge-passed (`maps=98 uniq=98 evidence=10`). RULE: show judges failing first, and never report a worker as having run when its log says otherwise.
5. **Model choice matters (owner SAID 2026-12-15, not measured here):** the owner was on the "iceman" model for this work and switched to Muse Ember; the session then landed the diagnosis and the fix. Reminder for future OC sessions: use Muse Ember for live-window/engine/shared-C debugging (multi-hypothesis, screenshot-verified); reserve weaker/free models for bounded drafts behind a judge. SAID vs READ: the switch is the owner's report; the fixes above are READ/MEAS on debil.
6. **Still open (not fixed 2026-12-15):** opening rpg-edit a second time closes the first — `@.apps/piececraft-hq/button.sh` kill helpers are scoped per project (`SCRIPT_DIR`), not per window/session UID, so two instances of the same project collide. It needs per-session UID scoping of its kill/find logic. Do not claim multi-window works until that lands.

## ✅ SOLVED 2026-12-16 - "only one rpg-edit board can be open at once" (DO NOT RE-FIX)

**Symptom:** opening a second piececraft/rpg-edit board refocused or closed the first.

**Cause:** the board-viewer widget ledger identity was per HOST project
(`board-viewer:<host>`), so a second board found the first's session and refocused it;
on quit, `kill_own_board_widget` also matched the whole project and signalled the sibling's widget.

**Fix (three files, all marked with this date):**
- `@.apps/piececraft-hq/ops/pc_menu_input.c` - `instance_uid()` appends the piececraft
  session folder name to the ledger id (`board-viewer:<host>:<session>`) and passes it as
  the second `run-widget` argument.
- `&.widgits/board-viewer/button.sh` - `run_widget_session` takes `$2` as the uid and
  registers under the same scoped id.
- `@.apps/piececraft-hq/button.sh` - the quit-side kill is scoped to this session's uid;
  the start-side "spare-live" sweep stays broad on purpose (orphans only).

**If boards still close each other:** check that BOTH spawn sites pass the uid
(the C menu and button.sh's auto-boot line), not that the scoping logic needs changing.
A standalone launch (no session uid) intentionally keeps the old identity.
