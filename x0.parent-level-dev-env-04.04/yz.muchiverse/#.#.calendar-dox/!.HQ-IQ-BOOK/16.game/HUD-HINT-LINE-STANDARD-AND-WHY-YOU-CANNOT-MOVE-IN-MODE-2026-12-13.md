# The pink HUD hint line (a standard) and why the player does not move in "In" mode (2026-12-13)

**Owner question (2026-12-13):** in rpg-edit on page `rmmc-0001` with `In` on, I cannot move the player. Probably I am not pressing the right key. We should have a hint on top of the screen like HUD text, in pink, as a STANDARD we can reuse. Doc it, and fix the In issue or say how.
Labels: **OBS** = observed today; **READ** = read in source or docs; **BUILT** = written and judged by a harness case; **NOT DONE** = a gap.

## 1. Why the player does not move (OBS + READ)
- `In` mode means the ARROWS MOVE THE XELECTOR (the cyan cursor), not a character. A character only walks after you take control of it (**possess** it). READ: `16.game/RMMC-TUTORIAL-FIRST-PERSON-DRIVE-HANDOFF-AND-ROADMAP-2026-11-26.md` ("`]` takes control of the selected character (Asa, Ava, ...), `u` releases, arrows walk").
- OBS on the live desk, 2026-12-13: `rpg-edit-hq-pchq/pieces/xelector_01/state.txt` says `possessed_id=none`, `last_possessed_id=rig:asa`, the cursor at 207,32. So nobody was possessed: the arrows were moving the cursor, which looks like "nothing moves" when the camera does not follow it.
- OBS: `rpg_edit_hq.+x` (pid 1693981) and `rmmc_driver.+x` (pid 1694130) are running since 2026-12-09 16:05. The driver is what turns arrow keys into Asa's steps; it only does so while a character is possessed.

**How to move Asa (READ, not driven by me today):**
1. Be on page `rmmc-0001`, Play running (the driver is running, see above).
2. Press `]` once. The HUD line `poss` changes from `-` to `rig:asa`. (`]` TOGGLES: a second press releases.)
3. Arrows walk, space jumps, B mines, G places, digits 1 to 9 pick a hotbar slot, `y` first person, Home twice resets to spawn. `Esc` releases possession first and then leaves `In`.
4. If the HUD still says `poss -` after `]`: the cursor is not on Asa's cell or the page has no rig. Press `8` (cursor to the hero) and `]` again. If that fails, tell me the HUD line; do not press Reset.

## 2. The standard: THE HINT LINE (BUILT)
One line of plain words, drawn centred at the top of the board, PINK, that tells a stranger what to press NEXT.
- **File:** `<project root>/pieces/display/hint.txt` with `text=<the words>` and optionally `color=r,g,b` (default pink 255,105,180). Empty or missing `text=` draws nothing.
- **Reader:** the board engine `&.widgits/board-viewer/ops/bv_render_3d.c`, function `bv_draw_hud`, right after the white HUD lines. Switch: `OPT | hud_hint | 0` in the project's `pieces/system/hud.pdl` hides it (default on). It is clipped to the frame width.
- **Writer rule:** ONE writer per game (the game's driver), written only when the text changes (atomic: temp file then rename), cleared (`text=` empty) when the player has done the thing, and cleared when the driver exits. A hint is a PROJECTION of game state, never a fact of its own (no ghost data: the ledger and `possessed_id` decide, the hint just says it).
- **Style rules:** one sentence, under about 70 characters, imperative, names the KEY in plain words (`Press ] to take control of Asa`), no jargon, no secrets, no emoji (the HUD font is ASCII). Pink = "do this next". Reserve other colours for later: amber for a warning, green for done. Never show two hints at once; the most urgent wins, decided by the writer.
- **First user (BUILT):** `@.apps/rmmc/ops/rmmc_driver.c`, `hint_set()`: while the rig is not possessed it writes `Press ] to take control of Asa: then the arrows walk (Home twice resets)`; when `possessed_id` starts with `rig:` it clears it; on exit it clears it.
- **Judge (BUILT):** harness case `bv_hint` (11 checks): the REAL engine is built from source and a frame is rendered; pink pixels are counted in the top rows: none without a file, pixels with text, centred, a `color=` row changes the colour, `hud_hint 0` hides it, empty text draws nothing. NEGATIVE control: the engine built with `-DBV_NO_HINT` fails the pink check.
- **NOT DONE:** (a) seen on the owner's live window: an OPEN board keeps its old engine copy until a NEW session (relaunch of the editor, which moves the owner's window) and the driver must be restarted (Play), so the owner decides when; (b) other games (Teropoly, the title screen, +phone apps) do not write hints yet; (c) the first-person view may need the hint lower; not checked.
- **Rule for every new game:** when a game has a step a stranger can miss, its driver writes a hint. Add it to the game's acceptance list ("a stranger reads the pink line and knows the next key").

