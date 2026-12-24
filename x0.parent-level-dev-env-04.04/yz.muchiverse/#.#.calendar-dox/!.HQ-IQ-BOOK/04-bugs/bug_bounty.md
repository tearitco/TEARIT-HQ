# 🎯 bug_bounty.md — hard-to-pin / recurring bugs, tracked until closed

---

## OPEN 2026-12-06 (owner report): the MIDDLE section of the network browser and of hai-cli sometimes disappears, "momentarily or long term", when the right sidebar is minimized. NOT REPRODUCED, NOT FIXED.
- **Reported by the owner (live, his windows). Applies to both windows.** The right sidebar is the Console panel (network browser) and the Agents panel (hai-cli); both are minimized by their `_` or the footer cell (decision D203: the closed side is gone and returns as a bottom-bar cell).
- **What I ran 2026-12-06 on the build of that day (renderer 05:45, network manager and op 05:5x, hai manager 05:17), every state checked by opening the dumped PNG or comparing frame sizes:**
  - network browser: right toggled closed and open four times, frames sampled every 0.7 s for 4 s after each toggle, and 12 frames in the first 0.5 s: identical size within each state, middle always present. Both sides closed: the middle fills the window and both restore cells are shown. A `reload:` request with the right side closed: frames stable. Relaunch with `right=0` saved: middle present.
  - hai-cli: all four combinations of Sessions and Agents open or closed: middle present each time. Relaunch with Agents closed saved: middle present.
  - A window resize with `xdotool windowsize` did not take, so large windows are UNTESTED (the owner's windows are probably larger than the default 784x504 and 779x403).
- **A false positive to avoid (cost me time):** hai-cli launched with a blank grey middle. The saved state was the Viz view (`state/ui.txt` `viz_on=1`, `chat_on=0`), switched on by my own keypresses sent to the wrong pid, and an empty Viz view is blank. Always read `state/ui.txt` (`chat_on`, `viz_on`, `bank_on`) before calling a blank middle a layout bug.
- **Also ruled out by reading the code:** both managers write `ui.txt` atomically (temp file then `rename`), so a half-written read is not the cause; changing `.hai-right` from a fixed `width: 190px` to `flex-grow` changed nothing (reverted).
- **Hypotheses still open (none confirmed):** (1) a window that was opened BEFORE the restructure keeps the old manager binary while the markup reloads live, so the variables and the markup disagree: relaunch the window after an update; (2) the flex row recomputes widths one frame late when a `show=` panel flips, and a larger window or a loaded page makes the gap visible; (3) content-driven width (`.nb-body { max-width: 720px }`) with both side columns gone.
- **To catch it:** the moment it happens, do not touch the window: run `dump_frame_png_op <window id> out.png` twice 1 s apart, copy the window's `state/ui.txt` (hai) or `#.desktop/network-browser-hq_ui.txt` (network), and the preference file (`#.desktop/network_browser_sides.txt`, hai `state/` prefs); note the window size (`xwininfo -id`) and the time. A harness case is not written (the check would be a frame-size or a pixel check on the middle region while toggling): do it with a second pass once there is a repro.
- Standard that applies: `DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` D203 and `16.game`-adjacent reference `02-architecture/LYFEDESK-ENTITIES-INPUT-MENUS-BOTTOM-BAR-REFERENCE-2026-11-16.md` section 8.

## ✅ CLOSED 2026-09-23: Co-lab-h-ai cuts off long messages so the human cannot read them

**Reported:** live, while approving agent posts in session `1790154594`. Long `@kilo`/`@sonnet` lines were queued/posted and the window showed a cut-off sentence, always around the same length regardless of message content.

**Real root cause: co-lab-hai is a default/popup-mode window, and that mode never calls `render_tree()`/`draw_elem()` directly against the live Elem tree.** It serializes the tree to a text frame file (`kh_serialize_frame_elem()`/`kh_serialize_frame_subtree()`) and repaints ENTIRELY from that file (`kh_paint_frame_line()`, `khtpm_core_render.c`), rebuilding a fresh temporary `Elem` per line. This is `HOUSE_CODE_PITFALLS.md` #12's exact shape ("TWO draw paths exist, not one") - db-hq/events-hq mode uses the direct path, everything else (co-lab-hai/chat-hai/open-hai/entity-menu popups) uses this frame-file round trip.

Two independent, hardcoded 256-byte buffers lived in that round trip, both unrelated to `Elem.label`'s own size:
- `kh_serialize_frame_elem()`'s `label_esc[256*2]` (write side, escaping `e->label` into the frame file)
- `kh_paint_frame_line()`'s `label_unesc[256]` (read side, unescaping the frame-file field back into the fresh `tmp.label` that actually gets drawn)

Both bumped to `2048`/`2048*2` to match `Elem.label`. **Live-verified fixed** - a 649-char real message now renders complete, wrapped correctly, no truncation, no ellipsis, clean row spacing.

**4 earlier fixes tonight, all in `khtpm_draw_core.c`, were real bugs worth keeping but were NOT this bug** (they operate on the direct `render_tree()`/`draw_elem()` path db-hq/events-hq mode uses - irrelevant to co-lab-hai's actual repaint path, which is why none of them changed anything when tested):
1. `khtpm_render_core.c`'s `Elem.label` `256`→`2048` (matches the manager's own real per-line cap; still worth having for the direct-draw-path windows).
2. `khtpm_draw_core.c`'s draw-time wrap `avail_w` didn't match `scroll_row_span()`'s layout-time `avail_w` (missing one side's padding) - fixed, matched.
3. `khtpm_draw_core.c`'s `label_decoded[600]` → `2048`.
4. `khtpm_draw_core.c`'s `scroll_row_span()` row height math used a stale `line_h` instead of the current font's line height - fixed, now reads `elem->font_h` per row.

**Follow-up live check (same session, after the frame-file fix):** the co-lab-hai window was reopened and a 649-char message posted - renders complete, wrapped correctly, no truncation. Owner confirmed fixed.

---

## Found 2026-10-17 while building the mcl-hq / cdda-hq slices (sonnet). Status per item.

