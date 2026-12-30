# hai-voice: how JB and the house work by voice (2026-12-30)
Skill: `voice-orchestration`. This page is what one long session taught.

## Speaking
- JB does not read the terminal: every answer is **spoken**, then a short note on screen.
- Boss: `voice_say --fast --as boss --voice boss` (speakers.pdl: Lucky's voice 8 semitones down, JB "good perfect voice"). Always `--as <name>` or nothing appears in the chat.
- One short line at a time. Queued lines arrive late and confuse.
- The chat row is written with the first piece that really plays (voice_say.c).
- Heard speech is not approval: deletes, publishing, spending and new access need typed words.

## The loop
1. JB says it. 2. Read what already exists (skill, verb, op) before building. 3. Do it, or hand it to a named helper with a written task file. 4. Check it on a fresh run. 5. Report aloud, including what is not done or not checked.

## Helpers and channels
- Tasks are files; results are files. There is no delivery receipt: check `done`, the log, the commit.
- A shift that says "already running" did not start yours: queue behind its lock.
- King: idle watch `TASK-hobby.md` runs the game loop (one fault, one failing check, fix, LOOP.md line).
- Playtest videos: `review_video_op` refuses text pictures, no face, no voice.
- Heavy work is never on the laptop: Windows box WSL (`jbro8@10.0.0.16`), jb desktop. Skill `cpu-footprint-hygiene`.

## Driving menus (agents)
Name, never number (`relay_drive press label:`). Known gap: it takes the first partial match; refusing two matches is **not built**.

## Mistakes to not repeat
Paused living loops; hand-set busy lights; repeated a claim without checking ("stray brackets"); started a build on a loaded laptop (guard closed JB's Chrome).

## Who writes the code (JB 2026-12-30)
Free workers first. If they fail, a Haiku subagent. Only if both fail, the Boss. The job runner `oc_job_op` falls back to Haiku by itself and judges it with the same script. Make a reusable tool, not a one-off.
