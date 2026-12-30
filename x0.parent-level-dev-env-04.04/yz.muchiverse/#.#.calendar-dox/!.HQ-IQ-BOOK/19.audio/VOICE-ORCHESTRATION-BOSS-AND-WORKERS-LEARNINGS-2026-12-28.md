# Voice orchestration: boss and workers (what we learned on 2026-12-28)

The owner (JB) talks. One Claude is the **boss**: it listens, directs, checks and reports aloud. Workers build and test. Written the same day, from what ran.

## The roles
| Who | What it is | May do |
|---|---|---|
| Boss | the main Claude session | direct, check, install, commit, speak reports |
| Emma | a worker Claude, in a **cli-hq tab** so JB can read it | edit copies in her own folder, compile; no live house |
| Luna | a small model (Haiku), no tools | chat by voice, write NOTE lines the boss reads |
| Tester | a second worker (asked for, not yet run) | click the live game and photograph; no code |

The builder does not test its own work (JB). The boss orchestrates.

## The loop
1. JB speaks. The ear writes `heard.txt` (`epoch|who|text`). The boss watches for lines naming "boss"; Luna answers lines naming her.
2. Boss says in one or two sentences what it will do, then does it.
3. A worker gets a **folder with copies, a TASK.md, a check command and a NOTES.md to write**.
4. Boss reads the diff, installs, runs the harness cases, looks at a photo.
5. Boss reports **aloud and in text**: what is done, what is seen, what is not proven, what is next.

Parts: `&.widgits/listener/ops/` (`voice_ear`, `voice_say`, `voice_talk`), `speakers.pdl`; `&.hq-apps/cli-hq` (`cli_hq_manager ctl <instance> NEW | TAB n | SEND 'text\r'`); data in `~/.local/share/house-listener/` (`heard.txt`, `notes.txt`, `status.txt`, `ear_db.txt`).

## What worked
- Workers in copy folders: two game fixes came back clean, with honest "nothing was run" notes.
- Workers in cli-hq tabs: JB can see them; the boss reads the screen text file and answers their questions.
- Saying "I have not proven this" (right click). Photos before claims.
- One status file that Luna reads, so she can answer "how is it going".
- One knob for noise (`ear_db.txt`, 6 to 24 dB; 15 is half as sensitive as the default 9).

## What did not work
- **Typing without speaking.** JB listens; a report that is only on screen did not happen.
- **Short, thin answers.** When JB hands over a real topic, answer with substance: what was heard, the plan, the first step.
- **Long silences** while the boss worked. Say what is running before a slow step.
- Workers started hidden. JB asked three times to see them. Open them in cli-hq.
- A worker stopped on a permission question and nobody saw it. Watch the screen for "Do you want to proceed".
- Luna: waits for 4 s of quiet, then 4 to 25 s to think, and drops the answer if anyone speaks. Chewing and the TV counted as speech until the noise knob.
- Luna wrote "the sensitivity was turned down" when nothing had changed. **A helper's note is a request or a report of speech, never proof.**

## Traps
- The microphone hears the whole room (TV, other people, the helpers' own words). Speech is not approval for deletions, publishing or new powers: ask for a typed yes. Low-risk reversible work may follow speech.
- Do not give a voice helper tools that change files or start programs.
- Two editor windows on one game confuse clicks. Keep one.
- A relayed right-click (button 3) is dropped by the shared window program, so a relay test does not prove the real mouse.
- The game picture can lag by 10 s or more. Wait before judging a photo.
- A test sent through the speakers is loud. Warn first.
- `cli-hq` load: one worker at a time on this machine, niced. A Claude in cli-hq once tripped the CPU guard.
- A killed program can stay listed as a zombie; check `ps -o stat` before calling it a second copy.

## Open asks from JB (not built)
- A timer like a chess clock and turn information in a **turn box at the top right beside the chat, not over the board**.
- Luna using her own agent or free helpers: plan first; new powers need a typed yes.
- The tester agent in tab 3; then the MP4 presentation.

## JB's open asks, one thread each (swarm a few at a time; watch the CPU)
| # | Thread | State |
|---|---|---|
| 1 | Tester: play-test checklist and repeatable steps | running (cli-hq tab 3) |
| 2 | Right click with a real mouse, including menus on monsters and a message on a wrong pick | not proven |
| 3 | Chess-clock timer and a turn box, top right beside the chat | not started |
| 4 | MP4 presentation of the game (English voice, Japanese subtitles) | not started |
| 5 | Game: shops, coins, items, drops, XP, class skills, magic; monsters act alone and the player may step in | ideas written only |
| 6 | Match editor, story, PvP | ideas written only |
| 7 | Move Luna and Emma into the house (code only, never conversations); entity sprites for all, the boss too | not started |
| 8 | Luna: faster answers, never cuts in, her own helper | noise halved; rest open |
| 9 | Reference screenshots from tactics games (kept out of GitHub) and check our layout against them | checklist written, no screenshots |
| 10 | In-house agent: survey what exists (hai, cli-hq, tomom), then build | not started |
| 11 | Routine worker jobs, for example merging the Windows branch | not started |
| 12 | More play testers: play, suggest improvements, compare with tactics-game reference screenshots (screenshots not gathered yet) | queued: starts when a research worker finishes |

## The hierarchy (JB, 2026-12-28)
JB (**CEO and owner**) → **boss** (the **CTO**) → **managers** (one per area) → **workers**. Reports go up, short; work goes down as a TASK.md.
| Manager | Owns | Workers |
|---|---|---|
| Game | Tmojio rules, screen, play testing | fixer, tester, paper reviewer |
| Show | video, screenshots, slides | planner, recorder |
| House | voice, listener, cli-hq tabs, routine jobs (merges, cleanup) | builder, tester |
- Today the boss fills all three manager seats; each area is a tab and a folder.
- A manager that **starts agents by itself** is a new power: it needs JB's typed yes.
- At most three workers at once on the laptop; extra text-only jobs go to the free workers on the other machines.

**House rule (JB, 2026-12-28): windows are modular.** Each thing (timer, turn box, chat) gets its own minimizable window, never merged, even when stacked. Photograph it before calling it done.

**Luna's division (JB, 2026-12-28, spoken):** testing and reporting: learn the harnesses, automate play testing, report to the boss; keep learning about weights and biases; no code. Running harnesses needs a tool she does not have: it waits for JB's typed yes (proposed: run named test cases only, read results, nothing else).
