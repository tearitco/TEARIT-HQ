# Window layouts as data: the recursive surface (2026-11-29; design + first slice BUILT, nothing drawn in a live window)

Owner 2026-11-29: a crafting window should be a window WITHIN THE EDITOR, made with "canvas draw windows / layouts using the same rules"; "that would be the ultimate recursive surface we want". Decision: D191 in `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`.

## 1. What exists (each line READ in the file named, 2026-11-29)

| Piece | Where | Fact |
|---|---|---|
| Bars as data | `@.apps/rpg-edit-hq/layouts.pdl`, read by `&.widgits/_shared-lib/ops/ui_mode_op.c` (header) | `BAR \| id \| key \| slot \| modes \| default \| group \| note` and `SETTING` rows. A bar is a state KEY in `sides.txt`; the board template shows a row with `show="${key}"`. It switches visibility per mode; it does NOT describe contents. |
| Game popup / bottom bar | `@.apps/rpg-edit-hq/board/pchq-board.xhtpm` lines 192 to 200; written by `game_core.c` | A fixed popup (`gm_title`, `gmt_<i>_text`, `gmb_<i>_label/_act`) and a bottom strip (`gmbar_on`, `gmbar_n`, repeat bind `gmbar`, `gmbar.label/.sprite/.act`). One column of rows or one strip of buttons: no columns, no panes, no second list. |
| Layout Studio | `@.apps/layout-studio/` (`layout_check.c`: tag/attribute tables, `${key}` against a feed; `layout_op`, `layout_flow`) | A checker and catalog of the dialect, run offline (harness `layout_check_editor`). It validates a window; it does not produce one. |
| The model | `&.widgits/canvas-craft/` (`canvas-craft.xhtpm`, `.css`, `canvas-craft_ui.txt`, `ops/canvascraft_manager.c`) | Three columns by flex (`<page class="cc-cols">` row; sidebar 220px, panel `flex-grow:2`, panel `flex-grow:1`), three `<repeat count="${n}" bind="rc\|ing\|iv">` over a key=value feed the manager writes (`iv_0_name=...`). Zero renderer C. Hand written. |

## 2. The gap

A game can declare which bars exist (BAR rows) and fill ONE popup, but cannot declare a window with columns, repeating lists and panes. Canvas-Craft got there by hand (xhtpm + css + a manager), so every new window (the rmmc craft panel, a shop, a bag) repeats that work and none of it is checkable as data.

## 3. The grammar (chosen; rows in a layouts.pdl-style file, `|` separated, same `#` comments as BAR rows)

```
RULE   | max_depth | 3
SOURCE | id | command | bind | fields | count_key                 the game's verb that returns the rows (NEVER run by the compiler)
WINDOW | id | title | class | size WxH | vars | module | key | modes      key + modes exactly as a BAR row, so ui_mode_op can show/hide the window
COLUMN | window | id | width | source | tag | class               width = 220px or grow=N; tag sidebar|panel
LIST   | window.column | source | label | action | scroll | class | empty_id | empty_label | empty_show | empty_class
TEXT   | window.column | id | label | show | class
BUTTON | window.column | id | label | show | action | class
EMBED  | window.column | other_window                            the recursion
```

Why this shape and not more: it is the BAR grammar (pipe rows, ids, keys, modes) plus exactly the four things the dialect has to say a window: a flex row of regions (COLUMN), a repeat (LIST over a SOURCE), a bound text (TEXT / BUTTON), and a region whose content is another layout (EMBED). Everything else (colours, fonts, padding) stays in the window's own css, as in Canvas-Craft.

Compile output, all PROJECTIONS (byte-for-byte regenerable, safe to delete, never read back as input): `<window>.xhtpm` (the Canvas-Craft dialect), `<window>.css` (geometry only: page flex row, one class per column), `<window>_ui.txt` (feed SKELETON: every non-repeat `${key}` of the labels and show gates, counts at 0, the window's BAR key). A generated column class is appended to the column's style class, e.g. `class="cc-sidebar lw-canvas-craft-data-recipes"`.

## 4. The recursion and its limit

`EMBED | win.col | other` makes the column's content `<panel class="lw-cols">` holding the other window's columns, ids prefixed with the embedding column (`bag-items`), so one window can be a column of another to any depth. The limit is DATA: `RULE | max_depth | N` (default 3, the root is depth 0). The op refuses with words and writes nothing for a cycle (exit 6: A embeds B embeds A, or A embeds A) and for depth over the rule (exit 7). The check covers the whole file, not only the compiled window, so a bad row anywhere is found before it ships.

## 5. Data sources: the ledger is the authority (no ghost data)

A `SOURCE` row only NAMES a verb of the game's rules op (for example `canvascraft_manager list-inventory`, or for rmmc a verb of its own op) that returns rows from the ledger and publishes them as `<bind>_<i>_<field>` plus the count key. The window keeps no state: a click is an `action` that calls a game verb (which appends a ledger row); the next feed write is the projection of that ledger. The op never executes a source and never reads a feed back. A LIST or COLUMN naming a source no row declares is refused (exit 5). One SOURCE can feed several windows (Canvas-Craft's inventory column and the bag window below both read `inventory`).

