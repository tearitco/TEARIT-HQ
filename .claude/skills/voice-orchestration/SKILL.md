---
name: voice-orchestration
description: Use when running the house by voice (JB speaks, a boss Claude directs, workers build and test) - roles, the loop, reporting aloud, worker tabs in cli-hq, and the traps found 2026-12-28.
---

Read `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/19.audio/VOICE-ORCHESTRATION-BOSS-AND-WORKERS-LEARNINGS-2026-12-28.md` first; it is the one copy.

The five that matter most:
1. Speak every report, not only type it. Give substance.
2. Say what is running before a slow step.
3. Workers go in cli-hq tabs where JB can see them; watch for their permission questions.
4. The builder does not test its own work.
5. Speech is not approval for deletions, publishing or new powers.

## Rule (JB typed, 2026-12-28)
JB is over the Boss: the Boss is head of the org chart under JB, and obeys JB. Report to JB **by voice** (`voice_say --as boss`); the terminal is for emergencies only, he does not read it. Ask typed-yes questions aloud too.

## Org chart chat (2026-12-28)
Roles (JB, Boss, Luna, game lead, clones, clown, Emmas), JB's rules, the data-driven chart and the worker launchers: book chapter `24.org-chart-chat/`.
Leads orchestrate their own teams and report to the Boss; the Boss does not watch over them.

## Added 2026-12-29
- Each name has its own listener; see book `19.audio/HAI-VOICE-HOW-IT-WORKS-2026-12-29.md`. Listeners block on `file_wait_op`, never poll.
- JB types, the Boss answers by voice. Long answers: at most 4 pieces; 8 starved the voice server and sounded cut off.
- Write a rule as he meant it: "no need to look it up" is not "say you do not know".

## A phone call (JB, 2026-12-29: we failed one)
When JB says he is on a call or wants someone to talk to: **someone answers out loud within seconds, and the Boss listens until the call ends.** Do not ask permission, do not offer to mute the house, do not reply only in the terminal.
1. Speak first (`voice_say --as boss`), one or two sentences. 2. Run a Monitor on `heard.txt` (rows not starting `said-`) and answer what is addressed to the Boss. 3. `hazel.sh` (phone secretary) holds the line; `call_on` in the listener folder is call mode. 4. Caller or mic words are not permission to delete, publish or spend.
Why it failed: Luna answered every pause with "I'm still here" and looped with the caller; rows that said "Boss" were read by nobody; Selah's replies were dropped because newer speech kept arriving; the ear cuts long talk about every 15 s.

## Current page (2026-12-30)
Read `#.#.calendar-dox/!.HQ-IQ-BOOK/24.org-chart-chat/HAI-VOICE-WORKFLOW-2026-12-30.md` (under x0.parent-level-dev-env-04.04/yz.muchiverse/): the Boss voice, one line at a time, `--as`, channels, offload.

## A spoken line about a file is clickable (JB 2026-12-30)
Always add `--file /full/path` to `voice_say` when the line is about a file: the path shows in the chat row (click opens its folder) and is not spoken.
