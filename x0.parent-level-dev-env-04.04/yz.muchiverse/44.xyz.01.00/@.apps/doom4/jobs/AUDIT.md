# AUDIT.md - modularity and reuse audit (2026-12-15)

Inputs read: title_driver.c, rmmc_driver.c, civ_driver.c, title_driver.pdl, title_menu.pdl, AUDIT-LOG.md (plus cite_judge.awk and the task logs). Nothing here is a verdict; every finding is tied to verbatim evidence.

## Q1. Do title_driver.c, rmmc_driver.c and civ_driver.c share a relay-driver skeleton that could be one reusable module?

FINDING | immodular | The three drivers each re-implement the same relay tail loop (cursor at the END unless --from-start, `<code> <ms>` parse, key-table lookup, --once / --owner-pid / poll sleep) instead of sharing one relay-driver module.
FINDING | immodular | rmmc_driver.c and civ_driver.c declare the same helper functions under the same names (split, owner_gone, now_ms, run_out, put_if_changed, bump_view), so any fix must be made in several files.
FINDING | ok | All three treat the relay as append-only input and write only projections; the ledger remains the authority.
FINDING | unknown | Whether one module can absorb all three needs a diff of the main loops, because rmmc_driver.c also carries a lot of app-specific UI code in the driver itself.

EVIDENCE | title_driver.c | A byte cursor starts at the END of the file
EVIDENCE | rmmc_driver.c | the cursor lives in memory only (the relay is append-only input, nothing here decides state)
EVIDENCE | title_driver.c | the cursor lives in memory only (the relay is append-only INPUT, it decides nothing)
EVIDENCE | civ_driver.c | The byte cursor starts at the END unless --from-start; it lives in memory only.
EVIDENCE | rmmc_driver.c | static int split(char *line, char **f, int max)
EVIDENCE | civ_driver.c | static int split(char *line, char **f, int max)
EVIDENCE | rmmc_driver.c | static void put_if_changed(const char *path, const char *buf, size_t n)
EVIDENCE | civ_driver.c | static void put_if_changed(const char *path, const char *buf, size_t n)
EVIDENCE | title_driver.c | PRECEDENT (rmmc keys.pdl, quote)
EVIDENCE | AUDIT-LOG.md | a SHARED relay-driver skeleton may exist or be worth extracting

## Q2. Which harness setup blocks repeat (title_driver.pdl and title_menu.pdl)?

FINDING | immodular | title_driver.pdl and title_menu.pdl repeat the same setup prologue: MKDIR app/ops/+x and desk, COPY options.pdl, missions.pdl and keys.pdl, COPY the mothra_base map, hotspots and geom_cells, then build title_op, title_step and title_driver with the same gcc commands.
FINDING | inefficient | With six harness cases repeating that block, a shared setup include or a SETUP verb in harness_case_op would remove hundreds of lines and the drift between copies.

EVIDENCE | title_driver.pdl | @.apps/0_the_title_screen/options.pdl
EVIDENCE | title_menu.pdl | @.apps/0_the_title_screen/options.pdl
EVIDENCE | title_driver.pdl | $HOUSE/@.apps/0_the_title_screen/ops/title_op.c
EVIDENCE | title_menu.pdl | $HOUSE/@.apps/0_the_title_screen/ops/title_op.c
EVIDENCE | title_driver.pdl | mothra_base/hotspots.txt
EVIDENCE | title_menu.pdl | mothra_base/hotspots.txt
EVIDENCE | title_driver.pdl | on a SCRATCH copy of the app and the real base desk files
EVIDENCE | AUDIT-LOG.md | Several harness cases (title_driver, title_drive, title_cars, title_arrest, title_editor, title_menu) repeat the same setup block
EVIDENCE | AUDIT-LOG.md | A shared setup include or a `SETUP` verb in `harness_case_op` may remove hundreds of lines

## Q3. Is any rule hard-coded in a driver that should be an op plus an event page (decision D92)?

FINDING | suspicious | title_driver.c hard-codes the menu/back page routing in C (a toggle between the literal pages mothra_base and menu_base) where title_op could own it as a verb page.
FINDING | suspicious | civ_driver.c says it holds no rule, yet it implements the step_ms move gate and the dup_ms echo filter in C.
FINDING | suspicious | title_driver.c hard-codes the direction encoding (up 0, right 1, down 2, left 3) that its own header calls UNVERIFIED against the engine.
FINDING | suspicious | title_driver.c declares the same static buffer editor three times, a sign that sections were appended rather than factored.
FINDING | ok | The movement, mission and combat rules do live in the ops (title_step decides the move; keys and verbs are data files), not in the drivers.

EVIDENCE | title_driver.c | M is a TOGGLE: in a menu page it goes back
EVIDENCE | title_driver.c | (!strncmp(page, "menu_", 5) ? "mothra_base" : "menu_base") :
EVIDENCE | civ_driver.c | It holds no rule and no number of its own
EVIDENCE | civ_driver.c | if (!strcmp(verb, "move") && step_ms > 0) { long tn = now_ms(); if (g_last_step && tn - g_last_step < step_ms) return 0; }
EVIDENCE | title_driver.c | if (step_ms > 0 && is_walk(K[i].act)) { if (walk_n && ms >= walk_ms && ms - walk_ms < (long)step_ms) break; walk_n = 1; walk_ms = ms; }
EVIDENCE | rmmc_driver.c | a walk press inside the window of the last step is DROPPED, never queued
EVIDENCE | title_driver.c | dir 0 up 1 right 2 down 3 left is UNVERIFIED against the engine
EVIDENCE | title_driver.c | static char editor[PB];
EVIDENCE | title_driver.c | title_step <desk> <x> <y> <action> decides the move (the RULE lives there: walls, heights, hotspots, geometry cells)
EVIDENCE | title_driver.c | the shared keys file (copied by 8 harness cases and compared with the web copy) stays untouched
