# Glossary

*A fuller glossary appendix, if needed, lives at
`09-appendix/GLOSSARY-APPENDIX.md`. This is the core, orientation-level
list.*

- **house / TEARIT-HQ** — this whole repo; a file-backed desktop OS.
- **LyfeDesk** (formerly **livedesk**; renamed 2026-10-15 to avoid a trademark conflict) — the taskbar + desktop shell that spawns/manages entities. Only the displayed name changed so far: directories, files, commands and identifiers (`_.livedesk-taskbar`, `livedesk_*.pdl`, `livedesk:` command prefix, `KTB_LIVEDESK_*`, WM_CLASS `MuchiverseLivedesk`) still say `livedesk` until the deep rename (see `04-bugs/bug_bounty.md`). New user-facing text says LyfeDesk.
- **entity** — one running app/game/tool spawned onto the desktop, its own process.
- **pal (PAL)** — the tiny scripting language/VM (`prisc+x`) gluing ops together in a loop; also "muchi-pals" the pet/companion app family — context disambiguates.
- **PDL** — the house's plain-text config format, `SECTION | KEY | VALUE` rows.
- **chtpm** — the layout/markup file format (`.chtpm`) describing a screen: buttons, text, substitution variables. Two different engines parse it (see below).
- **chtpm_parser_pal family** — the original ASCII/text-grid rendering engine and its PAL-VM ecosystem; no box model.
- **khtpm family** — the newer Elem/CSS rendering engine (`khtpm_core_render.c`, formerly `khtpm_entity_menu_render.c`), real x/y/w/h layout + CSS styling.
- **Elem** — the positioned, styled tree node type in the khtpm family; the "centroid" every renderer walks.
- **manager** — a separate compiled process (`<name>_manager.c`) owning a feature's business logic/state, publishing a plain-text state file for the shared renderer to read generically. Never inline business logic in the shared renderer.
- **relay** — a plain file (e.g. `livedesk_agent_relay.txt`, `interact_relay.txt`) used to inject input, consumed same-tick by a poll loop. The house's standing alternative to synthetic X11 events.
- **receipt** — a small adjacent file recording a renderer's own output dimensions/checksum, for verification.
- **session** — `pieces/sessions/<timestamp>-<pid>/`, an isolated per-instance working copy under the copy-in/persist-out model.
- **HQ window** — one of the merged khtpm-family app modes (db-hq, events-hq, chat-hai, palettes, bookmarks, stats-hq, taskbar-settings).
- **nav_index / digit-jump** — the house-wide keyboard navigation convention: numbered rows jump-focusable by digit key.
- **xyzfs** — the house's per-user runtime filesystem tree (accounts, home dirs, harness results) — live runtime state, not source.
- **#.desktop/** — house-root runtime state directory (relay files, history, PDL config) — live runtime state, not source.
- **Harnecient** — the house's harness-authoring/testing-delegation subsystem and its own guide/lesson series.
- **board window** — a LyfeDesk window that shows a 3D/2D board (title like `rpg-edit-hq board #<pid>` or `piececraft-hq board`); one process shows it, a separate engine process (`bv_render_3d`) draws it; each window has its own engine **session** (the name is `bv_session=` in the app's `state/ui.txt`).
- **xelector** — the cyan cursor cube on a board: arrows move it, `z`/`x` change its level; Enter on it possesses the figure standing there. Not the player's sprite and not the camera.
- **possession** — the xelector's `possessed_id` (`none`, `hero_01`, or `rig:<name>`): which piece the game keys drive. Game verb keys fire only while a token is possessed. Written by Enter (13), by `]`/`[` where the book binds them, or by a game-side op; stored in `pieces/xelector_01/state.txt`.
- **In: ON** — the top-bar cell `In:` (nav 1). Keys are forwarded to the game only while it is ON; check the bar in a PNG before claiming a key test.
- **bv_keys** — `&.widgits/board-viewer/tools/+x/bv_keys.+x <session abs path> <text>`: presses keys in the engine's own key file (the engine drains it: an empty file is normal). The channel for every game/camera key. Do not confuse with the **window relay** (`#.desktop/entity_menu_history/<pid>.txt`), which is input to the window shell (buttons, menus, fields).
- **positive control** — before saying "X does not work", show a key that must work (`e` then read `cam_yaw`) working in the same window the same minute.
- **XO** — `/home/no/Desktop/github/work/XO/<month>/<day>/`: the owner's folder for photos, decks, docs; deliverables go there (named `0.<name>`), never in `/tmp`, never code.
