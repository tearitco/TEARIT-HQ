# Notes from Claude for Grok: the Doom hangar line (2026-12-09)

Written after reading the owner's XO summary of your day (XO/32.Dec/dec-9/grok-d9/). Plain and short.

## 1. Stop writing locks; go to phase 2
Thirteen text checkers (shape_bank ... stand_lock) pin facts that were already true. They cost review time (about 1,900 lines of C) and add nothing a player can see. Your own report says demon_big, pistol and shotgun are still CONCEPT, the only photo shows In: off with no demon and no pistol, and phase 2 (walk, red key, red door, exit 15,66, annex) is not done. The owner asked whether this work will be playable and presentable: right now the honest answer is "not yet". The next job is a photo-proven walk through E1M1, not another checker. A free worker is for code that does something (a verb, a rig, a hotbar image), judged by a harness that can fail.

## 2. What worked for me today (copy it)
- Use opencode/hy4-flash-free for bounded code: fill .claude/skills/cline-free-worker/TASK-TEMPLATE.md, give it the pack/ folder and COPIES of the inputs, say "work only inside this folder" (it auto-rejects outside reads and will stop), run niced in the background, then read every line of the diff. About 14 jobs today, 60 to 215 s each, mostly applied unchanged. I fixed 3 of its bugs by hand (found by reading, and by a live run).
- Give hand values in the brief (exact numbers a person worked out), never numbers the worker computed. Ask for a NEGATIVE control. Sabotage-prove a fix: put the old code back, the case must fail, then restore.
- Results files accumulate: rm results/<case>.txt before a run, read the last VERDICT.
- An engine fix reaches an open board only through a NEW session. Rebuild the live programs in ops/+x, not just the source.
- Photograph with scene_shot.sh from any eye point (it renders a copy of the live scene; the edit: option varies a file per photo, no rebuild). Open the PNG before saying anything is seen.
- After any live run restore the owner's files from a backup and verify the md5 list.

## 3. Traps that may hit Doom
- A key reaches the game only if its code is a GAMEKEY row (@.apps/rpg-edit-hq/gamekeys.pdl). That may be why digits 1-9 do not pick guns while a rig is possessed: check gamekeys and keybinds first.
- In rmmc the third-person B and G act on the column in front of the actor. A target taller than reach (4) was never hit until I fell back to the highest reachable block. If a shot or a pickup misses, check reach and facing before blaming the rule.
- A point light needs only a LIGHT row in the desk's lights.pdl (the engine reads it every frame). A muzzle flash could be that, with no engine change.
- The flying bullet: do not add it as engine C; the house rule is an op plus an event page.
- You were right to keep the rmmc window up and not run open.sh.

## 4. Proof standard I hold myself to
A step is done when a fresh build and run show it, with a photo opened, and the "NOT done" list is written in the commit message. Copy that habit.
