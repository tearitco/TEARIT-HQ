# UX framework: human ease of use, from the precedent of the house (2026-12-15)

**Read this before you write or fix ANY driver, bar, banner or menu of a game played in the editor.** Owner, 2026-12-15: "make a specific framework for human ease of use based on precedent of entire house, take nothing for granted, do real UX research and document for future agents."

## Provenance (so you can trust it exactly as much as it deserves)
- Part A (sections 1 to 8) was drafted by a free worker (opencode subq-savant-1.4-free on debil, job `@.apps/0_the_title_screen/jobs/mv_ux.job.pdl`) from COPIES of 13 house files: `rpg-edit-hq/gamekeys.pdl`, `rmmc/keys.pdl`, `rmmc/ops/rmmc_driver.c`, `title_driver.c`, `rmmc/vox/rules.pdl`, `game.pdl`, `state.pdl`, `tutorial.pdl`, `keylabels.pdl`, `hotbar.pdl`, `helm.pdl`, `pose.pdl`, `desks.pdl`. The judge `jobs/mv_ux_judge.awk` checked that every `EVIDENCE | file | quote` line quotes its file VERBATIM (110+ lines, 0 failed) and that 3 or more `UNKNOWN` lines exist. A verbatim quote proves the quote, not the worker's conclusion: I read every line and found no claim the quotes do not support. Some quotes are my own comments in `title_driver.c` (written 2026-12-15 after driving); treat those as recent, not old precedent.
- Part B is MY audit of the title book (`@.apps/0_the_title_screen`) against the checklist, from driving the live editor with real keys on 2026-12-15 (commits 1ec55745c, 8257c1685, 14b982f84). Every status below says whether it was observed.
- NO player test exists anywhere in the house (see section 8). This is precedent, not measured usability.

# Part A: the worker's framework (evidence-cited)

This draft is a UX framework for a game played inside the editor, derived only from the precedent in the copied house files. Each claim is followed by verbatim evidence from those files; section 8 states what the files do not show.

### A1. Principles

**A driver is a translator, not a second game.** It turns human keys into the same verb pages a harness would call, and the ledger remains the authority.
EVIDENCE | rmmc_driver.c | the HUMAN controller of Asa
EVIDENCE | rmmc_driver.c | turns each key into the SAME verb pages the beat op plays
EVIDENCE | title_driver.c | write NO fact itself
EVIDENCE | rmmc_driver.c | the ledger is the only game state

**The screen is a projection.** Write it only when its bytes change, and never let it decide an outcome.
EVIDENCE | rmmc_driver.c | The UI feed (--feed) is a PROJECTION written only when its bytes change (temp + rename)
EVIDENCE | title_driver.c | A PROJECTION of the ledger (nothing is decided by it), rewritten only when its bytes change
EVIDENCE | rmmc_driver.c | All of this is a PROJECTION of the view; the ledger is the only game state

**Tell the person what to do before they press anything.** The banner is part of the control, not decoration.
EVIDENCE | title_driver.c | THE BANNER TELLS THE USER WHAT TO DO
EVIDENCE | title_driver.c | keys do nothing until you do
EVIDENCE | rmmc_driver.c | Press ] to take control of %.40s: then the arrows walk (Home twice resets)

**A silent key is a bug.** Every press should leave a visible result, even a refusal.
EVIDENCE | rmmc_driver.c | a silent key is a bug
EVIDENCE | rmmc_driver.c | the last key and what came of it, on screen

**Keep the words short enough for the space that actually exists.**
EVIDENCE | tutorial.pdl | the editor's left bar is 190 px wide, about 20 characters a line
EVIDENCE | tutorial.pdl | text past two lines is clipped, so a longer goal loses its end on screen
EVIDENCE | rmmc_driver.c | each result fits the 2-line, ~20-char bar after

**Derived data must be regenerable.** A preference may change the view; it must not silently become game state.
EVIDENCE | state.pdl | no ghost data, owner 2026-11-07
EVIDENCE | state.pdl | the ledger is the authority; never delete, never hand-edit
EVIDENCE | state.pdl | only WHERE the lesson started; the progress is always derived from the ledger

### A2. What reaches the game (input)

**Only keys forwarded as GAMEKEY reach the game, and a forwarded key is consumed instead of being used by the camera.**
EVIDENCE | gamekeys.pdl | The engine forwards a key ONLY when its code is a GAMEKEY row
EVIDENCE | gamekeys.pdl | while a game-driven token is possessed
EVIDENCE | gamekeys.pdl | a forwarded key is consumed (it is not also a camera key)

