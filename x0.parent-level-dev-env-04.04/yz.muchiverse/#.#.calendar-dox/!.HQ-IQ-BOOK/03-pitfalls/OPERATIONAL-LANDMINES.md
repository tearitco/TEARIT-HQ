# Operational landmines

*Condensed from `SKILLS.md` §3-4, 2026-09-02. Read before any session
involving live windows or shared files.*

1. **Build scripts sometimes `cp` a canonical shared file over the
   local copy you're editing, on every build**, discarding your edit
   with zero error. Before editing a file that looks generated/copied,
   grep the relevant `build_*.sh` for a `cp` line targeting it — if one
   exists, edit the source it copies *from*.
2. **Shared per-mode files can silently broadcast to every window of
   that mode at once.** Input-relay history files used to be keyed by
   mode name only; a test window and a real user's window of the same
   mode would read the identical file, and test keystrokes would land
   in the real window. Fixed 2026-08-29 (now per-PID:
   `<mode>_history/<pid>.txt`). Lesson survives the fix: before
   assuming a file is safely scoped to the window you're testing,
   check whether its path is keyed by mode, PID, or something else.
3. **Desktop tiles are real, live entities, not fixtures** (`asa`,
   `book-stack`, `m1_ninjadragon`, `cursword`, etc. are things the user
   may have open right now). Use a dedicated sandbox entity for
   testing, not a real-looking named one, unless the task is explicitly
   about that entity.
4. **Never use `xdotool click` at absolute screen coordinates.** It
   clicks whatever is actually at that pixel on the user's real,
   shared desktop. Use `xdotool windowfocus <hex_id>` (never
   `windowactivate`/`click`) on a specific test window, then drive it
   entirely through its own file-relay history file.
5. **`dump_frame_png_op.+x <hex_window_id> <output_path>` is the only
   reliable way to see real pixels in this sandbox** — external
   screenshot tools return solid black here. Convert decimal window
   IDs to hex with `printf '0x%x\n' <decimal>` first.
6. **A hypothesis in a code comment is not a verified fact.** A
   comment claiming a guard "confirmed... exists identically" in two
   functions was simply wrong — nobody had read the function. Re-derive
   from actual source before trusting either a doc or your own
   assumption when they seem to contradict a live bug.
7. **A width computed from label text alone is wrong if a nav badge
   shares the same box.** Add real headroom for badge+gap (`+34`, not
   a bare `+20`) whenever an Elem's `w` is computed from
   `measure_text_px(label)` and it will also carry a `nav_index`.
8. **"Currently focused" is not "the thing the user just interacted
   with."** Reading `g_focus_nav` inside a button's own click handler
   assumes it still points at a previously-focused row — but
   navigating TO that button already moved focus onto it. Prefer
   designs where an action lives inside the same interaction that
   already has the right context, not a separate control referencing
   global focus state.
9. **Kill child processes, not just the window process.** A rendered
    window forks a real backend manager
    (`khtpm_events_hq_manager.+x`, etc.) as a child.
    **Partly automated 2026-09-09** (`PROC-LIFECYCLE-ORCHESTRATOR-
    TEARDOWN.md`): the taskbar reaps everything in
    `#.desktop/livedesk_proc_list.txt` on an explicit quit, and
    `khtpm_core_render.+x` now registers every `<module>` it forks
    (owned by the render) + reaps them from its `atexit` — so a
    `setsid`-detached projector no longer orphans on window close.
    **Still manual**: an engine child a *manager* forks (`mpg123 -R`,
    a prisc VM, a vendor daemon), and anything started from its own
    `button.sh` outside the taskbar — those must spawn via `kh_spawn` /
    `kh_spawn.sh` or call `kh_proc_self_register()` in `main()` to be
    covered. Until an app is migrated, after a test still `ps aux |
    grep` for its manager/engine names and confirm zero strays — or
    just open **`proc-mon`** (renamed from `mon-hq` 2026-09-10; HQ menu
    → `mon`, or `sh 44.xyz.01.00/&.hq-apps/proc-mon/mon_scan.sh list`),
    which classifies every board/engine/hq process GOOD vs BAD and
    reaps the BAD ones. See `00-INDEX.md` → **CPU safety**.
