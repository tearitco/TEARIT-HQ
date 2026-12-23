# Capturing animation in films: the film clock and the clip tools (2026-12-22, D267; the owner's request: "make sure the mp4 presentations capture the nuances of animation, discover or invent advanced tools and techniques, long term")

Labels: **RAN** = I ran it and saw the result. **BUILT** = a file exists. **NOT BUILT** = designed only.

## 1. The problem
A film made of one photo per game action (the first three Doom films) cannot show the things that make a game FEEL right: gun kickback (about 250 ms), the muzzle flash (300 ms), a walk or attack cycle, a death fall, a door sliding. They happen between the stills. The engine redraws on demand (about 150 ms per photo here), so a real-time screen recording would be jittery, heavy on a weak CPU and different on every run.

## 2. The technique that works here: control the clock (BUILT, RAN)
Every animation in the engine is a function of a STAMP's age (decision D259, the rmmc swing standard): the game writes "this happened at time T" (`swing=`, `kick=` in `held.txt`; `walk:`, `atk:`, `hurt:`, `dead:` rows in `events.txt`), and the engine draws the pose for `now - T`. The engine keeps no memory. So if the renderer is told what "now" is, any moment of any animation can be drawn exactly.
- **Engine:** while `<session>/pieces/system/film_clock.txt` holds a positive integer (CLOCK_MONOTONIC milliseconds), the nine animation clocks read it instead of the real time (`bv_film_clock_load`, macro `BV_ANIM_TS`, in `board-viewer/ops/bv_render_3d.c`). No file = real time, unchanged. A new engine reaches a board only through a NEW session (relaunch); a running one keeps its old binary.
- **Op:** `film_clock_op <session> set <ms> | clear | show` (`&.widgits/_shared-lib/ops/`).
- **Proof (RAN 2026-12-22):** after a real fire stamped T0: the same clock value twice gives byte-identical frames; T0+0, +25, +50, +125, +160 give five different frames (the gun rises, peaks, falls); the hand region at T0+400, +2000, +3600 and +9000 is byte-identical to T0+0 (back at rest). Caveat: a figure with its own idle clip (the imp) differs between clock values, so compare a REGION, not the whole frame.

## 3. How to film a clip TODAY (manual recipe; `clip_shots_op` will wrap it)
1. Stamp the action with the real verb (`doom_event.sh hangar fire` stamps `held.txt`; or `held_stamp_op <held.txt> swing kick`). Read T0 = the `swing=` line.
2. For each frame k: `film_clock_op <session> set $((T0 + k*1000/fps))`, `bv_keys <session> '~'` (forces a redraw), wait about 1.2 s, then `board_shot_op ... now` TWICE (the first call shows the previous draw), crop the viewport (`crop=850:400:205:105`).
3. `ffmpeg -framerate <fps> -i frame_%04d.png -c:v libx264 -pix_fmt yuv420p clip.mp4` (slow motion: lower the playback fps).
4. `film_clock_op <session> clear` when done (never leave a clock set: the board would freeze in time).
Cost: about 2 s per frame; a 300 ms action at 30 fps is 10 frames, so 20 s.

## 4. The tools still to build (NOT BUILT), in order
1. `clip_shots_op` (scrubber): `clip_shots_op <session> <window> <tools> --from held:<held.txt>:swing | events:<events.txt>:<row> --length-ms N --fps F --out dir` with `--dry`; the free-worker judge compares the commands it prints.
2. `tutorial_film_op` assemble: a step may carry `<od>/anim/NNNN.mp4` (+ `NNNN.ms`); the stage overlays it on the picture area (1280x602 at 0,0 of the still), keeps the caption band and face from the still, holds the last frame for the narration length.
3. `clip_motion_op <frames dir>`: frame-to-frame pixel difference per frame and a verdict: a harness case FAILS a clip that does not move (the animation nuance becomes testable) and can assert the motion curve (rise, peak, fall).
4. Ghost strips: one still showing 4 to 6 time-slices of a motion semi-transparent, for decks and docs.
5. Audio sync: the shot sound cue time equals T0, so the clip's audio track can mix the real sound file at frame 0.
6. A `CLIP` row in the play script (`play_shots_op`), so the recipe is data.

## 4b. Known limits
- Things that are not stamp-driven (a looping idle clip, the sun) follow the film clock too, so a frame set to a scene time shows the idle at THAT time: fine for a clip, but two clips of the same pose at different clock values differ in the background idle.
- The film clock affects ONE session's engine; other sessions run in real time.
- A game whose animation keeps memory in the engine cannot be scrubbed: new animations must follow the stamp standard (decision D259).
