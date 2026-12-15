
## 2026-12-15 grok d4_audit (worker opencode/subq-savant-1.4-free, scratch /tmp/ocjob_cocBAN/AUDIT.md, cmp identical)
FINDING | immodular | The three drivers each re-implement the same relay tail loop (cursor at the END unless --from-start, `<code> <ms>` parse, key-table lookup, --once / --owner-pid / poll sleep) instead of sharing one relay-driver module.
FINDING | immodular | rmmc_driver.c and civ_driver.c declare the same helper functions under the same names (split, owner_gone, now_ms, run_out, put_if_changed, bump_view), so any fix must be made in several files.
FINDING | ok | All three treat the relay as append-only input and write only projections; the ledger remains the authority.
FINDING | unknown | Whether one module can absorb all three needs a diff of the main loops, because rmmc_driver.c also carries a lot of app-specific UI code in the driver itself.
FINDING | immodular | title_driver.pdl and title_menu.pdl repeat the same setup prologue: MKDIR app/ops/+x and desk, COPY options.pdl, missions.pdl and keys.pdl, COPY the mothra_base map, hotspots and geom_cells, then build title_op, title_step and title_driver with the same gcc commands.
FINDING | inefficient | With six harness cases repeating that block, a shared setup include or a SETUP verb in harness_case_op would remove hundreds of lines and the drift between copies.
FINDING | suspicious | title_driver.c hard-codes the menu/back page routing in C (a toggle between the literal pages mothra_base and menu_base) where title_op could own it as a verb page.
FINDING | suspicious | civ_driver.c says it holds no rule, yet it implements the step_ms move gate and the dup_ms echo filter in C.
FINDING | suspicious | title_driver.c hard-codes the direction encoding (up 0, right 1, down 2, left 3) that its own header calls UNVERIFIED against the engine.
FINDING | suspicious | title_driver.c declares the same static buffer editor three times, a sign that sections were appended rather than factored.
FINDING | ok | The movement, mission and combat rules do live in the ops (title_step decides the move; keys and verbs are data files), not in the drivers.
