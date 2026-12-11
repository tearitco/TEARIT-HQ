# Relay clicks on a +phone window: what works, what does not (findings, 2026-12-11)

**Read this first if you need to press a button on a phone (or any khtpm window) through the relay.** Written by Haiku 5.5 after a long, partly wrong investigation, so the wrong turns are listed too. Labels: VERIFIED = seen in a photo or a file today; NOT VERIFIED = a guess.

## 1. Quick answer
- A relay click reaches the renderer. VERIFIED: the phone's own HQ tab opened its dropdown from one press.
- The first press of a two-step item only FOCUSES it (the `[>]n` marker moves). The second press at the same spot ACTIVATES it. VERIFIED on the dropdown's "- cancel -" row: press 1 focused it, press 2 closed the menu.
- Presses on the app's own tabs and its item buttons did NOT trigger their actions. VERIFIED (photos and the page/ledger files did not change). Cause NOT VERIFIED (see section 4).
- So: do not assume a relay press runs an app button. Check the effect (the file or the photo) every time.

## 2. Exact method that worked
1. The renderer pid of the window: `ps -eo pid,args | grep khtpm_core_render | grep 'instances/2'` (for phone 2 it was 3987883 on 2026-12-11; pids change on relaunch).
2. The relay file: `44.xyz.01.00/#.desktop/entity_menu_history/<pid>.txt`. The renderer reads only this file (`poll_agent_history_impl`, `khtpm_core_render.c` ~15024; wrapper ~15259; main loop call ~24180). Append lines, never truncate.
3. A line is `MOUSE_EVENT: 1 <x> <y> 1` for the press and `MOUSE_EVENT: 1 <x> <y> 0` for the release. Untagged lines are the supported agent route. NEVER write the `real` tag (renderer-only, owner's physical clicks).
4. Coordinates are pixels inside the window's client area. The phone window on 2026-12-11 was X id `0x2000003`, 364x704 (find with `xwininfo -root -tree | grep 364x704`). Check the coordinates with a photo: `dump_frame_png_op <winid> out.png`, then open the PNG.
5. `relay_drive.+x <pid> tapid label:<text>` sends press/release pairs at the element's middle. Set `RELAY_DRIVE_NO_ESC=1` for phone work (no Esc, no stray keys).
6. Wait 3 to 5 s, then check the effect: a photo, the window's `ui.txt`, `last.txt`, or the ledger. A relay line in the file is NOT proof of anything.

## 3. Verified results (2026-12-11, phone 2, pid 3987883)
| Press | Result | Evidence |
|---|---|---|
| HQ tab at (50,47), one pair | dropdown opened (restart, quit, rotate, app picker, close, cancel) | photo `control-hq-menu.png` |
| HQ tab again (second pair, 2 s later) | menu stayed open | photo `control-hq-closed.png` |
| "- cancel -" row at (70,228), one press | row focused (`[>]25`), menu open | photo `control-cancel-focus.png` |
| same spot, second press | menu closed; focus marker left on a HIDDEN top-bar row (`[>]21`) | photo `control-cancel-activated.png` |
| app tab "Account" (50..170,119), two pairs 2 s apart | page did not change (still `pair`) | `fx/page.txt` |
| app item "Sell 10 EUR", tapid, several tries | focus marker moved (`>14`); no message, no ledger row | `last.txt`, ledger |
| app item "Ticket size 10 units", tapid | no change | `last.txt`, `fx/lot.txt` |
| empty blank area (180,600), press+release | no visible change (not a proof either way) | log has no line for it |

## 4. What is NOT settled (ideas, not facts)
- **Idea A: app tabs.** The phone's own HQ tab uses `onclick="ACTIVATE"`. The app tabs use `onclick="'<op>' 'verb' 'arg' '${ARG3}'"` (a command string). The renderer may only run `action=` strings on `<item>`, or only `ACTIVATE` on `<tab>`. Test: find where the renderer reads a tab's `onclick` (grep `onclick` in `khtpm_core_render.c`).
- **Idea B: app items.** Items use `action=` inside a `<scrolllist>`. The two-step activation needs focus to survive between the presses. Content rebuilds every 10 to 14 s (`ANCHOR cleared by content rebuild` in `kh_focus_debug.log`) clear that anchor. That is the same rebuild cadence as the hai blank (`13.agent-coms/HAIKU/RENDERER-BLANK-CENTRE-HANDOFF-2026-12-10.md`). Test: press the second click right after a rebuild line and compare; or find a window whose items fire.
- **Precedent that works:** `window/tests/hai-window-type.pdl` in the hai repo clicks the composer with `tapid composer` and types; README says it passed 16 of 16 on 2026-11-22. Compare how that window's element is declared (an input, not a button) with a phone `<item>`.
- **Earlier answer that matters:** `13.agent-coms/HAIKU/QUESTIONS-FOR-CLAUDE.md` (Claude's answers, 2026-12-10): the 4-field line is accepted; the first click focuses, the second activates; never fake `real`.
- **Dropdown note:** `13.agent-coms/2026-10-13/livedesk-dropdown-jump.txt` explains `click_focus_then_activate` and the 6000 relay offset.

## 5. Wrong turns (do not repeat)
- I thought an empty `SPANARM` log meant the press was ignored. It does not: an untagged press takes a branch that logs nothing (`popup_handle_click`, def ~16034).
- I thought the phone's `tapid` sent one press. Each `tapid` sends press/release pairs; check the relay file tail, it shows them.
- A relay test on a button that opens a dropdown is the cleanest positive control, but close the dropdown with its own cancel row, not with Esc.

## 6. Traps on the phone
- The phone's window title says `(ESC to quit)`. Do NOT press Esc on a phone window.
- The HQ dropdown has `restart phone` and `quit phone` as rows. A press on them is a real action. Only press `- cancel -`.
- After a menu closes, the focus marker can sit on a hidden row (here `[>]21`). Never follow it with Enter or a digit.
- The live fx ledger was written by the installed op, not by a click (one row: `TRADE|...|EURUSD|BUY|10|...`). Clicks have not proven any button on the phone yet.

## 7. Status and next step
- No house harness case clicks a phone button. Do not claim a phone click test passed until a photo and a file change show it.
- Next experiment (owner to OK any window relaunch first): pick one app item, press it once, wait 15 s, press it again immediately after a rebuild line; record which presses change a file. Then decide between Idea A and Idea B.

## 8. Update 2026-12-11 (later): what the HQ-IQ book says, and what the new tests show
**The book's rule (read these first):**
- `02-architecture/XHTPM-PARSER-REFERENCE.md` ~275 and ~351: a click on a `<tab>` runs its **`action=`**. `onclick=` is for the RETURN key (~336). Our fx tabs used `onclick=` (copied from PSR), so a click could never run them. FIXED in `projects/fx/screens/fx.xhtpm` (tabs now `action=`). PSR's screen has the same mistake and was NOT changed (not ours): `projects/psr/screens/psr.xhtpm`, `plus-phone/apps/psr/screens/psr.xhtpm`.
- `02-architecture/RELAY-DRIVE.md` ("What I learned about the relay"): the house is two-step click; `tap` does both presses; numbers and `press`/`tapid` by id are the robust route; click coordinates are window-relative.

**New verified facts (photos and files, 2026-12-11, phone pid 968609 after relaunch):**
- The HQ dropdown's "app picker" row, reached by a relayed `tap`, RAN its action: the phone switched to its app grid (photo `after-app-picker.png`). So relayed presses do run actions in the phone's own menu.
- The fx tab `action=` (after the fix) still did NOT switch the page on a relayed `tap` at (170,119). The action string resolves to the real file, and the same command run by hand works. So the tab fix was correct but is not the whole story.
- `ui.txt` is rewritten every 5 s by the fx module even when nothing changed (same size, mtime advances). The renderer's anchor clears are on the 10 to 14 s load ticks, so the 5 s rewrite is NOT yet proven to clear focus. It is still wasteful; the hai manager publishes only on change (`hai_manager.c`), which is the precedent to copy.

**Open (next person):** why a fx item or tab does not fire on a relayed `tap` while a dropdown row does. Candidates: (a) focus lost between the two presses (test: `tap` on an item right after a fresh `ANCHOR` line, and with a longer gap); (b) items inside `<scrolllist>` + `<repeat>` need a different activation; (c) the module's writes. Discriminator: the same `tap` on a static screen of another window that uses `<repeat>` items.

## 9. Update 2026-12-11 (latest): resolved for fx, cause still open
- The working pattern is the `sh -c 'exec ...'` wrapper in `projects/fx/screens/fx.xhtpm`, for all three tabs and the items. Method, why the direct form failed, and the commit are in `02-architecture/RELAY-DRIVE.md` (last section). Verified: a full click trade (Pairs tab, EUR/USD row, Sell 10 EUR) by relay, ledger row and replayed balances matched.
- A tap on a tab needs two presses (focus, then activate); a single press only focuses. One tab was missed at first (the wrapper had been applied only to Account and the items), which made the Pairs tab look dead.
- Cause of the direct-exec failure: still open. PSR's screen uses the direct form and is suspected broken (not tested).