**Possession comes first.** A human seat alone does not mean control, and without a possessed token the keys never reach the driver.
EVIDENCE | rmmc_driver.c | a human SEAT row alone is not control: the arrows still move the cursor
EVIDENCE | rmmc_driver.c | the banner says YOU CONTROL only then
EVIDENCE | title_driver.c | the keys never reach this driver

**The relay is append-only input.** Do not replay history by accident, and wait for a complete line.
EVIDENCE | title_driver.c | history is never replayed
EVIDENCE | title_driver.c | a half-written last line waits for its newline
EVIDENCE | rmmc_driver.c | the relay is append-only input, nothing here decides state
EVIDENCE | rmmc_driver.c | the relay was trimmed: start over

**A page with no desk row is a dead end on purpose.** Read and drop its keys, and say so in the bar.
EVIDENCE | desks.pdl | A page with no row is looked at, never written (the driver says so in the game bar)
EVIDENCE | rmmc_driver.c | page %s has no row in desks.pdl: keys are ignored there
EVIDENCE | rmmc_driver.c | a page with no desks.pdl row: the keys are read and dropped, never replayed later

**A harness seat refuses keys and writes nothing.** A human must be seated through the ordinary verb page.
EVIDENCE | rmmc_driver.c | while the seat is `harness` every key is refused
EVIDENCE | rmmc_driver.c | (exit 24 with --once, a message in the feed otherwise) and NOTHING is written
EVIDENCE | rmmc_driver.c | refused: the seat is %s, keys are ignored (exit 24)

**One driver per session.** A second Play press should exit quietly rather than fight for the relay.
EVIDENCE | rmmc_driver.c | one instance: a second Play press finds the lock held and ends quietly

**The launched interfaces are explicit.** Preserve the relay, feed, editor package and lock paths named by the GAME row.
EVIDENCE | game.pdl | Play starts rmmc_driver (2026-11-26): it follows the open page (desks.pdl), the possessed rig: token and the seat, and turns the keys the engine forwards into the verb pages.
EVIDENCE | game.pdl | --feed {editor}/state/game_ui.txt
EVIDENCE | game.pdl | --lock {editor}/state/rmmc_driver.lock

### A3. Feedback: banners, bars and messages

**The feed is the shared surface for who, where, seat, hint and last message.** Keep it a pure projection.
EVIDENCE | title_driver.c | who is controlled, where, the hint and the last message
EVIDENCE | rmmc_driver.c | who Asa is, where, the seat and the last message
EVIDENCE | title_driver.c | the editor shows whatever <editor>/state/game_ui.txt says while gm_on=1

**A result is temporary.** After a few seconds, fall back to the standing hint instead of a stale refusal.
EVIDENCE | rmmc_driver.c | a key result fades to HINT after 8 s
EVIDENCE | rmmc_driver.c | a refusal stayed on the bar forever
EVIDENCE | rmmc_driver.c | then the line falls back to the sentence instead of the idle hint

**Put the tutorial sentence where the player can see it.** The centred popup may be off by design.
EVIDENCE | rmmc_driver.c | the goal sentence went only to gmt_2_text, which the editor draws in the centred popup
EVIDENCE | rmmc_driver.c | this book turns the popup off (gm_pop=0, owner: "the centred popup is ugly")
EVIDENCE | rmmc_driver.c | The LEFT BAR's message line now carries it whenever no key result is fresh

**The hint is one line for a stranger.** Clear it when the session ends.
EVIDENCE | rmmc_driver.c | one line for a stranger, drawn pink at the top of the board
EVIDENCE | rmmc_driver.c | Written only when it changes; empty text clears it

**The bottom strip is data-driven too.** A hotbar slot is a config row; clicking it or pressing its number changes only a preference.
EVIDENCE | hotbar.pdl | The slots become the generic bottom strip of the editor (game-bar, keys gmbar_*) in the feed rmmc_driver writes
EVIDENCE | hotbar.pdl | a click runs rmmc_pick_op <item>
EVIDENCE | hotbar.pdl | the picked slot is a PREFERENCE (play/pick.txt), not a ledger row (it changes no outcome)

