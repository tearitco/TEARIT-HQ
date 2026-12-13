# book-stack: Right arrow shows a new random verse (DESIGN, 2026-12-13)

**Owner request (2026-12-13):** on the `book-stack` entity (page `office`), when it shows a random verse, pressing the RIGHT arrow shows a NEW random verse while the verse has focus. Design first, covering the modes ("all", "rand", "tao", and the rest).
**Status:** DESIGN ONLY. Nothing built. Owner decisions are in section 7.
Labels: **OBS** = read or run today; **READ** = read in source; **PLAN** = proposal; **OPEN** = the owner decides.

## 1. What exists today (OBS, read today)
- The entity is `_.monads/_.book-stack/entities/book-stack/` (`meta.pdl`). Its menu METHODs are: `Rand`, `Rand Tao`, `Read`, `Dir`, `Inventory`, `Close`, `Cancel`.
- `Rand` runs `pieces/reader/event_pkg/pages/page_1/branches/bible_text/run.sh`. That script calls `bible_verses --short` on the Bible asset folder (resolved by `asset_root_op` from `data/asset_roots.pdl`) and shows the output with `khtpm_show_text`. The Bible folder is on a Windows path or a mounted share, so it is NOT verified here that `bible_verses` picks at random. OPEN: check the binary before the doc says "random".
- `Rand Tao` runs `branches/tao/run.sh`: it picks a random chapter number (`RANDOM`) from the Tao text, then shows it. This one is random by code (READ).
- `proverbs31` shows the verse for the day of the month (not random). It is listed in `data/sources.pdl` (menu rows: tao random, proverbs31 daily, bible_tts, bible_text).
- `khtpm_show_text` (`&.widgits/tile-picker/ops/khtpm_show_text.c`) writes `SHOW_TEXT_FILE:<file>` to the entity's `interact_relay.txt`. The entity process (`_.monads/_.livedesk-taskbar/ops/khtpm_entity.c`, around line 5725) opens a popup window for it.
- **The popup takes NO keyboard focus (READ, the key fact).** It is created with `CWOverrideRedirect`, takes no grab, and only a ButtonPress on the popup itself closes it. Keys never close it. This was deliberate: a 2026-08-24 report said that pressing a key while a popup was open closed it. So today a Right arrow would go to whatever window has X keyboard focus, not to the verse.

