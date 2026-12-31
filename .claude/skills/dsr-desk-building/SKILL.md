---
name: dsr-desk-building
description: Use when adding or fixing a button or rule in the DSR market desk (&.hq-apps/dsr). Which files to touch, how to build, test and photograph it without taking the owner's screen, and the working rules. From real runs 2026-12-25.
---

# Adding to the DSR desk
Paths are under `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/&.hq-apps/dsr/`.

1. Rule first: `wsr-reference-game` skill. Watch or read; label anything invented. No Python, no new .sh.
2. `ops/dsr_core.h`: a ledger row, replayed there (the ledger is the only state). Add fields to the reset.
3. `ops/dsr_op.c`: a verb that checks and writes the row, or a REFUSED with a plain reason.
4. `ops/dsr_manager.c`: report lines, and `show_xx=` flags for button rows.
5. `popup.xhtpm` (menus, reports, questions) or `dsr.xhtpm` (the desk itself and the top dropdowns; the map in `16.game` says how both work): `<repeat count="${show_xx}" bind="xx">` rows; button names exactly as the real game.
6. Build both, move the old exe aside, copy as `.exe` and `.+x`:
   `gcc -std=c11 -O2 -w -D_POSIX_C_SOURCE=199309L -o /tmp/dsrb/dsr_op.exe ops/dsr_op.c` (same for manager).
7. Test: add rows to `&.widgits/_shared-lib/harness/cases/dsr_market.pdl` (put them where the case still has
   the cash and control they need). From the harness dir: empty `results/dsr_market.txt`, run
   `harness_case_op.exe cases/dsr_market.pdl`, then `harness_verdict_op.exe` on it.
8. See it: scratch copy of the whole house, never the real ledger. `button.ps1 run` prints the pid. Drive by nav
   number (skill `windows-house-driving`); photograph with its `shot.ps1 -Id <pid> -Out x.png`.
   Stop the window AND its `dsr_manager` child afterwards, or the next copy fails with "resource busy".
9. Commit by explicit path, push only `opencode-win32`, update the rules note in `16.game` and XO `dec-24`.

`report-<kind>` takes lowercase names up to 11 letters. Files are CRLF: edit with exact-match tools.

The window can take a few seconds to repaint: if a photo looks unchanged, check `news_title` in `state/ui.txt` and photograph again. A report button pressed twice closes itself.

## Left to build (2026-12-25)
Financing: public and private offering, bonds, liquidations, spin-off, startup choices. Other Trans: all seven.
Change Managers, Restructure, Antitrust Suit, AutoPilot, Misc Menu, Chart, Fill, Select company. Futures, options,
short selling. Later: governments, lawsuits, wars.

## Current state and next step
The status table and sprint order are at the end of `16.game/MARKET-SIM-DSR-DESK-PROGRESS-2026-12-24.md`.
Watched rules are in `16.game/MARKET-SIM-WSR-RULES-FROM-THE-GAME-TEXT-2026-12-25.md`. Read both before building.
Keep the harness passing; place new checks in a case that still holds control and cash (`pick-<TICK>` first).
Company share counts are per company (`c->shares`); a closed company has 0.

## Time (jb: very important)
Days move with the ticker at the Settings speed; a turn is transactions, never a month. See the time rules in the 16.game rules doc.

Date and time come from the house clock lc_clock (ops/dsr_clock.h). Reuse house modules before writing new ones (jb, 2026-12-25): search the design docs first.

Test every change with the `dsr-test-coverage` skill before reporting it ready.

- A desk with a game in progress asks "continue?" when it opens. In a TEST COPY that replaces the report you injected: create `state/no_welcome` in the copy. Never put that file in the real app folder.
- One click must do something you can SEE. On 2026-12-28 the owner clicked File and Companies and saw nothing: clicks needed two presses and menus only changed a panel. Press each new button once, with the mouse, and look at a photo of what changed.
- The popup is its own renderer process: its pid is a child of `dsr_manager`, and its relay file is its own. Text looks too big for the first 3 to 5 seconds after a renderer starts; that is why the popup is kept hidden and not restarted.

- Before building or changing a control, write down how the reference game OPENS it (dropdown, own window, or no window) in `tests/opens.pdl`, from a picture. Same words on the button is not the same control. Then run `dsr_click_op` (see `dsr-test-coverage`).

## Page layout facts (seen 2026-12-28)
- A `<canvas>` picture must have the exact pixel size of its box (panel minus 12 each way, never under 64 high). Any other shape is scaled to cover and cropped at both ends: that hid the newest months of the desk chart at the small size for four days. Look at the picture with 3 months and with 60.
- `canvas_raw` is one value per window. A second window with its own picture needs its own vars file (`state/pop_ui.txt`).
- A page needs at least one `<sidebar>`; with panels only, the desk shrank to a title bar.
- A `<cli_io>` goes to the bottom of its box unless it has class `top`. A button in the same row becomes an 18 pixel square; give it its own row.
- `show="${var}"` drops a whole panel, so a box can exist for one report only.