## 3. Related standard: ALWAYS a start screen (owner 2026-12-12, from the brainstorm)
"Always have a start screen so there is no excuse or confusion from a frozen game; this even confuses grok / opencode." A frozen-looking dev screen is a defect. The sprint doc `08-roadmap/SPRINT-MOTHER-BASE-HUB-TITLE-SCREEN-AND-FIELD-TRIP-TOWN-2026-12-12.md` makes `the_title_screen` the first book of that, and the hint line is its first aid: when a game is running but waiting for input, say what input.

## 4. Where things are
Engine: `&.widgits/board-viewer/ops/bv_render_3d.c` (search `THE HINT LINE`). Driver: `@.apps/rmmc/ops/rmmc_driver.c` (`hint_set`). Judge: `&.widgits/board-viewer/ops/bv_hint_test.c`, case `&.widgits/_shared-lib/harness/cases/bv_hint.pdl`.

## 5. RESULT OF THE LIVE TEST (2026-12-13, same day; the real cause is TWO causes)
Relaunched the editor (new engine) and restarted the driver (new driver), then drove it with the engine key file and the interact relay, photographing each step (`/tmp/.../scratchpad/in/*.png`, not kept in the repo).
1. **Cause 1 (fixed): not possessed.** Before: HUD `poss -` while the left panel said `YOU CONTROL ASA`. The banner trusted the SEAT row alone; the arrows were moving the cursor. After: the pink hint `Press ] to take control of asa: ...` shows at the top (seen live), `]` possessed Asa (`poss rig:asa`, the hint cleared), and the left panel now says `YOU CONTROL ASA` only while possessed, else `asa waits: press ] to take control` (`rmmc_driver.c`, `g_possessed`).
2. **Cause 2 (NOT fixed, needs the owner): the old game ledger no longer matches the world.** With Asa possessed, every arrow says `key <dir>: refused: cell is solid` and Home twice does not reset. Replaying the live ledger (`@.apps/rpg-edit-hq/state/games/rmmc/game/ledger.txt`, 3399 rows, written since 2026-11-25) with the current `vox_op` fails at the FIRST row (the spawn cell 142,6,100): `refused: cell is solid` then `ledger is not reproducible (hand-edited?)`. The world changed under it (trees became wood blocks 2026-12-09, coal and metal ores 2026-12-09/10, smelting). A FRESH empty ledger against the same world works: `spawn` then `walk e` moves Asa from 142,6,100 to 143,6,100 (RAN on a scratch ledger).
   **The way out:** archive the old ledger (backup to `/home/no/tear-live-backups/2026-12-13-claude/`, then move it aside) so a new game starts, losing Asa's old bag and 3399 turns of progress. I tried to do this and the permission layer refused it (it is the owner's game state), so it is NOT done. Decision for the owner.
   **Lesson (rule):** a ledger-authority game must detect a ledger that no longer replays and SAY so on screen (the pink hint: `Your saved game does not fit this world: start a new game`) instead of refusing every key with `cell is solid`. NOT built.

## 6. Fix applied and the tutorial film (2026-12-13, after the owner said yes to a new game)
- The old ledger was backed up (`/home/no/tear-live-backups/2026-12-13-claude/rmmc-0001-ledger.txt`, byte-verified) and moved aside as `ledger.txt.stale-2026-12-13` in `@.apps/rpg-edit-hq/state/games/rmmc/game/`. A fresh ledger has no actor, so keys said `unknown actor` until `rmmc_verb spawn` (GAME_ARG `142 100`) wrote the first MOVE row (NOT a built "new game": `newgame_op` still does not exist, D217). Then five right arrows moved Asa 142 to 147 (ledger rows and the HUD `pos 147,100,3`, photographed). The in-game lesson even showed `2/7 arrows 0 of 5` on the left.
- **Tutorial film:** XO `32.Dec/dec-12/1.in-mode-how-to-walk-en-voice-ja-subs.mp4`, 59.7 s, six real frames from the live editor, English voice (Kokoro on debil), Japanese subtitles. The Japanese was written by me and NOT checked by a native reader. Found on the way: the installed `video_op.+x` was from 2026-11-15, older than its own subtitle-column source (2026-12-11), so it read the Japanese aloud and drew boxes; rebuilt from source (the binary is untracked). Hint for the next film: check the film length against the narration first.
- NOT done: a real "new game" button or op; the hint for a ledger that does not replay; the walk test of Ava (the seat rows show her too); first-person camera follow after the walk (the camera stayed free).
