# Museum page: the three-floor elevator (spec, 2026-12-01)

**Status (2026-12-01): the TEXT page is built (`elev_op page <ledger> <out.txt>`, a projection rebuilt to the same bytes, harness elev_ledger). The window with buttons is NOT built.** Defaults taken (no answer from the owner yet): one button per tick, a text panel first. What exists:
- The controller: `netlists/elevator3.pdl` (generated from `netlists/elevator3_table.txt` by `ops/tt_to_nand.c`), 80 checks in `harness elevator3`.
- The ledger: `ops/elev_op.c` (`call`, `tick`, `show`, `panel`), 16 checks in `harness elev_ledger`. Every fact is a row: CALL, FLOOR, CLEAR.
- The panel's text data: `elev_op panel <ledger>` (a projection: derived from the rows, safe to delete).

What the page will show (NOT BUILT):
1. Three floors, the car on the current floor, the pending calls beside each floor (the `panel` output).
2. Three buttons, one per floor. A press runs `elev_op call <ledger> <floor>`.
3. A "tick" control (or a timer, DECIDE) that runs `elev_op tick`.
4. The page reads only the ledger. It never writes a state file.

Decisions for the owner (DECIDE):
- The tick: a button per tick (simplest, for teaching), or a fixed timer (realistic)?
- Where the ledger lives: beside the museum page, or in the book of the rpg-edit world?
- Whether the page is a pc-hq window (the house way for a page with buttons) or a text panel first.