**The key sheet is generated from the same key rows and a label file.** A key should not be able to ship without words.
EVIDENCE | keylabels.pdl | every GAMEKEY row of rmmc-pchq/pieces/system/keybinds.pdl gives the key (its code shown as a name) and THIS file gives the description
EVIDENCE | keylabels.pdl | a key cannot ship without words
EVIDENCE | keylabels.pdl | The popup is narrow (about 26 characters a line) and short, so lines are kept brief

### A4. Movement feel: held keys, step rate, momentum, gravity

**A held direction key is a stream, not one press.** Rate-limit walk steps and drop, rather than queue, the repeats inside the window.
EVIDENCE | keys.pdl | a held arrow key repeats ~55 times a second
EVIDENCE | keys.pdl | a press inside it is dropped, not queued
EVIDENCE | rmmc_driver.c | a held key repeats 50-60 times a second and used to queue one step per repeat
EVIDENCE | rmmc_driver.c | the window starts when the PREVIOUS step has FINISHED
EVIDENCE | keys.pdl | 120 = about 8 cells a second
EVIDENCE | keys.pdl | 0 = every press steps (the old behaviour, a backlog builds)

**The pose is not a ledger row.** The driver expires it after idle_after_ms, and polls more slowly when nothing is happening.
EVIDENCE | keys.pdl | idle_after_ms = how long after the last key the pose goes back to idle
EVIDENCE | pose.pdl | the expiry is the DRIVER's job: the ledger has no clock, so idle is never a ledger row
EVIDENCE | keys.pdl | The first key after a rest can be this late
EVIDENCE | keys.pdl | idle_poll_ms: how often the driver looks at the relay file when no key came for 3 s

**Walking is one MOVE row with bounded climb and fall.** The rules, not the driver, hold the numbers.
EVIDENCE | rules.pdl | move_max must be at least 1 + the larger of step_up and fall_max (1 + 3 = 4)
EVIDENCE | rules.pdl | climbing out of water: the shore of a lake is 2 above its shallow bed, so a wader may step up 2
EVIDENCE | pose.pdl | MOVE_LEVEL a MOVE that changed the level (a jump's two rows, a step up, a drop)

**Vehicles add momentum.** Fixed dt, gravity, traction, steering loss, braking and fuel all come from rules.
EVIDENCE | rules.pdl | dt per drive row, cell size, the most cells one row may move, gravity, rolling resistance
EVIDENCE | rules.pdl | steering (slowest speed that can turn, speed kept after a turn in percent, drive rows before the next turn)
EVIDENCE | rules.pdl | the fastest speed one may get out at
EVIDENCE | rules.pdl | an empty tank refuses it (exit 32)

**Rocket flight is the same law with real gravity.** Do not hand-tune a feel that the physics rules already define.
EVIDENCE | rules.pdl | the platformer law (velocity += acceleration x dt, position += velocity x dt) on a round planet with real gravity

### A5. Menus, back and release

**Esc belongs to the editor, not the game.** In a menu, provide a back path that does not depend on the game receiving Esc.
EVIDENCE | gamekeys.pdl | Esc is NOT listed: the editor window itself handles Esc
EVIDENCE | gamekeys.pdl | release the possession first, then leave the interact mode
EVIDENCE | title_driver.c | Esc never reaches a game (the editor window takes it: release possession, then leave interact)

**Back must be explicit.** M toggles menus back, menus say how to leave, and the helm can be released with Enter as well as Esc.
EVIDENCE | title_driver.c | M is a TOGGLE: in a menu page it goes back
EVIDENCE | title_driver.c | menu - walk onto a label and press Enter, M goes back
EVIDENCE | gamekeys.pdl | the helm releases on Enter too
EVIDENCE | gamekeys.pdl | beside a car or rocket asks Take the helm; while seated, releases it
EVIDENCE | helm.pdl | while seated, Enter or Esc releases the helm (the same page gets her out; refused in flight)

**Only one popup at a time.** Opening another closes the first, and every popup needs a visible close or back control.
EVIDENCE | rmmc_driver.c | the helm popup wins over the craft panel
EVIDENCE | rmmc_driver.c | opening it closes the craft panel (one popup at a time)
EVIDENCE | rmmc_driver.c | The last button closes the panel
EVIDENCE | rmmc_driver.c | a PREFERENCE like pick (no seat check, no ledger row, no pose)
EVIDENCE | rmmc_driver.c | Display only: nothing here is a ledger row

**A back action with nowhere to go should say so, not look dead.**
EVIDENCE | title_driver.c | nothing to go back to

### A6. When a key does nothing: say why

**When the game is not controlled, say who to possess and how.**
EVIDENCE | rmmc_driver.c | Press ] to take control of %.40s: then the arrows walk (Home twice resets)
EVIDENCE | title_driver.c | keys do nothing until you do
EVIDENCE | title_driver.c | arrows or WASD move, Enter or E acts, N next entity, M menu, Esc back

