---
name: dsr-test-coverage
description: Use before reporting any Desk Street Raider change as ready, and before asking the owner to try it. How every desk action is tested in every game state, where the record of what was tested lives, and how to add to it.
---

# What was tested, and how to test it again

Owner's rule (2026-12-27): test every possible case before asking them to test.

All paths are from `44.xyz.01.00/&.hq-apps/dsr/`.

| File | What it holds |
|---|---|
| `tests/COVERAGE.pdl` | The last full run: the state each case reached, and one row per state and action (`OK`, `REFUSED` with its reason, `BAD`), then the menu check (`OK` or `MISSING`) |
| `tests/CLICKED.pdl` | Buttons actually pressed on screen by nav number, with the date. Added by hand |
| `tests/states.pdl` | The game states. Add a state when a feature needs a situation none of these reach |
| `tests/menus.pdl` | The buttons each menu has in the reference game. Add only what was seen there |

## Run it
Build with `ops/build_dsr_manager.sh` (or compile `ops/dsr_sweep_op.c` alone), then from the dsr folder:

    ops/+x/dsr_sweep_op <scratch dir> all tests/COVERAGE.pdl

It takes about 35 minutes on windell (24 states) and presses a COPY of the game. It exits 1 if anything is BAD.

## Read it
- `BAD`: crash, nothing happened and no message, a negative number, junk on screen, or a screen with a title and nothing under it. Fix all.
- `REFUSED`: read the reasons. A refusal is right only if the reason is true in that state.
- `MISSING`: the reference game has it and our menu does not.

## What it does not prove
It does not check that the amounts are right (the harness `cases/dsr_market.pdl` does that for the rules it covers), and it does not look at the picture. For layout, photograph the screen; for a button's wiring, press it by nav number (see `windows-house-driving`) and add a row to `CLICKED.pdl`.
