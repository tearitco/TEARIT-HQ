---
name: playtest-review-video
description: Use BEFORE making or passing any complaint video for JB (playtesters Maxine, Rahweh, QLU and whoever renders their packs). A text-only video must never reach JB; the renderer review_video_op refuses one.
---
# A complaint video for JB (2026-12-29: JB rejected a car-lot video that was only text)
**The pack** (`review/<short-name>/`): `shot1.png ...` real captures of the game, `say.txt` (one sentence per shot, 165 characters at most, your own words), `info.txt` as before.
**Render it only with the op**, never with your own ffmpeg line:
`review_video_op <pack dir> <out.mp4> --face <your face.png> [--voice <your voice>]` (source `&.widgits/_shared-lib/ops/review_video_op.c`, check only: `--check`; case `review_video`).
It refuses (exit 3): a picture of text, no picture, no face, a sentence too long to read, a silent voice.
**What the op cannot judge, so you do** (and say "not ready" if not):
1. The picture shows the thing you complain about: the place, the object, the state on screen. A car park is not "the truck refuses to drive".
2. Words that were not on the game screen say where they came from ("Game reply, run in a scratch copy").
3. Watch it once through. Frames viewed, sound heard or measured.
4. No real picture possible (the app has no window)? Say so to the Boss in one line and stop. Never draw the text as a picture.