**Name the specific obstruction.** Seat, page, camera, debug camera, vehicle, wall and stale save are different problems with different fixes.
EVIDENCE | rmmc_driver.c | refused: the seat is %s, keys are ignored (exit 24)
EVIDENCE | rmmc_driver.c | page %s has no row in desks.pdl: keys are ignored there
EVIDENCE | rmmc_driver.c | The camera is detached (free roam): press U or Y to follow %.40s
EVIDENCE | rmmc_driver.c | A debug camera is pinning the view (cam_look.txt look_on=1): set it to 0 so the camera follows
EVIDENCE | rmmc_driver.c | no vehicle within reach: stand beside the driver door
EVIDENCE | title_driver.c | if (strstr(out, "BLOCKED")) snprintf(msg, sizeof msg, "blocked");
EVIDENCE | title_driver.c | nothing here
EVIDENCE | rmmc_driver.c | Your old saved game did not fit this world: a NEW game started (old one kept as ledger.txt.stale-...)

**Ask before a destructive or disorienting action, and give the second press a deadline.**
EVIDENCE | rmmc_driver.c | reset? press it again
EVIDENCE | keys.pdl | reset_confirm_ms: Home asks "reset? press it again"
EVIDENCE | keys.pdl | a second Home within this many ms resets
EVIDENCE | keys.pdl | a stranger reading the bar pressed again after about 2 s and was asked again

**Keep the reason long enough to read, but strip noise.** A pause warning is not noise.
EVIDENCE | rmmc_driver.c | the long "(direct: the page did not run)" tail is noise on the bar, but a PAUSE is the owner's switch and must stay visible
EVIDENCE | rmmc_driver.c | events paused

### A7. Checklist for a new driver or book

Each item is meant to be testable from files or from one run, not judged by taste.

1. **Relay framing:** feed the driver a complete `<key> <ms>\n` line and a half-written line; the half-written one must wait, and a trimmed relay must restart from zero.
2. **Forwarding filter:** send a code that is not a GAMEKEY row and a GAMEKEY with no KEYVERB row; neither may produce a game action.
3. **Possession gate:** with no possessed token, confirm the banner tells the person to take control and that no key acts.
4. **Seat gate:** with a harness seat, confirm every key is refused with exit 24 in `--once` mode and that the ledger is unchanged.
5. **Page gate:** open a page with no desks.pdl row; confirm keys are dropped rather than replayed later, and that the bar says why.
6. **No silent key:** press every mapped key once; each press must produce a bar or message result, including a refusal.
7. **Short text:** put the longest refusal through the real bar; confirm it fits the two-line, roughly 20-character-per-line space and keeps any pause warning.
8. **Walk repeat:** hold a direction longer than `step_ms`; confirm repeats inside the window are dropped and no backlog walks on after release.
9. **Idle pose:** stop pressing; confirm the pose returns to idle after `idle_after_ms` and that the idle re-projection writes no ledger row.
10. **Slow poll:** leave the game idle for more than 3 s; confirm the loop uses `idle_poll_ms` and that the first key after the rest still arrives.
11. **Popup exclusivity:** open the craft panel, inventory, key sheet and helm in turn; confirm only one is shown and each has a visible close or back control.
12. **Helm path:** stand beside a vehicle and press Enter; confirm the helm question appears. Seat yourself, then press Enter and Esc; confirm each release path says what happened, including a refusal in flight.
13. **Reset confirmation:** press Home once; confirm it asks. Press again inside `reset_confirm_ms`; confirm it resets. Wait too long; confirm it asks again.
14. **Back with nowhere to go:** open a menu that has no parent and choose back; confirm the bar says there is nothing to go back to.
15. **Projection stability:** leave the game unchanged; confirm the feed is not rewritten. Change one visible fact; confirm it is rewritten atomically.
16. **Single instance:** start a second driver on the same session; confirm it exits quietly instead of consuming the relay.
17. **Hint cleanup:** end the session; confirm the hint text is cleared rather than left on the board.