10. **Never end a work block with uncommitted code.** Uncommitted work
    is fire-able: it literally died once here (the whole nb-js-worker
    step-6/7 set was lost when its only copy lived in the working tree
    and the tree got reset — re-derived at cost 2026-09-05). Default is
    to commit scoped to exactly the files you changed, to your own
    per-tool branch (see `01-orientation/BRANCH-STRATEGY.md`), at the
    end of every session, unprompted (mid-work snapshots may use
    `wip: ...`). Sweep nothing extra — do NOT `git add -A` across the
    tree; runtime state files (`module_parent.pid`, `.pdl`, logs) drown
    the real diff. Push only when the user asks.
11. **Syncing another tool's branch to match yours: merge, never force/
    reset/rebase — even when the user asks you to "sync it" or "give it
    to X too."** Real incident, 2026-09-10: at the user's request to
    hand `claude`'s work to `opencode`, Sonnet ran `git branch -f
    opencode main` + a force-push while opencode's own session had that
    branch checked out with real local state — moved their branch ref
    out from under a live worktree mid-edit, corrupting their checkout
    (a 313-file phantom diff, hours of both agents' time to diagnose).
    A second attempt assumed a clean tree would let `opencode` fast-
    forward onto the new state — also wrong: their branch had genuinely
    diverged (real divergent commits, not just a dirty tree), so no
    amount of stashing could make a fast-forward topologically possible
    — only `git merge origin/<branch>` + push resolves that. **The
    rule, reciprocal for every tool sharing this repo:** to bring
    another tool's branch up to date, `git merge` (or fetch + merge)
    their branch's real commits into the target and push the merge —
    never move/reset/force-push a branch ref that another live session
    might have checked out. If genuinely unsure whether a target branch
    is clean-behind (safe to fast-forward) or has real divergent
    commits, check first (`git merge-base --is-ancestor` /
    `git log A..B`) rather than assuming either way.

12. **Remote restart and delegation (2026-10-07).** (a) Never run `button.sh reset` over a plain `ssh host 'cmd'`: it kills the desktop FIRST,
    and a non-login shell lacks `/usr/local/bin` (`pkg-config`), so the rebuild fails and the house stays down. Use
    `&.widgits/desk-restart/ops/+x/desk_restart.+x` (preflight refuses before killing; login shell; explicit display; loud verdict), or relaunch just
    the one dead component. (b) macOS has no `setsid`; a `system("setsid ... &")` launcher reports rc=0 and starts nothing: verify by process name
    and a state-file timestamp, never by a launcher's return code. (c) A worker's report is a claim: the manager re-runs the build and the harness
    fresh, checks the diff scope and greps it for secrets, before merging. (d) Worker worktrees are created by the manager from the CURRENT tip.
    (e) macOS: no `setsid`, no `/proc`, no `FTW_SKIP_SUBTREE`, clang rejects unknown `-Wno-*`, Apple emoji font path differs: section E of the record lists all ten problems found on 2026-10-07 with their fixes. Full record, exact commands and the harness locations table: `REMOTE-HOUSE-RESTART-AND-DELEGATION-EXPERIENCE-2026-10-07.md`.

## Verification discipline (non-negotiable)

- Never say something is fixed without a fresh build + a fresh live/
  headless run + real evidence (a screenshot actually looked at, a
  real file diff, a direct action-file round-trip). A clean compile is
  not evidence of correctness.
- When a fix doesn't visibly work, confirm the first fix actually
  executed at all before guessing a second fix on top of it — a cheap
  temporary stderr trace beats three rounds of blind re-testing.
- Real A/B regression testing for shared-code refactors: `git stash`
  the change, rebuild "old," screenshot, restore, rebuild "new,"
  screenshot again, diff pixel-for-pixel.
- If a real mistake touches the user's live environment (a stray
  click, a broadcast keystroke, an ambiguous process kill), say so
  plainly and immediately and fix the root cause — never quietly patch
  around the symptom.
13. **Windows-safe tracked paths (2026-12-06).** A tracked path must check out on Windows/NTFS. Illegal: `< > : " | ? * \`, control characters (a newline too), a component ending in a dot or a space, the device names `con prn aux nul com1-9 lpt1-9` (any case, with or without an extension), two paths that differ only by case, and a path over about 260 characters (we hold 240). **`$ & @ # + ~ ! % ]` and emoji are legal: the house folders `$.crypts`, `&.widgits`, `@.apps`, `#.desktop` stay as they are.** Seen: eight `.gitkeep` files under folders literally named `*.monads`, `*.cursword`, `*.livedesk-taskbar`, `*.START_BUTTON`, `*.hard-vvar-agent-Q0000`, `*.muchi-pet` (old `_.` twins' ancestors) stopped a Windows checkout; they were moved or removed, and `khtpm_strip_parser.c` still built runtime paths with `*.monads/*.livedesk-taskbar` (now `_.monads/_.livedesk-taskbar`). Guard: harness case `win_path_lint` (`&.widgits/_shared-lib/harness/win_path_lint.pal`, op `ops/win_path_lint.c`) fails on any of the above; run it before a commit that adds or renames files. Symlinks are now covered too (landmine 14). Not covered: hard-coded `/home/no` paths in code.
14. **No tracked symlinks; a file that lives elsewhere is an ASSET row (2026-12-06, D202).** A symlink in git needs `core.symlinks=true` on Windows (Developer Mode or admin) and is an invisible second path. 190 of them (`@.apps/piececraft-hq/pieces/system/maps/tsots/mapNNN/{map.png,parallax.png,parallax.rgba}` -> `#.NNEST_ASSETS/...`) were removed. The rule: in the desk folder write `assets.pdl` with rows `ASSET | <file name> | <path relative to the repo root>` (the repo root is the nearest ancestor that holds `#.NNEST_ASSETS`; no `..`, no leading `/`; a real file in the folder wins over a row; max 8 rows per folder), and open the file with `ap_fopen(path, mode)` from `_shared-lib/asset_ptr.c` (text-include it; `ap_resolve` gives the target path). Readers wired so far: `board-viewer/ops/bv_render_2d.c` (`host_fopen`: map.png, parallax.png, parallax.rgba) and `bv_render_3d.c` (`maker_read_parallax`). **A NEW reader of a desk file must use `ap_fopen`, a script that does `cp`/`cat` of such a file will not find it** (none exist today: grepped). **162 of the 190 targets are untracked on disk only** (`sp-rmmv.map.png]99=24x`, `tsots-parallax`): a fresh clone has the rows but not the pictures. Do not run `tsots-map-convert/*.py` again (they call `os.symlink`). A test may still make a link at run time under its scratch folder. Guard: harness case `no_symlinks` (`&.widgits/_shared-lib/harness/no_symlinks.pal`, 28 checks: resolver same bytes, fails on a missing row/target/climbing row, SYMLINK lint sabotaged on a scratch git repo, the real repo has none) and `win_path_lint` (SYMLINK rule). **Deploying:** the board binaries must be rebuilt (`board-viewer/scripts/build.sh`) and a board opened in a NEW session; until then the links still on the owner's disk (untracked now) keep the old binaries working; delete them after the reset with `git status --short | grep '^?? .*maps/tsots/.*/\(map.png\|parallax.png\|parallax.rgba\)$'` as the list.
15. **After a crash or power loss, check what it did to your files before you trust "it loads" (2026-12-28, owner: "just recovered from a crash, why doesn't the view load in the board on resume?").** (a) The runtime ledger (`xyzfs/users/<owner>/home/runtime/ledger.txt`) ended in 271 NUL bytes (blocks extended but never written) and the next boot's ONLINE row was appended on the SAME line behind them. `ledger_peers` read lines with `fgets`, so the row's first token was an empty C string, the line was skipped, no live board session was found, the projector wrote `no_session=1` and every window sat on "loading...". Nothing logged an error. FIX: `ledger_peers.c` reads with `lp_gets` (skips NUL bytes); case `ledger_peers_nul` (9 pass, the old `fgets` build loses exactly the glued row). A damaged ledger from before the fix: copy it aside, `tr -d '\000'` into a new file, swap it in. (b) A file written just before the crash can hold NULs too: a harness case had 651 and made `harness_case_op` report a false "23 pass"; scan the files you touched with `tr -cd '\000' < f | wc -c` and restore a bad one from `git show HEAD:path > file` (not `git checkout`). (c) The autostart opened TWO board windows: the `LAUNCH rpg-edit-hq` row and `restore-windows=1` both start the editor, and a duplicate window is saved as a second `main` row, so the next boot repeats it. `win_layout_op` now keeps ONE row per (app, slot) on read and on save (case `win_layout_dup`, 6 pass, the old reader plans 3 windows for the same file). STILL OPEN (a decision for the owner, design-choice test): the two launchers overlap, since the autostart window opens the saved last book (races/kang at the 2026-12-28 boot) and the restore then sees no window with the layout's book and opens another; options are (1) drop `LAUNCH rpg-edit-hq` from `autostart.pdl` while `restore-windows` is 1 (no layout file = no editor at boot), or (2) let the restore adopt an existing `main` window of the app instead of opening one. NOT tested: the save side of the dedupe, and a real boot after the fix.
