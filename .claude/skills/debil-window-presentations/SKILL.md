---
name: debil-window-presentations
description: How presentations were made from REAL windows on debil (debil@10.0.0.16) WITHOUT Xvfb or sudo: a nested Xephyr inside debil's running X session, photos by dump_frame_png_op, relay-file driving, and debil-side ffmpeg and narration. Use BEFORE planning any debil window capture, mp4, deck or video, and before asking the owner to install Xvfb.
---

# Presentations from real windows on debil, no Xvfb (verified 2026-12-01)

**Do not ask the owner to install Xvfb.** The house already made real-window films on debil without it. Re-verify the commands below before a big run, because they are copied from earlier notes, not re-run today.

## 1. The facts (checked today unless marked)
- debil has `/usr/bin/Xephyr` (RAN: `which Xephyr`).
- debil's own X session is running: `/tmp/.X11-unix/X0` and `X1` exist, and gnome-shell runs (RAN). That host display is what Xephyr nests inside. It is the debil desktop, which is NOT ours (see the handoff `HANDOFF-2026-11-28-GUNS-CAR-BUILDING-CIV-PROGRESS...`: "the debil TEARIT-HQ desktop and world_manager are not ours").
- Real-window photos from debil exist: `/home/no/tear-live-backups/2026-11-27-claude/civ-photos/` (a1.png, a2.png, earth_a.png, easy_a.png and more) from the Civ SNES session on Xephyr `:5`, documented in `16.game/CIV-SNES-2D-AND-3D-PLAN-2026-11-27.md` section 12.
- The headless 3D still path needs no X at all: `bv_gpu_desk_render` with EGL (`16.game/MINECRAFT-EVENTS-HANDOFF...` line ~288). Use it for a 3D picture of a desk; use Xephyr for a real played window.

## 2. The recipe (Xephyr, no sudo)
1. Copy the scratch house to debil under `~/<name>-scratch/`. Never the live desktop folders, never `xyzfs/users`, never `.git`.
2. Start a nested display from debil's own session (the host is `DISPLAY=:0`):
   `DISPLAY=:0 Xephyr :5 -screen 1280x800 -br -ac -noreset > ~/xephyr-5.log 2>&1 &`
   Note its pid at once, in a file in your scratch dir. Use a display number nobody else uses (`:5` was used before; check `ls /tmp/.X11-unix/` first, and `ps -eo pid,args | grep [X]ephyr`).
3. Launch the scratch window with `DISPLAY=:5` (the copy's own launcher, never `open.sh` or `button.sh reset` against the live house). Register the process as the house requires.
4. Find the window: `DISPLAY=:5 xwininfo -root -tree` (find by size, not by name: khtpm windows have no X name).
5. Drive by the relay file, append only: `~/<name>-scratch/#.desktop/entity_menu_history/<pid>.txt` with `KEY_PRESSED: <n>` or `MOUSE_EVENT: 1 <x> <y> 1` then `... 0`. Arrows are `200`-`203`.
6. Photograph: `DISPLAY=:5 <house>/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x <window id> step-NN.png`, then OPEN every PNG and describe what is on it.
7. Encode on debil: `~/bin/ffmpeg -framerate 2 -i step-%02d.png -c:v libx264 -pix_fmt yuv420p out.mp4`. Narration: Kokoro in `~/house-tts/` (see the presentations doc section 13d). Keep ffmpeg at `-threads 2` and niced.
8. Clean up by EXACT pid: kill the Xephyr you started and the window processes you launched. Never `pkill -f`, never a pattern like `system/renderer`, and never anything in the debil desktop session.

## 3. Traps (each one was hit)
- Editor keys: some keys (`n r PgUp PgDn End BackSpace`) are not forwarded by the editor's instance keybinds. The diagonal moves need `GAMEKEY` rows added (65365-65367). Do NOT edit the owner's live keybinds to make a film; say so.
- The editor forwards only ITS instance's GAMEKEY codes.
- One key can arrive twice through the relay. Check the picture, not only the ledger.
- A plain 2D view of a desk can be a blank field; use the ASCII style for proof and say which view you used.
- Screen first: a ledger or a file proves the op, not the picture. Open the PNG.
- Never report a 3D picture from a dump you did not open.

## 4. What is NOT covered
- Whether `dump_frame_png_op` works against an Xephyr window on debil today: the Civ photos say yes on 2026-11-27, but re-run one dump first (step 6) and open it.
- The Doom Xephyr run: not done as of 2026-12-01 (goals 1-4 unproven). Use this skill for it, with a scratch PCHQ instance so the launcher cannot match the owner's board.

## 6. Voiced deck checklist (added 2026-12-01, from the Doom feel deck, XO nov-30 item 64)
- **Narrator face is required** (presentations doc section 3c and 13b). Pick a face per deck at random from the Monster or Evil sheets (`film-make.sh` with no face args; harness `face_pick`). A brief that says "no face" skipped it once: write the face into the brief.
- **Voice: English (Kokoro), subtitles Japanese** (section 3b). The Japanese voice is NOT verified: say so, do not claim it.
- **Subtitle font:** Noto Sans CJK JP. DejaVu renders Japanese as empty boxes.
- **Real sounds only.** Take them from the player's own sound files and check the level with `volumedetect` (max above -40 dB). A recording that reads -91 dB is digital silence; do not put it in a deck.
- **Real photos only**, opened by whoever cuts the deck. Say what each frame shows.
- **Output:** XO only (`XO/31.Nov/nov-N/`), MP4 and MP3 with plain names, never in the repo.
- **Open items at the time of writing:** the live sound path was fixed (53f8eec4c) but the shot in the deck was not confirmed as the live path, so say that on screen or in the report.

## 5. Camera for the shot (added 2026-12-01)
- Frame the subject with `board_ctl camset <app> key=value ...` (exact camera numbers), not with relative camera keys. Presets live in `&.widgits/board-viewer/tools/camera_presets.pdl`; add a row for a new view. Source: `board_ctl.c` header.
- Photograph after a fresh frame: a nudge, a short wait, then `dump_frame_png_op`. `board_ctl snap` can report "stale" on a camera change; then use the direct dump.
- Full index with the traps: `02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md`.

## 7. GAME FILMS MUST TEACH THE VIEWER HOW TO PLAY (owner 2026-12-20, very important)
Any deck or video where a game is being played needs a clear on-screen and narrated HOW TO START / PAUSE (Stop) / RESUME (Play) / SAVE / LOAD / TAKE A TURN section from the GUI, or the viewer will be stuck forever. Read skill `game-viewer-instructions` first; put those shots at the start; repeat a one-line card at the end.