### A8. What this evidence does not show

UNKNOWN | The files do not include a measured player test or human-factors result for any of these choices; they are comments, rules and code, not usability measurements.
UNKNOWN | The files do not show how every feed field is drawn: colours, fonts, popup layout and clipping beyond the note that the left bar is about 190 px wide and 20 characters a line.
UNKNOWN | The files do not show what happens when two GAMEKEY rows share one code, or when a KEYVERB row is missing; the driver simply takes the first matching name it finds.
UNKNOWN | The files do not show a timeout or confirmation for the helm, craft, inventory or key-sheet popups; only the reset key has a confirmation window.
UNKNOWN | The files do not show how a game pad or a mouse-only player reaches the game; the documented input is a key relay.
UNKNOWN | The files do not give a general recovery for a corrupt ledger or relay beyond the stale-ledger rename and the documented exit codes.
UNKNOWN | The files do not prove that every refusal message is short enough for the bar; the comments record that some were clipped and were shortened by hand.
UNKNOWN | The files do not define a complete code-to-name mapping for every key; key_name shows only some examples.

# Part B: audit of the title book against this framework (observed 2026-12-15)

| Item (A7) | Title book status | Evidence |
|---|---|---|
| Possession gate (3) | WAS BROKEN: after a page switch the editor drops possession and keys do nothing until `]`, and nothing said so. FIXED: the banner reads possession and says Press ] | live photos, commit 8257c1685 |
| Forwarding / relay (1, 2) | The driver tailed the board SESSION relay, but the editor forwards game keys to `rpg-edit-hq/state/interact_relay.txt`: the keys arrived and were never read. FIXED by launching on the right path. TRAP for every new driver: copy the relay path from the book's GAME `driver` row, do not guess | ledger before/after, `Up` moved y 490 to 489 only after the fix |
| No silent key (6) | Esc: silent (the editor keeps it, section A5). M on the menu said "nothing to go back to". FIXED: M toggles, arrival message says what to do, case `title_menu` 11/11 (the old source fails 4) | live drive, harness |
| Page gate (5) | The title book has NO `desks.pdl`-style row and no GAME `driver` row, so the Play button does not start its driver; it was started by hand with `--editor`. OPEN | `game.pdl` has only the desk list |
| Entity switch (N) | After N the new entity was on another page than the one shown, so keys looked dead. FIXED: the view follows the entity | live drive, ledger |
| Walk repeat (8) | The title driver has NO `step_ms` window (precedent: rmmc `keys.pdl` step_ms 120 = about 8 cells a second, a press inside the window is dropped). Ten real presses sent in one call moved the clone ONE cell; presses 0.8 s apart all counted. I did NOT establish whether the engine, the relay or the driver dropped them. OPEN | live drive |
| Gravity / fall | The title step rule has a `step_up` (tallest climb per move) and NO fall rule: the rmmc rules have `fall_max` and `move_max` (section A4) and `gravity_op` exists for planets. Falling off a strut or the deck edge is not modelled in the title book. I did not test a live fall. OPEN: build it as an op with RULE rows (house rule D92), taking the numbers from rmmc `rules.pdl` | code read |
| Menu layout | `menu_base` is a 13 by 8 placeholder room with six label cells in one row (MISSIONS, VEHICLES, CLONES, OPTIONS stub, TITLE, BACK TO BASE), not a designed menu. OPTIONS does nothing. OPEN | `rooms.pdl` |
| Weapons, cars | No weapon switching in the title book (the number-key hotbar is rmmc's). Car mount and dismount (Enter near a vehicle) is proven in the scratch harness (`title_drive`), NOT in the live window. OPEN | harness |
| Visible character | I could not see the controlled character clearly in the live view; the HUD position and ledger moved. OPEN | live photos |

## Rules for the next agent (short)
1. Before you write a key handler, read section A2: Esc never arrives, only GAMEKEY rows arrive, possession comes first.
2. Before you claim "it moves", press a REAL key (`board_ctl key`) at human pace and read the LEDGER position, not only a photo.
3. Measure the entity you think you control: after `n` I measured the wrong clone for ten minutes.
4. Every refusal gets a short message (about 20 characters a line); every banner says what to press next.
5. Lock each fix with a harness case that fails on the old source (mutation).