## 2. The goal, in plain words (SAID)
While the verse is on screen and "has focus", **Right** replaces it with another random verse from the same source. Modes:
- **rand** (Bible): a random verse each press.
- **tao**: a random chapter each press.
- **all**: a random pick across every source in the menu (Bible, Tao, and the day's Proverbs 31 verse as one of the pool). OPEN: is "all" a pool, or the name of the menu row?
- **proverbs31**: not random today. OPEN: does Right move to the next day's verse, or is this mode left out?

## 3. The focus problem (PLAN; the design choice)
The verse must receive the Right key, so it needs keyboard focus while it is shown. The options:

| Option | How | Cost | Risk |
|---|---|---|---|
| **A. Focus on click (recommended)** | The popup stays an overlay. A click ON the verse gives it X focus (`XSetInputFocus` on the popup window, as `khtpm_entity.c` already does for other windows at lines ~3930 and ~5251). Keys that arrive while it has focus are handled in its event loop: Right = next verse, Escape = close. Other keys still go to the window they were meant for. | Small: one click handler and one key branch in `khtpm_entity.c`. | The window manager (Mutter) may refuse focus for an override-redirect window. Must be tested live, not assumed. |
| B. Keyboard grab while shown | `XGrabKeyboard` like the menus | Medium | Display-wide exclusive grab. The 2026-08-06 fix exists because two entities grabbing at once lost focus. Also the 2026-08-24 complaint. NOT recommended. |
| C. Normal managed window | Make the verse a normal window (not override-redirect) so the window manager gives it focus | Medium: changes how it is placed and closed | The overlay placement and close rules would change for every popup, not only this one. |

**Recommendation: A**, tested live first. If Mutter refuses focus (option A fails the live test), fall back to C for this popup only, and say so in the doc.

## 4. The verse picker (PLAN; one authority per fact)
- A new op `verse_next_op` in **C** (house rule: no Python, no new .sh in the repo). It takes the mode (`rand`, `tao`, `all`) and prints one verse (English, plus Chinese for the Bible rows, as the current scripts do). Each source's picking rule is a row, not code: `SOURCE | mode | where it reads | pick rule`.
- The entity calls it on Right. The current `run.sh` scripts stay as they are for the menu (no change to what the menu does today).
- **No repeat:** the picker avoids showing the same verse twice in a row (remembers the last one in the entity's `history.txt`, which the entity already writes).
- Nothing is written to a ledger. The verse shown is a projection; the choice of mode is a preference (PREFERENCE kind in the state standard `02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`).

## 5. Tests that can fail (PLAN)
1. **Picker, no display:** `verse_next_op rand` run 200 times gives at least 150 distinct verses and never the same verse twice in a row. Negative control: a picker that always returns verse 1 fails.
2. **Tao mode:** every result is a chapter that exists in the Tao text (chapter number within the count).
3. **Focus, live (photographed):** click the verse, press Right, the text changes; press Escape, it closes. A photo before and after each step. Negative control: the same test on the current build, with no focus change, must show the Right key does NOT change the verse.
4. **Keys do not leak:** with the verse focused, the editor's own keys (for example `In` on the top bar) are not triggered by Right.

## 6. Steps (PLAN, each with its test)
1. Check that `bible_verses --short` is random (1 case, on the Bible folder if mounted; otherwise mark as not checked).
2. Write `verse_next_op` in C, with the picker test (5.1) and the Tao test (5.2).
3. Add the click-to-focus and Right/Escape branch in `khtpm_entity.c` (option A), with the live focus test (5.3).
4. Wire the `Rand` and `Rand Tao` methods to the picker. Keep the menu rows as they are.
5. Photograph the real `office` page: the book-stack entity, one verse, Right, a new verse.

## 7. Questions for the owner (reply "recommended" to take the defaults)
1. **Focus:** option A (click the verse to focus it, then Right) with option C as the fallback? (Recommended: A, then C.)
2. **"All" mode:** a pool of every source, or a name for the menu row? (Recommended: a pool.)
3. **Proverbs 31:** should Right go to the next day's verse, or should this mode be left out? (Recommended: leave it out for now; it is not random.)
4. **Left arrow:** show the previous verse, as well as Right? (Recommended: yes, so a stranger is not stuck going forward only.)
5. **Where the page is:** I could NOT find a folder named `office` in the repo (searched the book folders for `office`; only an unrelated tsots map has one). Which book and page is `office`? I need it for step 5.

## 8. Design-choice test (AGENTS)
One authority per fact: the verse rows and the source rules are data; the picker is one op; the entity only shows what the op returns. Modular: one picker shared by the menu and the arrow keys. Scalable: a new source is one row. Long term: the same focus rule can serve any popup that should take keys. House shapes: C op, data rows, a harness case for each rule, no new .sh, no Python. Cost and risk: the focus question (section 3) is the one that can fail on the real window, so it is tested live first.

## 9. Fences
- The Bible text is public domain per the existing sources file (`data/verses_proverbs31.pdl` says KJV and CUV are public domain). Do not add other translations without checking their licence.
- Nothing is shown with the owner's private data. No network call.

## 10. Status after the build (2026-12-13, same day)
**BUILT (tested headless):**
- `_.monads/_.book-stack/ops/verse_next_op.c` (C, zero warnings): `rand` (the Bible `bible_verses`, random by clock), `tao` (a random chapter, counted in C), `all`. Output is word-wrapped at 70 characters, never splitting a UTF-8 character. With a previous file it avoids repeating (waits one second between tries, because the Bible binary seeds from the clock). Test-only override: `BOOK_STACK_DIR`.
- `&.widgits/tile-picker/ops/khtpm_show_text.c`: optional next-command arguments. It writes `<pkg>/show_text_next.txt` for the popup, and removes it when a popup has none.
- `_.monads/_.livedesk-taskbar/ops/khtpm_entity.c`: a verse popup with a next command takes focus on a click (and does NOT close); Right runs the next command and shows the output; Escape closes. Popups without a next command behave exactly as before. Builds (through `build_core_render.sh`), installed 09:07.
- The repo copy of `meta.pdl`: the `Rand` and `Rand Tao` methods call the picker and pass it as the next command.
- Harness case `book_stack_verse` (`cases/book_stack_verse.pdl`): 14 of 14 pass, including negatives (unknown mode refused, missing output a usage error, missing package folder fails, a popup without a next command removes the old next file).

**NOT DONE:**
- **Live focus and Right on the real window: not tested.** Two blockers, both found today:
  1. The owner's book-stack window runs from its user copy (`xyzfs/users/.../pals/book-stack/meta.pdl`), which already differs from the repo copy on the `Rand` line. Its menu still runs the old scripts until that user copy is updated. That copy is live user data, so this was NOT hand-edited.
  2. A scratch copy of the entity, run with the new binary, is sent SIGTERM by the owner's live taskbar manager (`khtpm_taskbar_manager_main`, pid 1448272), which ends entities it does not know. A scratch test would have to fight the owner's taskbar state.
- Left arrow (previous verse): not built.
- The "office" page: still not located in the repo.
- `khtpm_entity` child processes: the picker is a short op run to completion from the entity, not registered in `proc_registry.pdl`. Check it against the registry rule before a live test.

## 11. Live result (2026-12-13, 09:25 to 09:28, owner's window)
- Owner's menu copy (`xyzfs/users/.../pals/book-stack/meta.pdl`): only the `Rand` row changed to call the picker (backup in `/home/no/tear-live-backups/2026-12-13-claude/book-stack-pal/`). `Rand Tao` is not in that older copy, so it was not added.
- Owner's book-stack window restarted with the new binary (old pid 1448317 ended by SIGTERM, new pid 1586772). Its saved position (2400,400) was kept.
- **Rand via the entity's own relay** (`RUN_METHOD:Rand`): a verse popup appeared (900x350).
- **Click on the verse** logged `VERSE_FOCUS`; **Right** logged `VERSE_NEXT` and showed a new verse each time. Four verses in a row (IDs 012904, 000666, 023508, 022946, 010888 across the presses): each differed from the one before.
- **Escape**: closed the popup in one run (`SHOW_TEXT_DISMISSED`); in later runs it did not reach the popup.
- Film (XO `32.Dec/dec-12/3.book-stack-verse-right-arrow-live-en-voice-ja-subs.mp4`, 37 s, EN voice, JA subtitles from real photos). The Japanese was written by me and is unchecked by a native reader.

**OPEN, found by the live test:**
1. **Focus does not stay on the popup reliably.** The first click after a re-open worked; later clicks logged `VERSE_FOCUS` but X reported no focused window, and Right and Escape then did nothing. Suspects, not proven: a keyboard grab left by the menu (`grab_keyboard=1` in the book-stack STATE), or the desktop's focus-follows-mouse. Next step: check the grab state when the popup opens, and call `XUngrabKeyboard` before `XSetInputFocus` if the menu grab is the cause.
2. Left arrow (previous verse): not built.
3. Harness case `book_stack_verse`: 14 of 14 pass; it does not cover the live focus.
4. The picker's `verse_now.txt` / `show_text_next_out.txt` files are rewritten on each press (bounded, one file each).

## 12. Focus follow-up (2026-12-13, 09:36 to 09:45, claude)
- **The keyboard grab was NOT the cause.** A probe in scratch (`kbprobe`, its own X connection; positive control: a grab held on purpose read "HELD", released read "free") read the root keyboard grab as **free** every time: before the popup, with the popup open, and after the click. The `grab_keyboard` STATE row is for the menu process; the verse popup takes no grab (`khtpm_entity.c` comment at the popup creation).
- **What the live runs showed:** X focus is achievable (a separate client's `XSetInputFocus` on the popup stuck). The entity's own focus call on click was accepted (`VERSE_FOCUS`) but X read back "no focus" once, in 1 of 5 clicks before the change; that failure did not come back in 8 later rounds (3 before, 5 after the change).
- **Change (`khtpm_entity.c`, `text_popup_take_focus`):** set focus, read it back with `XGetInputFocus`, retry up to 3 times. It logs `VERSE_FOCUS_RETRY n` when a retry worked and `VERSE_FOCUS_LOST` when it failed, so a recurrence leaves evidence. The retry has NOT fired in the runs so far: the fix is defensive, the cause of the one failure is still unknown.
- **Rounds, after the change** (book-stack entity, new build 09:38): 5 of 5 full cycles: click gave focus on the popup, two Right presses gave two new verses each (VERSE_NEXT), Escape closed it (SHOW_TEXT_DISMISSED). Keys are sent only after an X focus read shows the popup is focused.
- **Film:** XO `32.Dec/dec-12/4.book-stack-verse-focus-check-live-en-voice-ja-subs.mp4` (+ `.mp3`, 39.4 s, mean -23.7 dB). Film 3 (`3.book-stack-verse-right-arrow-live-en-voice-ja-subs.mp4`) is the earlier version; its frames are from before the change. The Japanese was written by me; no native reader has checked it.
- **Test-script traps found (scratch, not repo):** (1) `xwininfo` lists more than one window with the class name, so pick the popup by the window that has focus; (2) the popup is rebuilt after a Right press, so a window id read before the press is stale; (3) `grep -c` through this shell printed nothing once, so count with `awk`.
- **Owner's window:** the book-stack entity was stopped by its exact pid (1586772) to load the new build, found closed afterwards (its parent had exited), and restarted with `kh_spawn.sh` (owner 0, keep) as pid 1657079. It sits at its saved position.
- **Still open:** Left arrow (previous verse); the unknown cause of the one focus loss; the Japanese subtitles need a native check.