## 6. How the two windows are expressed

Canvas-Craft: `@.apps/layout-studio/samples/window_layouts.pdl`, window `canvas-craft-data`: 3 SOURCE rows, 3 COLUMN rows (220px, grow=2, grow=1), 9 TEXT/BUTTON rows (8 TEXT, 1 BUTTON) and 3 LIST rows. Compiled, its outline (tag, id, repeat count and bind, vars, module src) equals the hand file's line for line (24 lines). Reuse: `bag-list` is one COLUMN and one LIST over the same inventory source. Recursion: `craft-with-bag` embeds `bag-list` in its right column (depth 1).

The rmmc craft panel (DESIGNED only; I did not read rmmc, by instruction): one `SOURCE | recipes | <rmmc rules op, list recipes verb> | rc | id,name,cls | n_recipes`, one for the bag (the ledger-derived bag), a `WINDOW` with a recipe sidebar, a bench panel (TEXT rows for the selected recipe, a LIST of needs, a BUTTON whose action is the craft verb) and a bag column, i.e. the Canvas-Craft rows with other SOURCE commands. The popup feed the other agent builds can stay as it is; this replaces it only when the owner wants a window with columns.

## 7. Verified vs only designed

VERIFIED (harness case `layout_windows`, 101 checks on debil, 0 failed): the op compiles with `-Werror`; parse/compile/verify; generated Canvas-Craft outline equals the hand file's (control: another window's outline differs); the house `layout_check` reports on the generated markup exactly what it reports on the hand file (one `${PKG}`, a renderer built-in; control: a bad markup gives 2 errors); feed keys are all keys the hand-written manager publishes; two compiles are byte-identical, a hand-edited projection is reported by verify (9); refusals (unknown column, unknown window, missing source for a LIST and for a COLUMN, cycle, self-embed, depth, unknown row verb, short row, bad width, duplicate id, unknown window name) each leave the output folder byte-identical (SUMTREE) and the depth control (same chain under max_depth 2) compiles; 8 sabotage mutants of the op each cmp-checked as changed, compiled, caught.

NOT VERIFIED: that the shared renderer DRAWS the generated markup in a live window (no window was opened; no offline parse-and-render op exists, only the tag/attribute/key checker); that `<panel>` inside `<panel>` (the EMBED shape) lays out as a flex row; that two classes on one column (`cc-sidebar lw-...-recipes`) take the width from the second; that the generated window opens as an editor overlay (see 8).

## 8. What the shared renderer would still need (a REQUEST, not done)

1. A first live open of a generated window (owner's go, scratch house) to confirm nested panels, two-class geometry and `${PKG}`.
2. "A window WITHIN the editor": today the output is a standalone window file. The editor's own board template is one file with `<row class="canvas-overlay-*">` overlays; the same WINDOW rows could emit an overlay form (columns as rows of an overlay) or the board template could include a generated fragment. Neither exists; this needs an include or an overlay-columns primitive in the shared renderer, which I did not touch.
3. The `ui_mode_op` BAR key of a window (`key`, `modes`) is written into the feed skeleton but no BAR row is generated yet: a `BAR` compile verb is the next small step.

## 9. Files

`&.widgits/_shared-lib/ops/layout_window_op.c` (op, header = usage), `@.apps/layout-studio/samples/window_layouts.pdl` (data), harness `layout_windows.pal` + `cases/layout_windows.pdl`. Build: `gcc -std=gnu11 -Wall -Wextra -Werror -Wno-misleading-indentation -Wno-format-truncation -O2 -o ops/+x/layout_window_op.+x ops/layout_window_op.c`.