1. **FIXED 2026-10-17 - mcl-hq blocks were missing from the glyph view and not raised in 3D; cdda-hq's zed is missing from both.** Seen on a scratch board (screenshots `XO/games-screens/mcl_board_*.png`): the 2D tile view (key `0`) shows mined and placed blocks, the glyph view (backtick) shows only `T` and the pet letters, the 3D view shows the Overworld floor painted flat (and is dark at dusk), so a block is not distinguishable. Cause: `export3d` in `mcl_hq.c` / `cdda_hq.c` never looks at the block table or `state/zed.txt` (0 mentions in the function); interior rooms get nothing at all. Fix plan: blocks as 1-high `f` cells with their texture slot plus an `ascii_legend.txt` row, the zed as one entity row in the room's `events.txt`; re-export when `blocks_changed.txt` / the zed moves. Not done yet. **Fix (2026-10-17):** mcl-hq `export3d` now writes blocks as `B` cells (2 high, texture painted from the 2D picture) with an `ascii_legend.txt` row, and the daemon re-exports when the block table changes; cdda-hq writes the zed as an entity row (letter z) in its room's `events.txt`. Tested: `XO/test_export_blocks.sh` (map.txt B cells 14 -> 13 after a mine, wall slot in cells.txt, legend, a non-block cell is never B) and `XO/test_export_zed.sh` (row in the zed's room only, moves with the zed), plus the daemon path with a stand-in board window (it re-exported by itself after a mine, and stayed quiet while idle). On a scratch mcl-hq board: glyph view shows B (`games-screens/mcl_export_glyph.png`), 3D shows raised boxes (`mcl_export_3d_b.png`, dark because it was night). Not seen on screen: the zed in the glyph/3D views, and the interior rooms' blocks (none exist in the shipped rooms).
2. **FIXED 2026-10-17 - the View row in the standalone windows does nothing visible.** `view` flips a flag and says "the picture is still 2D"; 3D and glyph exist only in the board windows. A player will read it as broken. Either hide the row in the standalone window or point it at the board. **Fix (2026-10-17):** the dead `View: 2D / 3D / glyph` row is removed from the Menu of all eight standalone game windows (the verb stays; the board windows own the other views).
3. **WORKED AROUND - a top-bar dropdown clips at about ten rows.** The mcl-hq Menu had twelve rows; Craft/Bag/Help were hidden behind a scroll bar that is easy to miss (screenshot `mcl_blocks_3.png`). The new rows got their own Blocks / Craft tab. The generic dropdown has no "more below" hint.
4. **RESOLVED (bounded) 2026-10-17 - a game daemon leaves an `lc_clock` process behind.** Scratch copies of cdda-hq / mcl-hq each left an `lc_clock` running after the game daemon and window were killed (found two with cwd in my scratch folder, killed by pid). `clock_stop()` only pauses the clock. A live game probably does the same after the window closes (one per game, harmless but never exits). Next step: check whether `lc_clock` exits by itself when its clock root disappears. **Checked (2026-10-17, `XO/test_clockstop.sh`, cdda-hq and df-hq):** a normal stop (SIGTERM, the window closing) already runs `clock_stop()` and leaves no `lc_clock`; after a `kill -9` of the daemon exactly one `lc_clock` stays per game folder and the next daemon start reuses it (still one), the next normal stop removes it. So it does not accumulate. The earlier strays were from my own test runs killing everything at once.
5. **FIXED 2026-10-17 - launching one game window killed any window whose command line merely contained `<name>.xhtpm`.** The eight game `button.sh` (cdda-hq, civ-rpgce, dsr-rpg, df-hq, rpg-pet, mcl-hq, tcg-rpgce, gta-hq) matched `index($0,"mcl-hq.xhtpm")`, so a scratch copy (`mcl-hq-test/mcl-hq.xhtpm`) would have closed the live window, and the reverse. Now it matches the script's own full `$XHTPM` path. Tested: a synthetic ps listing (old pattern selected both windows, new selects only its own), and a real relaunch of mcl-hq (its old window gone, the df-hq board untouched). Not changed: `tpmos-hq/button.sh` (different form, same idea).
6. **OPEN - `pchq_board_projector` writes into the current directory when `KHTPM_PKG` is unset.** `pkg` defaults to `"."`, so a hand launch created `<house>/state/ui.txt` (removed). It should refuse instead of defaulting. The same hand launch found no board session because the module runner's setup is missing, which looks like a black board.
7. **FIXED 2026-10-17 - the S1 ledger scan read the whole file and refused over 32 MB.** Compaction now keeps long games safe: `ge_compact` in `_shared-lib/game_events.c` folds the ledger into a checkpoint block (`CKPT/CKINV/CKG/CKEND` rows holding the replayed tables, game tables through `GE_CKSAVE_HOOK`/`GE_CKLOAD_HOOK` in cdda-hq and mcl-hq) and moves the old file to `state/events.archive.<n>.txt` (hard link, then atomic rename of a tmp file, so a crash leaves the old or the new ledger); it runs after a successful resolve once `events.txt` reaches the tune value `ledger_compact_kb` (default 4096 = 4 MB), never on a replay-only scan, and the `compact` verb of df-hq, cdda-hq and mcl-hq forces it; the write-only `STEP/DOOR/DAY` history rows go to the archive, EVRES/REJECT offsets are rewritten for the few rows that survive in the tail; the hard cap is now 256 MB and a refusal is written to the note line with the reason. Proof: `XO/test_ledger_compact.sh` (tables byte-identical before/after, a 42 MB ledger loads and compacts, 20 kill -9 rounds plus three crash points, negative controls); scheme, crash analysis and restore in `16.game/S1-EVENT-LEDGER.md` "Compaction and archives". rpg-pet is still not S1-enabled (not tested there); a ledger of its size is under the new cap.
8. **OPEN, UNEXPLAINED - the machine hard-freezes.** 2026-10-15 (twice), 2026-10-16 about 20:09 and 2026-10-17 about 00:40: the journal simply stops (last lines 00:39:55, no panic, no OOM message), load was about 1 each time. Nothing in the code I touched explains it. Worth a hardware / thermal / disk check (the disk is 90% full).
9. **INFO - `bv_gpu_raymarch.c` carries an uncommitted edit that is not mine** (shader loop 320 to 96 plus a fog break; grok says it is not theirs either). A rebuilt `bv_render_3d` links it.
10. **INFO - every engine session runs its own copy of the board binaries** (`pieces/sessions/<id>/ops/+x/`), so a rebuilt `bv_render_3d` or `bv_menu_input` only reaches a new session; easy to test the old binary by mistake.
11. **FIXED 2026-10-17 - the chat overlay text was hard to read.** Grey text on the light panel (screenshot `XO/games-screens/cdda_log_0.png`); it now carries the event log, so it matters. It is the existing `hb-quiet` style, not new. It shows six lines only and is off by default in the standalone windows (Menu > Chat show / hide). **Fix (2026-10-17):** `.rp-chat` now draws white on its own dark strip (#262626), ten lines instead of six, and the chat is on by default in cdda-hq and mcl-hq (see commit "Help tab and a readable chat"). Seen on a scratch cdda-hq window (`games-screens/help_cdda_6.png`).

---

## Found 2026-10-20 (owner report): palette tile switch lags; a user may click again. Status per item.

Doc with all numbers, proof and limits: `03-pitfalls/palette-tile-load-lag.md`.

1. **FIXED (sprite decode) 2026-10-20 - switching palette tiles froze the window while every visible tile's `sprite.csv` (text, about 1,000 lines each) was parsed in the paint.** Measured: the first paint of the cdda page took 268-269 ms with the old behaviour, 63-64 ms with the new disk cache warm, and 124 ms on a first-ever view with progressive load (about 324 visible tiles; screenshots byte-identical in every case). Fix: `_shared-lib/sprite_cache.c` (decoded RGBA cache in `~/.cache/lyfedesk-sprites`, validated against the csv, safe to delete) plus a per-paint decode budget for palette grid tiles (`LYFEDESK_SPRITE_BUDGET_MS`, default 60) with a repaint owed for the rest. 7,070 / 7,070 real sprites identical to the csv decode; 20 unit checks with negative controls and mutants; failure paths (unwritable cache, `HOME` unset, torn or garbage cache file) all fall back to the old decode. Not tested: dock/taskbar callers beyond code review, a rapid double click on a live window, heavy CPU load.
2. **OPEN - every khtpm window waits `select(150 ms)` before a requested repaint** (`hq_run_event_loop`), plus the 30 ms `house_wait_us` floor: a repaint that is not a direct `redraw()` call is about 0.18 s late. Seen as the 0.23-0.28 s spacing between the repaints of a new palette window (strace shows the repeated 0.150 s `pselect6`). Changed only for the one case it blocked (an owed progressive-load slice). A blanket "dirty means no wait" is NOT safe: windows that re-dirty every tick (hover fills, `hq_request_redraw()` in the tick) would repaint at the 33 Hz floor. Needs a CPU-safe design (marker-driven wake) and the owner's go-ahead.
3. **OPEN (unmeasured) - a rapid second click on a palette tab or tile may double-apply.** The actions (`set-cdda-mod`, `arm-cdda`) are one `palettes_menu.sh` process per click. Not reproduced either way. If real: latest-wins on the manager side with the marker file as the ack (technique list in the doc, section 1).
4. **OPEN (limit) - sprite-grid-row / sprite-flow layouts keep parked (hidden) tiles at full size, so `draw_elem` would decode them too.** The palettes use the swatch grid, which zeroes hidden tiles, so they are not affected; other windows using those layouts may be.
5. **INFO - `KH_REDRAW_TRACE=1` now prints a `[REDRAW-COST]` line per paint** (total ms, tile decode ms and count, blit ms and count, deferred). Use it before guessing at paint lag; no `perf` here (`perf_event_paranoid` forbids it without root), `strace -f -tt -T` works on a child.

---

## OPEN 2026-10-15: rename livedesk -> LyfeDesk (trademark; owner decision, written "LyfeDesk")

**Why:** "livedesk" may conflict with an existing trademark one day; do it now. Not legal advice: "LyfeDesk" is a near spelling, so a trademark search on the new name is still the owner's to do.

**Measured size (tracked files, 2026-10-15):** 772 files mention it, 7,230 times (286 files in the BOOK, 305 .md, 155 .sh, 88 .c, 44 .pdl); 162 tracked paths contain it (102 under `_.monads/_.livedesk-taskbar/`); the path `_.livedesk-taskbar` alone appears 1,024 times; 177 files under `xyzfs/users` mention it (those live on the local `user/*` data branches); 136 untracked/ignored files carry it in their name (build logs, `livedesk_index.txt`, runtime files).

**Layer 1: what a user sees. DONE 2026-10-15 (superficial, per the owner):**
- **Owner follow-up, same day: the shortcut's displayed name is `HQ:<user of the last login>`** (`HQ:guest` when logged out), not "LyfeDesk", and it follows the user: `$.crypts/lyfedesk-shortcut-refresh.sh` rewrites `Name=` in place (same inode, so "Allow Launching" survives; only a launcher whose `Exec` points into this house; the id is reduced to letters, digits and `. _ -`). It runs after every login and logout (`userpal_login.c`, `userpal_logout.c`), on every start (`livedesk-icon-refresh.sh`) and from `button.sh install-app`. Tested in scratch (script: 7 cases; real login and logout ops against the previous ops as control: previous ops leave the name stale, new ones update it); the real shortcut now reads `HQ:jb`. A login done by a process that never runs those two ops (for example a hand-edited `current_login.txt`) is only picked up at the next start. Installed files: the desktop launcher and app-grid entry (`~/Desktop/LyfeDesk.desktop`, `~/.local/share/applications/lyfedesk.desktop`, icon `lyfedesk.png`); the old three files were removed by `button.sh install-app` (it now migrates them itself) and backed up in `XO/lyfedesk-rename/backup/`. The generated `Exec` line is byte-identical to the old working one; the launcher was NOT launched (that would restart the desktop). The icon art has no text, so no new art was needed.
- Source strings: splash ("Loading / Building LyfeDesk...", "BUILD FAILED - LyfeDesk not started", window title), `crypt_autostart` messages, installer/mac/ps1 banners, the eight game apps' "no LyfeDesk clock binary" message. Same length as before (8 characters), so the splash's fixed-length draw calls are unchanged. **Source only: the splash and `crypt_autostart` binaries are rebuilt on the next normal build, and a running window keeps the old text until relaunch.**
- Docs prose: glossary (with the "formerly livedesk" explanation), WHAT-IS-THIS-HOUSE, the compact guide, `#.desktop/README.txt`, the Windows port doc title; a naming rule in `AGENTS.md`.

**Layer 2: remaining docs. TODO.** The 168 design docs under `08-roadmap` and the other BOOK folders are mostly real paths and identifiers (a scripted replace would make them wrong); they should change together with layer 3. Dated hand-offs, incident notes and the archive stay as history. A glossary line already explains the old name.

**Layer 3: the deep rename. TODO, not started, needs a scratch worktree and a backup first.** Rename map: directories `_.livedesk-taskbar`, `&.widgits/livedesk-clock`, `#.livedesk`; files `livedesk_*.pdl/txt/pid`, `livedesk-*.sh/c/py/png`, `win-start-livedesk.ps1`, `mac-start-livedesk.command`; the `livedesk:` command prefix (hundreds of pdl rows and C `strncmp`s); constants `KTB_LIVEDESK_*`; WM_CLASS `MuchiverseLivedesk` (Mutter/Hyprland window rules match it: change in step with those rules, and the Windows/Mac ports); runtime file names the renderers poll; per-user data paths on the `user/*` branches (verified backup + file count first, per AGENTS.md); old checkout `NNEST-11.17` paths in the owner's live data (they already point there). Rules: all agents share this checkout, so one agent does it in one window of time; rebuild every binary; run the harnesses and cases before and after; the running taskbar must be relaunched by the owner.

**To close:** layer 3 done and verified with a fresh build and run (taskbar up, a menu opens, an entity spawns), `git grep -i livedesk` limited to the glossary, history and this entry.

---

## FIXED 2026-10-13 (owner-confirmed live): livedesk top-bar dropdown - click snapped the highlight to row 1, and the search row did not take input

**Reported by the owner (via grok's note `13.agent-coms/2026-10-13/livedesk-dropdown-jump.txt`):** in a long top-bar menu, clicking a lower row or the search row lands the highlight there, then it snaps to the first row. After the first fix the owner confirmed the jump is gone, but the search row still did not show the `^` armed state and took no typing.

**Causes (code reading + owner's live confirmation of the first):**
1. `dock_poll_strip_state` applied the manager's cursor (always a header cell or a bottom-tab index, never a dropdown row) to `g_focus_nav` on the next strip republish; the dropdown clamp in `assign_nav_and_layout` then sent focus to `g_dock_drop_lo`. Fix (`fb52d16b3`): while focus is already inside the open menu, a manager cursor outside the menu's rows is ignored. The 6000 relay and the poll stay (skipping either killed arrow and number nav; grok reverted that as `ffdbca1fd`).
2. The search row (`dd-search`, a synthetic `cli_io`) went through the click_two_step path: the first click only moved the highlight and relayed 6000+n, and `activate_focused()` (which arms a cli_io) never ran. Fix: `click_focus_then_activate` treats `dd-search` as a one-click target.
3. Typing disarmed the field after every key: the dock rebuilds its tree on each republish, and the restore step looked the armed field up by id in the new tree; `dd-search` is the static `g_dd_search_elem`, outside the tree, so the log said `REPARSE key=dd-search NOT_FOUND - ungrabbed`. Fix: the restore re-arms it by identity.
4. A filter like "ch" left a blank menu: rows the search hid still took a `stack_counts` slot, so the visible matches were placed at their old list positions below the shrunken menu. Fix: visible rows stack by `open_idx`.

**Confirmed by the owner live (2026-10-13):** click-jump gone, search row arms on one click, typing stays armed and filters.

---

## OPEN 2026-10-11: rpg-pet board flashes to 3D (and a day sky at night) for about a second, at random

**Reported by the owner, more than once:** "even in 2D it will flash to 3D every once and a while for a second", "during a room change even at night it will flash day (in 3D mode?)", and again while piloting Fang through a door ("randomly saw the random 3D flash"). Owner's call: mark it as a bug bounty, "it's more of a nuance". Flicker cannot be seen in a screenshot or a poll of `bv_state.txt` once it has passed, so it stays OPEN until the mechanism is confirmed.

**Seen once by measurement (not explained):** during testing the board came up with `render_mode=1` (3D) in `pieces/system/bv_state.txt` after a sequence of INT on/off toggles, one arrow in the engine relay and a `126` wake; key `0` (via the relay) put it back to 2D. Nothing in `rpg_pet.c` writes `render_mode`.

**Ruled out / checked:** the world-clock epoch is not the cause of the day flash on a room change; the daemon's own state writes are atomic (temp file + rename).

**Leads, none confirmed:**
1. The engine's `write_kv` (`&.widgits/board-viewer/ops/bv_menu_input.c`) truncates `bv_state.txt` in place, no lock. A reader that catches it empty gets defaults, and `default_render_mode()` is 3D. `bv_dispatch.c` and `bv_render_3d.c` read `render_mode` per frame, so one empty read = one 3D frame. (`pc_clock_daemon.c` already fixed the same pattern with `flock`.)
2. Keys that write `render_mode=1`: POV keys (`1`-`4` remap), key `7`, Tab -> 2. A forwarded digit while the window is in Interact mode would flip it and stay until `0`.
3. A room change rewrites the exported maker map (`follow_pchq`), and the 3D loader re-reads it (`maker_load`, `para_ver` parallax re-upload): a frame drawn before the new sky/map is loaded.

**To close:** capture the frame sequence at a door crossing (`dump_frame_png_op` in a loop, or log `render_mode` reads in `bv_dispatch.c` with a timestamp) and show which read produced the 3D frame; then fix and have the owner confirm it is gone.

---

## FIXED 2026-10-10 (verified in scratch): WSR `market_settle` cannot rebuild the shareholder registry (wrong relative op path)

**Fix:** `ops/market_settle.c` now runs `./ops/+x/shareholder_registry.+x` from the project root. Verified: rebuild registry, quote (58 participants, 30 orders), settle (16 fills) and the registry was rebuilt after settle (18 holder rows), no warning. Also done: the 62 entity pieces are bundled in `WSR_PAL-PREFERED/projects/wsr-pal/pieces_template` and `ensure_entities.sh` seeds from them (idempotent). Note: the day order must run `shareholder_registry rebuild` BEFORE `market_quote` (quote reads shareholders.txt).

**Found by running it** in a scratch copy of `WSR_PAL-PREFERED` (`PRISC_PROJECT_ROOT=<scratch>`, `market_quote` then `market_settle`): `sh: 1: ./+x/shareholder_registry.+x: not found` then "WARNING - could not rebuild the shareholder registry; dividends will use a stale index". The settle itself worked (17 fills). **Cause (read, not fixed):** the op shells out to `./+x/...` relative to the current directory instead of `<root>/ops/+x/`. **Related, same pass:** `player_trade` is hard-wired to `pieces/player_you/`; the preferred tree has no entity data (`ensure_entities.sh` makes 0 pieces); `bond` issuance has no holder. Details: `44.xyz.01.00/@.apps/pet-trainer/WSR-ECONOMY-AND-PETS-EXPLORATION.md` section 5.

---

## OPEN 2026-10-10: pet window CPU up and occasional flicker (three causes found, none live-confirmed fixed)

**Reported by the owner:** "cpu is up and sometimes pet screen flickers." Flicker cannot be seen in a screenshot, so this stays OPEN until the owner says it is gone.

**Causes found (measured):**
1. **A runaway `chain_miner`** (my own scratch test, `chain_miner <wallet> --blocks 2` after `chain_create_wallet` printed "Could not create wallet directory") sat at ~98% CPU for ~3 minutes until killed. **Separate bug in the chain op, root cause not investigated:** a miner for a wallet that does not exist (and a project root that does not exist) should exit, not spin. Repro: `PRISC_PROJECT_ROOT=<nonexistent> chain_miner.+x nosuchwallet --blocks 2`.
   **Update 2026-10-10:** the compiled `041.pal-chain/ops/+x/*.+x` are from 2026-10-05, the sources from 2026-10-07. The stale `chain_miner.+x` ignores `--blocks N` (mines until killed) and ignores `chain.pdl` (difficulty 5 instead of the chain's setting). So the spin above was seen on a STALE binary; re-check on a rebuilt one before filing it as a source bug. The Q003 build gate does not cover the chain folder, which is why nothing noticed.
2. **Process storm in the pet scripts.** One `pet_event.sh status` launched 139 processes (`sed`/`head` per variable read); the manager ran it every second plus an `ai_step` every 3 s. On a box at load average 10 a status took 2.5 s, so the manager fell behind its own loop (stutter, CPU). Fix: `getv`/`getw`/`inv_count`/`pinv_count` use shell built-ins (139 -> 86 launches, 0.16 s), status poll 1 s -> 2.5 s.
3. **Non-atomic frame write (likely the flicker).** `pet_scene` wrote `scene.raw` with a truncating `fopen("wb")`; the renderer could read the file empty or half-written. The frame is now 660x430 (1.1 MB), which widened the window. Fix: write `scene.raw.tmp<pid>` then `rename()`.

**Still true:** each pet harness re-run passes (skills 10, ai 9, econ 19, town 16, teachme 30, explore 15, phones 11, build 15). Measured CPU of the renderer on a quiet box stays ~15% running, ~16% stopped; the 60-90% readings coincided with a browser at 160%.

**To close:** owner runs the pet window for a while (started, with chat open) and reports no flicker; `top` shows the pet renderer under ~20%.

**Update 2026-10-10 (flicker root cause found by measurement):** the atomic scene write was NOT the visible flicker. Capturing the live window (`xwd`, 300 frames, then 2 minutes watched) showed idle frames are stable (only pet animation, an NPC and star twinkle), but the **X window width swung 892/904/908/916 px every few seconds**. `khtpm_core_render.c` (tab row, `s_tabbar_hw`) sized the window from the tab label widths and the game-clock tab (`D19 05:19`) changes width as it ticks, so the window resized and repainted constantly. Fix: latch the widest width the row has needed (grow only). After relaunch: 2 size changes in 100 s, then stable. Owner confirms much less screen movement, "maybe a very vague flicker" left, and said move on. **Status: mostly fixed, residual vague flicker not chased.** Candidate for a residual: the same shared layout computes other widths from live text, and each redraw does an `XGetImage`+`XPutImage` round trip of the whole 2 MB window.

---

## OPEN 2026-10-09: 3D board ray walk scaled with the whole page and pegged the CPU

**Not live-verified.** The guard is compiled into `bv_render_3d.+x` and installed. Nobody has launched it since. Do not close this by running the daemon.

**What happened:** a Doom page at 256 cells, canvas 2101×948. `frame_max_steps` was `board_w + board_h + z_count + 32`, so every pixel walked the map. Fog ends at 48, so the far steps were invisible. The daemon's only wait was the 30ms `house_wait_us` floor, so a slow frame was followed at once. The machine rebooted. Afterward the renderer was gone. Pitfall 26.

**Guard in the source, not yet proven on the box:**
- CPU walk: `min(fog_end + 8, 96)` in `bv_render_3d.c`.
- GPU walk: stop once `tcur` passes `u_fog_end`, hard cap 96 (was 320) in `bv_gpu_raymarch.c`.
- After a frame slower than 30ms, `house_wait_us` for that frame's own duration, then the floor.

**Profile before the next launch:** `sh &.widgits/board-viewer/ops/bv_cost_before_run.sh`. It only reads source and the last receipt. A safe report is fog steps ≤ 96 and the printed ray-steps well under the old `board_w + board_h` product. `proc-mon` is the check after a process exists, not before.

---

## ✅ CLOSED 2026-09-30 (grok handoff, HANDOFF STEP 1 ONLY, real regression caught and fixed same session): taskbar's HQ-window discovery opendir/readdir'd 2616 entries every reload

**Reported (as data, not live user report):** `/home/no/Desktop/github/xer/cpu_loop_analysis.txt`, a CPU-throttling investigation shared across agents this session. Live measurement: `ktb_merge_hq_windows()` (khtpm_taskbar_manager.c) scanned all of `#.desktop` (2616 entries live) every reload just to find the one `livedesk_hq_windows_<pid>.txt` line that actually changed - a real, confirmed ~18-19% CPU contributor on the board window's renderer PID, on top of a taskbar manager already correctly gated to a 250ms-1s reload cadence.

**Fix (grok's own precise handoff, implemented by Claude):** same house-standard marker-file convention as `strip_frame_changed.txt`/`hq_ui_pdl_changed.txt`. `khtpm_core_render.c`'s `kh_hq_reg_bump_marker()`/`kh_hq_reg_mark_removed()` append one line (`"<pid> add|update|remove"`) to `#.desktop/hq_windows_changed.txt` only when a window's own registry line text actually changes - wired into the redraw-tick write, the separate MINIMIZE write site, and `cleanup_hq_window_registry()`'s exit-time unlink. `ktb_merge_hq_windows()` now stats the marker first: unchanged size returns a cached list (no scan at all); a grown marker reads only the new lines and touches only the named pids' own files; missing/first-seen still does one full scan to seed the cache.

**Real regression caught live, same session, fixed before commit:** a SIGKILL'd (uncleanly killed) window never runs the `atexit` cleanup that appends a "remove" line - the marker legitimately never changes, but the pid is dead. The OLD code's full-scan path re-verified every entry's liveness (`ktb_pid_is_hq_renderer()`) on every single reload, self-healing a stale entry for free; the new fast path skipped that liveness check entirely. **Direct live report, caught in the act:** "it killed board, but its still on bottom tb, clicking it should re open it if its on bottom tb. why doesn't it... this happened before 2 and i thought it weird" - a `run_khtpm_strip.sh new` restart had killed the real pc-hq window, and its taskbar cell survived indefinitely, clicking it silently raising a dead X window id. This is very likely the same "weird" recurrence the user had already half-noticed before this session, now root-caused. Fixed: the SAME liveness check now also runs over the small cached list (≤32 entries, never the 2616-entry directory) on both the unchanged- and grown-marker paths - keeps the whole perf win, restores the self-healing.

**Live-verified, both halves:** marker size stable across 5s of genuine idle (no phantom bumps); manager CPU ~3.5%→~1.1%, strip renderer ~18-19%→~1-3%; deliberately `kill -9`'d the real pc-hq window, confirmed its registry file survived (no remove line ever written, matching the bug's own mechanism), confirmed its cell dropped out of the published `strip_ui.txt` (`n_hqwins`) within one reload cycle instead of surviving forever.

**Not in this pass** (explicitly out of scope per grok's own handoff note): `entities_changed.txt` for entity discovery, `load_tabs` self-heal, `house_wait.h`/the 30ms board wait, inotify, caching `/proc`, a shutdown relay, or tying the manager's process group to the renderer. Real, separate, listed follow-ups if CPU is still an issue after this lands.

---

## OPEN 2026-09-30: one house wait, so a poll loop cannot skip its sleep

**Header is in.** `&.widgits/_shared-lib/house_wait.h` defines
`house_wait_us`. A non-positive or too-short value sleeps 30ms, the
board daemon's floor. `bv_render_3d.+x --daemon` calls it at the bottom
of every pass. Other C poll loops should call it the same way, after
the work, never inside an idle-only else. Pal loops keep the `sleep`
they already have. Do not add a second, shorter wait beside one that
is already there (dock canvas 16.7ms active / 150ms idle, entity idle
200ms).

---

## ✅ CLOSED 2026-09-30 (real root causes found and fixed, not the merge): pc-hq board window resize didn't resize the 3D camera view; HUD/minimap got cut off small, black on big

**Resolution, same day:**

1. **"Bigger = black" was NOT a render failure - it was a deliberate,
   undocumented-to-the-user hard pixel ceiling.** `bv_render_3d.c:61-64`
   had `FRAME_MAX_W 1280`/`FRAME_MAX_H 960` - any canvas bigger than
   that never grew `g_fw`/`g_fh` past the ceiling, so `kh_draw_canvas`
   (khtpm_core_render.c) centered the smaller raw image inside the
   bigger canvas and left the uncovered border unpainted (black). Direct
   instruction on the real fix ("scale render to canvas, capped by cost
   budget... is there a compromise, different step sizes?"): removed the
   hard crop, raised the sanity ceiling to 3840x2160 (real monitors, not
   a cost bound), and introduced `RAYMARCH_BUDGET_PX` - a real cost
   budget enforced via `g_lod_step` (the SAME block-fill-then-upscale
   mechanism a "moving" frame already used) instead of a crop. A canvas
   past budget now raymarches at a coarser step (1/2/3/4, whichever the
   larger of the size-driven step and the existing motion-driven step
   needs) and covers the FULL requested canvas, never letterboxed.
   Direct clarification honored ("it doesn't need to stretch image btw,
   just have a bigger camera lens") - this is real coverage at native
   resolution-minus-LOD, not a stretched/upscaled crop.
2. **A real, separate crash-class bug found in the same code path,
   fixed regardless of the ceiling above:** `bv_gpu_raymarch.c`'s LOD
   downsample used a fixed `static unsigned char scratch[1280*960*4]`;
   any request past that (which the ceiling above no longer prevents)
   hit a guard that `goto done`'d with **zero frame written** - a real
   black screen, not a letterbox. Fixed: `scratch` is now a
   `realloc()`-grown persistent heap buffer, no cap.
3. **HUD/minimap's "architecturally baked into the camera framebuffer"
   finding (below, kept for the historical trail) turned out not to
   need the bigger split-into-real-khtpm-elements redesign it first
   looked like** - once (1) was fixed, they draw at the real, full
   canvas resolution same as the camera view, so most of the original
   "cut off" symptom was the same crop bug, not a separate architecture
   problem. What WAS real and separate: `bv_draw_hud()`/
   `bv_draw_minimap()`'s own pad/`minimap_px_per_col`/`minimap_max_px`
   were flat `hud.pdl` constants with zero awareness of the real canvas
   size, so a small window could still overlap or drop the minimap
   outright (its own `mm_w > g_fw` guard). Fixed: a new
   `bv_hud_canvas_scale()` (shrink-only, canvas-size-relative, floor
   0.35x) scales `pad`/`max_px` so they shrink to fit instead of
   vanishing. Known remaining limit, not fixed (documented honestly,
   not silently claimed done): the bitmap HUD text font itself only
   supports an integer `hud_scale` (1-4) from `hud.pdl` - true
   sub-integer font shrinking on a very small window is a real,
   separate, not-yet-built feature (would need a variable-scale glyph
   renderer), not something this pass's canvas-scale multiplier can
   reach.
4. **A third, unrelated but real gap found while testing this live:**
   the `bv_render_3d.c --daemon` process (the one that actually watches
   `pchq_board_view.txt` for a live resize, independent of any
   keypress) is only spawned by `bv_dispatch.c` the FIRST time a real
   game key is drained from `interact_relay.txt` - a freshly-opened
   board window that the user hasn't sent a movement key to yet has NO
   daemon running at all, so resize (and therefore HUD/minimap) does
   nothing until the first keypress. Worked around live this session
   (manually started the daemon for the open test session) but **not
   fixed at the root** - real fix belongs in `open_pchq_board.sh` or
   `main_module.pal`'s own boot-time unconditional render block,
   starting the daemon unconditionally at boot instead of waiting on
   `bv_dispatch`'s any-key gate. Flagging as a new, separate, smaller
   open item rather than silently folding it into this CLOSED entry.

**Original report, false-alarm ruling-out, and the "architecturally not
independent" framing kept verbatim below for the investigation trail:**

## ⚠️ OPEN 2026-09-30 (superseded by the CLOSED entry directly above - kept for trail only): pc-hq board window resize doesn't resize the 3D camera view; HUD/minimap get cut off small, go black big

**Reported:** direct live report, after ruling out a false alarm first
(see below) - "if i resize the window smaller, it cuts off hud and mini
map, also if i drag window bigger, it doesn't make 'camera lense wider'
it just shows black. i thought we had fixed that specifically but maybe
not? also the hud/mini map should size dynamically not be part of
camera's view, right?"

**False alarm ruled out first, for the record:** the SAME session
originally reported "pc-hq view not filling frame, resize indicator
gone" after the `grok`→`claude` merge, which looked alarming enough to
consider reverting the merge. Full diff of every file the merge touched
(`khtpm_core_render.c`, `khtpm_taskbar_manager.c`,
`pchq_board_projector.c`, `pchq-board.xhtpm`, `pc_entity_ctx.sh`,
`move_entity_on_desk.sh`, `bv_render_3d.c`) against pre-merge, PLUS a
byte-level diff against a known-good local backup
(`/home/no/Desktop/github/xdb/x0.parent-level-dev-env-04.04_20260929-033240/`),
found **zero functional difference** in any canvas/resize/grip code -
only cosmetic label renames (Book/Page, was File/Desk). Turned out to
be a color-theme contrast issue (fixed by the user changing the theme),
not a real regression, and NOT caused by the grok merge. Retracting
that framing entirely - flagging here only as a lesson: don't assume
"looks broken right after a merge" means "the merge broke it" without
a real diff first.

**The real, distinct bug, confirmed by direct code read:**

1. **Camera view (the `<canvas id="view"/>` blit) genuinely IS supposed
   to be dynamic.** `kh_layout_canvas_in_region()`
   (`khtpm_core_render.c` ~line 5228) recomputes `cv->w`/`cv->h` to
   fill its parent `<panel>` on every relayout and rewrites
   `#.desktop/pchq_board_view.txt` with the new pixel size each time.
   `bv_render_3d.c`'s `--daemon` loop (main(), ~line 3419) polls that
   file and re-renders at the new resolution when it changes. This
   mechanism is real, present, and byte-identical to the known-good
   backup - not something this session broke. Live-reproduced symptom
   ("bigger = black") is consistent with the daemon detecting
   `view_changed` and re-requesting a frame, but the aspect/FOV math
   (`build_camera()`/the `fov_rad`/`aspect` computation in
   `bv_ray_click()`'s sibling raycasting code, ~line 2030) or the GPU
   raymarch backend (`bv_gpu_raymarch.c`) not being told the new
   width/height in time, producing a stale/blank buffer instead of a
   properly re-projected wider view. **Not yet root-caused** - next
   step is a live before/after frame-size dump (`cat
   #.desktop/pchq_board_view.txt` immediately after a drag-resize) to
   confirm whether the daemon side ever receives the new size at all,
   vs. receives it but renders it wrong.

2. **HUD/minimap are architecturally NOT independent of the camera
   view - direct user intuition is correct, this is a real design
   gap, not just a bug.** `bv_draw_hud()`/`bv_draw_minimap()`
   (`bv_render_3d.c` ~line 1351/1643) draw text and the minimap
   **directly onto the same raw pixel framebuffer** the 3D camera
   render produces, at a fixed corner anchor + pixel padding
   (`minimap_px_per_col`, `minimap_max_px`, from `hud.pdl`). There is
   no separate khtpm `<panel>`/element for either - they are baked
   into the one `<canvas>` blit the renderer treats as a single opaque
   image. This means: shrinking the window shrinks the canvas region,
   which crops the raw image (and whatever HUD/minimap pixels happen
   to fall outside the new crop are just gone), and the HUD/minimap's
   own on-screen size is entirely a function of the SAME resolution
   the camera renders at, not a UI layer sized independently.

**Real direction (not yet built):** HUD/minimap should not scale with
canvas resize the same way the 3D view does - they need their own
fixed real-screen-pixel size (or a house-standard scale factor,
matching `g_ui_scale_pct`/font_scale convention elsewhere), computed
in the SAME pass as the 3D camera resolution but independently, not as
literal pixels burned into the one shared raw buffer. This likely means
splitting `bv_render_3d.c`'s single "camera + HUD + minimap" framebuffer
into either (a) two separate raw outputs blitted as two khtpm
`<canvas>` elements, or (b) HUD/minimap becoming real generic khtpm
elements (`<text>`/a dedicated `<minimap>` tag) drawn by the shared
renderer on top of the camera canvas, not by the daemon at all - the
second option is more consistent with this house's "no new per-project
draw logic in the C daemon, let the generic renderer draw UI" standard
(`CENTROID_GOLD_STD.md`) and is the one worth designing toward, not a
quick pixel-math patch to the first.

**Not yet done:** root-cause the resize-goes-black half (live frame-size
dump before/after a drag-resize); decide (a) vs (b) above for HUD/
minimap independence; neither started this session.

---

## 💡 PARKED 2026-09-28: no house-wide way to self-catch a rogue/runaway loop, without asking an agent to hand-measure it

**Why this is here at all:** the SAME session that fixed
`world_manager_tick.c` pegging a full CPU core (see `BUG-LOG.md`
2026-09-28 - every tick forked a `system()`-shelled recursive `find`
over the entire `xyzfs/users` tree, ~24x/second, ~90-100% of a core,
plausibly a real contributor to several unplanned reboots) is direct,
damning evidence that this house's own `proc-mon` - whose entire
purpose is catching exactly this - did not catch it. Direct live
framing: "that evaded the very usecase procmon exists to protect
against, which is unprofessional." Real, fair criticism, worth fixing
- but NOT rushed into proc-mon tonight (see below).

**Real root cause of why it evaded detection, confirmed the same
session - TWO separate, compounding gaps, not one:**

1. **The accounting gap.** `ps`/`top`-style tools (and this agent's
   own first measurement pass) report a process's OWN `utime+stime`
   from `/proc/<pid>/stat` by default - CPU time THAT process itself
   spent executing. `world_manager.pal`'s own PID was a flat ~1-2% the
   whole time, honestly - that number just wasn't measuring the right
   thing. The expensive work ran entirely inside a forked-and-waited-
   for CHILD (`sync_entity_positions.+x` → `system()` → `bash` →
   `find`/`sort`/`sed`/`grep`, one full recursive filesystem walk plus
   several forks PER ENTITY, every ~40ms tick). A child's CPU time only
   gets added to the PARENT's `cutime`/`cstime` fields, and only AFTER
   the child exits and is reaped via `waitpid()` - `top`'s default
   CPU% column doesn't read those fields at all. This is a real,
   easy-to-miss blind spot for ANY simple "read this PID's CPU%"
   monitor, not `proc-mon` specifically - it only became visible here
   by deliberately summing `utime+stime+cutime+cstime` across a real
   measured wall-clock window (`/proc/<pid>/stat` fields 14-17), which
   is not what `top`, `ps`, or (presumably, NOT YET CONFIRMED BY
   READING ITS OWN SOURCE - that investigation was explicitly paused,
   see below) `proc-mon` do by default.
2. **The attribution gap, distinct from the accounting one.** Even a
   human actively watching `top` in the exact instant this was
   happening would NOT see a process named "world_manager" spike -
   each real chunk of expensive work ran under a fresh, separate,
   extremely short-lived PID named `bash`, `find`, `sort`, `sed`, or
   `grep` (a new shell script, written to `/tmp` and `system()`'d,
   every single tick), each alive for single-digit milliseconds before
   exiting. `top`'s refresh interval (1-3s typically) would have to
   catch one of these in the exact moment it's running, and even then,
   nothing about a process named `grep` says "this is world_manager's
   doing" - the connection back to the real cost center requires
   already knowing to look for it, not something a glance at `top`
   would surface on its own.

**Explicitly not yet done, flagged so it isn't silently assumed
resolved:** whether `proc-mon` itself reads standard `ps`/
`/proc/<pid>/stat` fields the normal way (and therefore inherits gap 1
verbatim) was never actually confirmed by reading its own C source -
that specific investigation was interrupted and explicitly parked by
direct instruction ("maybe were over engineering proc mon... lets give
the manager fix some time to breath"), not completed. Whoever revisits
this should start by actually reading `proc-mon`'s real source, not by
assuming this write-up's reasoning about `top`/`ps` in general also
describes `proc-mon`'s own specific implementation.

**Follow-up live check, same day, after the fix had a little time to
breathe:** user reported hearing throttling again. Real re-investigation
(cutime+cstime summed across every PID, full-system, twice) found no
sustained house-side offender this time - `world_manager.pal` stayed
at ~1-2%, confirming the earlier fix holds. Did catch
`khtpm_taskbar_manager_main.+x` (the taskbar itself) and its strip
renderer at 70-86%/31-36% in one measurement window - but three
follow-up clean samples 2s apart, isolated to just those two PIDs,
came back a stable ~4%/1.5% each time. Read as a real but TRANSIENT
burst, not a hidden always-on loop like world_manager's was -
plausibly correlated with the unusually high number of window launches/
relaunches/kills this same session generated (events-hq x3, open-hai
x4, proc-mon, sql-hq, two new pals, an entity relaunch...), which is
real redraw/reparse work, not representative of normal desk usage.
Not ruled out as a real pattern worth re-checking under NORMAL usage
(not mid-heavy-agent-session) if the user keeps hearing it - flagging
here rather than either calling it fixed or crying a new bug on
one non-reproducing spike.

**Direct question raised, NOT yet resolved - is proc-mon even the
right place?** Alternative framing offered same session: rather than
proc-mon trying to compute/interpret CPU% after the fact (which is
exactly the blind-spot-prone approach above), what if any `.pal`
polling loop had to **register its own declared tick speed** (e.g. a
real line in `world_manager.pal` itself, or a small manifest each
loop writes/touches on startup - "I intend to run at ~24 ticks/sec"),
and a separate, simple watcher compared DECLARED speed against a real,
measured tick cadence (like this session's own `page_manager.cursor`
mtime-polling trick) - flagging any loop running hotter than its own
declared rate, rather than proc-mon trying to guess what's normal for
an arbitrary process it knows nothing about. This shifts the burden to
"did this loop keep its own promise" instead of "is this CPU number
suspicious," which is a real, different, possibly better-fitting
design - genuinely undecided which approach (or a third one) is right.

**Explicit direct instruction: let the world_manager fix "breathe"
before building any of this.** Don't rush a monitoring feature into
proc-mon (or anywhere else) under time pressure right after one real
incident - confirm the fix holds first, then come back to whether/how
a general self-service catch-mechanism gets built, and where it
actually belongs.

**Not yet decided:** proc-mon extension vs. a separate declared-speed
registry+watcher vs. something else entirely; whether this belongs
in `EVENT-MODULARITY-AND-BUILD-SPEED.md` (build-speed / house tooling
territory) instead of here. Revisit once the world_manager fix has had
real time to prove itself.

---

## ⚠️ OPEN 2026-09-28: with an entity's always-on-top OFF, its context menu doesn't reliably pop to top either

**Reported:** direct live report - "when always on top is not on
context windows aren't popping 2 top, that's the one thing that should
defy being hidden." A context menu is inherently transient popup UI -
it should always be able to raise above other windows regardless of
the ENTITY's own always-on-top preference; those are two different
concerns (does this pal's persistent desktop window float above
everything, vs. can a menu just opened from it actually be seen).

**Real evidence gathered, not yet traced to a confirmed root cause:**
`khtpm_core_render.c:278/299-312` load `#.desktop/
livedesk_override_redirect.pdl` into `g_override_redirect` (true =
always-on-top / `override_redirect` window, bypasses the WM's normal
stacking; false = WM-managed, normal stacking rules apply). Line
`~6882`: `g_override_redirect = g_zorder_above ? 1 : 0` - this is the
SAME flag driven by an entity's own always-on-top toggle
(`ktb_zorder_op.+x`/`ZORDER_TOGGLE`, see the 2026-09-20 dock-unfactor
entry below). Context menus are spawned as a SEPARATE process via
`launch_khtpm_menu()` (line ~12114) - not yet confirmed whether that
spawned process independently loads its own always-on-top state (and
if so, from where - the calling entity's, or its own default), or
whether it's supposed to be unconditionally `override_redirect`
regardless of any entity's toggle and something is overriding that.

**Why this isn't a quick same-night patch:** this exact file has
several documented past incidents in this immediate area (below: the
Wayland `xwayland-allow-grabs` restriction on `XGrabKeyboard`, WM-
managed windows mapping asynchronously breaking a same-tick focus
retry, `override_redirect` being a create-time-only property that
stale processes don't re-evaluate) - guessing at a fix here without
first tracing the exact spawn/argv path risks reintroducing one of
those. Needs a dedicated session: trace what `launch_khtpm_menu()`
actually passes to/reads in the spawned menu process, confirm whether
it's the entity's `g_zorder_above` leaking in or the menu's own
independent (and wrong-by-default) pdl read, then decide the real fix
- almost certainly "a context menu window is unconditionally
`override_redirect=true`, full stop, never inherits the opening
entity's own toggle."

---

## ✅ CLOSED 2026-09-26 (all real parts fixed and pixel/state-verified, including a full real Move feature - NOT deferred, see Part 2's own final update below): Act menu opens in the wrong location; Move does nothing (no grid)

Direct live report: "the act button opens new window in entirely
wrong location. it should open in same position as last window.
clicking move after does nothing (no grid)".

**Part 1 - wrong window location.** Same architectural shape as the
now-fixed Cli-io bug (`d1e630bf`/`f379e233`), NOT yet fixed: the "Act"
menu row (`OBJECT | label=Act | action=GOTO:act` for the legacy
`objects.pdl`-driven entities, or the `menu.chtpm` item wired to
`open_entity_act.sh`) shells out to `&.widgits/entity-cli/
open_entity_act.sh`, which builds `state/act.xhtpm` on the fly and
launches it as a brand-new `khtpm_core_render.+x` process:
```
setsid nohup "$BIN" "$HOUSE" "$OUT" >/dev/null 2>&1 < /dev/null &
```
(`open_entity_act.sh`, near end of file). No `-x`/`-y`/geometry arg is
passed at all, so the new window opens wherever `khtpm_core_render.c`'s
own generic startup default places it (unrelated to the entity's own
current on-screen position) - hence "entirely wrong location." Unlike
Cli-io, Act's own content (a dynamic list built from `skills.pdl`) may
be a real reason a *separate* window still makes sense here rather
## BUG 2026-12-21: the 3D board does not redraw after a camera state change (looks like "engine lag", owner: "the one thing making our engine embarrassing and janky")
- **Seen:** (1) in photos where the camera had been moved by `camdir_op` (a state write plus the `bv_screen_changed.txt` marker) four different yaws gave the SAME picture; (2) earlier the stale-frame trap in skill `pchq-3d-board-driving` ("photo shows the frame from one action earlier"); (3) the owner watched jumps and camera changes arrive late.
- **Measured (2026-12-21, window on page frontier, engine build 17):** after `camdir_op shot` the frame file `pieces/display/rgb_frame_3d_overlay.raw` did NOT change in 40 s (a trace of every file under `pieces/` showed only `bv_state.txt` and `bv_screen_changed.txt` changing). The same change followed by the redraw key `~` (126 in `pieces/apps/player_app/interact_relay.txt`) gave a new frame in 0.26 s; a real camera key (`e`, `q`) gave one in 0.39 s. CPU idle (load 0.8 on 8 cores), 16 engines alive of which 3 had a window; the 13 orphans were idle (0.0 to 0.5 percent) and were NOT the cause.
- **Cause:** the session loop (`pal/main_module.pal`) runs `bv_dispatch` when the marker grows, but a state write plus marker alone does not make the engine request a frame; the engine draws on the key relay. Any writer that changes `bv_state.txt` without a relay nudge leaves the picture stale until the next key. `jump_view_lv` already appended `126`; `camdir_op` did not.
- **Fix (2026-12-21):** `camdir_op` (`shot` and `eye`) appends `126` to the relay after every write. Measured: new frame after 0.27 s (twice). Harness case `camdir` / `redraw-nudge` (24/24).
- **NOT fixed / still to do:** every OTHER writer of `bv_state.txt` (grep `bv_state.txt` in ops and tools) must be checked for the same missing nudge; a durable fix is for the engine to redraw when `bv_state.txt` changes (the loop watches only the marker and the relay), which is an engine change not made yet. The "30 s" figures I first reported were my own timeout, not a real latency. 13 orphan engines from test windows were stopped by pid.

## OPEN 2026-12-23 (owner reports, huum / second screen / pad): twelve bugs and gaps are listed with evidence, cause guesses and where to start in `16.game/HUUM-MAKEHUMAN-TEST-BOOK-AND-BUILDING-INTERIOR-PLAN-2026-12-23.md` section 16 (joystick left stick = camera not the human, no walk/idle/prone animation, second-screen snap-back, Kokoro cost, ...). Nothing in that list is fixed yet.
- **2026-12-23 update (B1 and B4 fixed IN CODE):** B1 (joystick moves the camera, not the human) is fixed by DATA: the left stick now sends the arrows, the right stick the look keys (`#.desktop/joystick_map.pdl`, commit 27bc479e2, case `joy_map` 47 PASS 0 FAIL, the old map reproduced the bug on a synthetic pad file). B4 (window snaps back from the TV): `kh_screen_w/h` in `khtpm_core_render.c` now read the LIVE root size (cached 500 ms), the commit that adds this line; measured in a nested Xephyr (root enlarged AFTER the renderer connected): the OLD binary stopped the top bar at x=200 (1000 - 800, stale), the NEW at x=1114 (2000 - 886). **B4 is NOT deployed:** a running window keeps its old binary until it is closed and reopened (the parent decides the deploy); not tried on the real TV or on Wayland. Details: `06-testing/TOP-BAR-DRAG.md` "Second screen".
