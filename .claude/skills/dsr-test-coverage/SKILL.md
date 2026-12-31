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
| `tests/opens.pdl` | How each desk button opens in the reference game (dropdown, popup, change) and how that is known |
| `tests/CLICKS.pdl` | The last run of `dsr_click_op`: every button clicked once with the mouse and what was seen |
| `tests/states.pdl` | The game states. Add a state when a feature needs a situation none of these reach |
| `tests/menus.pdl` | The buttons each menu has in the reference game. Add only what was seen there |

## Order of work: click first, count last (added 2026-12-28 after a real miss)

The sweep had passed 9,114 presses while the owner clicked File and Companies and saw nothing. Why it was missed:
1. The sweep runs the VERB behind a button. It never touches the window, so it cannot see a dead button.
2. Screen checks were done by nav number. The mouse needed a second click, and nav driving goes around that.
3. `menus.pdl` compared LABELS. The pictures in our own archive showed dropdowns and separate windows; nobody compared how a button OPENS.
4. The differences list did not say so, and a parity figure was reported from it.

So, before saying ready, playable or a percentage, all of these, in this order:
1. `dsr_click_op` on a test copy: one real mouse click on every button, then what a person would see (dropdown, popup, change, NOTHING),
   compared with `tests/opens.pdl`. A button missing from that list fails as UNLISTED.
2. Put a photograph of the desk beside the matching picture in the menu archive and look at both: where it opens, its order, its size.
3. The sweep, and the harness cases, for the rules.
4. Anything found different goes into MARKET-SIM-DSR-DIFFERENCES-FROM-CLASSIC first, and is fixed second.

Report what kind of test it was. "9,114 verbs run" is not "9,114 buttons pressed". Do not give a parity percentage: name what is missing.

    gcc -std=c11 -O2 -D_POSIX_C_SOURCE=200809L -o click ops/dsr_click_op.c
    click <house> <desk folder> tests/opens.pdl tests/CLICKS.pdl      (desk open, ticker OFF, enough cash to press things)

A checking tool needs checking too. The first three versions of this one were wrong: they called every popup "a change" (it stopped looking
before the popup came), called everything OK because the ticker was running, and then could not find the popup at all. Make a new check
fail once on purpose, and be suspicious when every row says the same thing.
It reads the renderer's text mirror, so it does not prove colours, overlap or cut-off text. Look at the photograph for those.

What the first full run found (192 clicks): Select Player opened a menu instead of switching, and a refused press told the reason only on
the desk, not in the window that was clicked; pressed again it showed nothing at all. Refusals now show in red in the popup and count.
Two other flags were only a busy computer (the wait is now 8 s and says SLOW). A dead-looking button is a fault even when the rule is right.
To go faster, open several test copies and give each a share of the buttons with the last argument.
That argument is a button's name or `@first-last` (its place on the desk): `@0-13`, `@14-32`, `@33-80` on three copies run at the same time.
It clicks each line of a drop-down too. Three wrong results of its own, all fixed 2026-12-29: it clicked a list that was still closing, it kept
the old places after Bigger changed the window, and it matched labels by their first letters. When a whole row of buttons says NOTHING, suspect the tool.

## Several people (added 2026-12-29)
Anything that belongs to one player must be tested with that player AWAY from the desk too. The test that found the most (nine faults) was not a
scenario: take old one-player ledgers, sit a second person down whenever time passes, and player 1 must end with the same figures to the cent.
When a random tester reports nothing, count how often the thing under test really happened. Ours reported a clean run with zero rival moves in it, because
its purchases stopped at the confirm question. A pointer into another player's books goes stale after four loads; that gave one false alarm.

## Run it
Build with `ops/build_dsr_manager.sh` (or compile `ops/dsr_sweep_op.c` alone), then from the dsr folder:

    ops/+x/dsr_sweep_op <scratch dir> all tests/COVERAGE.pdl

On Windows it starts programs directly now (about eight presses a second, one before). Name a state in place of `all` and run up to five at once. It took about 35 minutes on windell before that (24 states) and presses a COPY of the game. It exits 1 if anything is BAD.

## Read it
- `BAD`: crash, nothing happened and no message, a negative number, junk on screen, or a screen with a title and nothing under it. Fix all.
- `REFUSED`: read the reasons. A refusal is right only if the reason is true in that state.
- `MISSING`: the reference game has it and our menu does not.

## Side by side with the reference (2026-12-29)
An independent check found 44 differences that every test above had passed. Rules, sweep and clicks never compare LOOKS. So: photograph each window in
the Classic look, put it beside the archive picture, and compare box places, colours, button order and wording one by one before saying "same".

## What it does not prove
It does not check that the amounts are right (the harness `cases/dsr_market.pdl` does that for the rules it covers), and it does not look at the picture. For layout, photograph the screen; for a button's wiring, press it by nav number (see `windows-house-driving`) and add a row to `CLICKED.pdl`.

## Never change the page files under an open desk (2026-12-29, a real break on the owner's screen)
An open desk rereads `dsr.xhtpm` and `dsr.css` at once, but keeps running the old `dsr_manager`, which does not publish the new names. New pages were
copied in for a commit while the owner's window was open, and it turned into a heap of overlapping boxes for an hour and a half. So: copy pages,
build the programs, reopen the desk, photograph it, all in one go, or do not touch the folder.

## When the company list grows (2026-12-29)

Replay every old test ledger with the program and data from before and after, company by company. Growing the list from 66 to 200 looked harmless, but a startup takes the place of the first company outside the game, so 11 of 130 old games came back changed. The rule for the first unused company now keeps the old count for old games. The rule cases did not catch it; the replay did. Check that the files you replay are DSR ledgers before counting them: a search by file name also picked up 72 ledgers of other apps, and the first count was wrong.

## Look at the pictures, all of them (added 2026-12-29)
1,270 written checks, a button sweep and 8,500 random moves were clean while Help hid lines, showed 12 of its 20 topics, and a new menu flag shared its name with an old one so that four buttons appeared inside every small window. Only opened photographs showed these.
- After any page change photograph every menu at the small size, in Classic and Night, then the big size, and read each one against the reference's list.
- Before adding a `show_xx` flag or a `bind` name, search for it in the manager and the page. Nothing warns about a second one.
- A check that asks for a flag to be 0 passes when the window is closed. Ask for something the open window must show first.
- Have readers who did not write the code compare it with the reference. Four of them found 134 things after the list was thought to be down to three.
- Never build in a folder where checks are running, and never run two check runs in one folder: both gave hundreds of false failures.

## Testing a verb is not testing a button (added 2026-12-29)
Every rule test passed while "Elect Me As CEO" was missing from the window, because the tests sent its verb. So:
- After any menu change, let robots play through a real window of a TEST house (`dsr_player_op relay`, skill `robot-players`): they may only press what is on the screen, and the log says `NOT ON SCREEN` with the button. Then compare the digest with the same game played directly.
- Run window robots with nothing else heavy running; a busy computer makes them time out.
- After any change to prices run `dsr_player_op market <dsr> <scratch> <log> 5 4 120`: it measures the prices the way the reference's saved games were measured.
- New rules hang on the number in the NEW row, so old games replay the same. `fixtures/dsr_ten_companies.pdl` has no `PRICES` row, so the written cases run the OLD price rule unless they copy the real `companies.pdl`.
