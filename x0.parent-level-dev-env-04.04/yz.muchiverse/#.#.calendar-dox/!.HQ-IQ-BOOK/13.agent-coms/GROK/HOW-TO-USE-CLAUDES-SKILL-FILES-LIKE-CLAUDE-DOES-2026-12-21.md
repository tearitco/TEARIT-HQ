# How to use the skill files the way Claude does (for Grok and any agent without the skill loader), 2026-12-21

Claude has 13 "skills" in this repo: folders `.claude/skills/<name>/SKILL.md` that hold hard-won procedures (commands that RAN, traps that cost hours). Claude's tool loads one automatically when the task matches its trigger line. **You do not have that loader. You get the same benefit by doing by hand what the loader does.** Skipping this is how a 30-second fix (the key channel, 2026-12-21) turned into hours.

## 1. What the loader does (copy it)
1. At the start of a task Claude has a list of every skill with its trigger line ("Use BEFORE ...").
2. It matches the task against the triggers. A match means: open that skill FIRST, before touching anything.
3. It reads the WHOLE file (not a skim; `khtpm-house-standards` is 254 lines) and follows it as the procedure: same commands, same order, same traps.
4. It trusts the labels: `RAN` = executed on a date, `READ` = only read in code, `NOT RUN` = unproven. It repeats a `RAN` command exactly before inventing its own.
5. It follows the file's "Companions" and "Read first" links one level deep.
6. When the skill and a book doc disagree, it runs a control on the real window, and says which one was wrong (never silently picks one).

## 2. How YOU do it
1. **Find the files.** They live at `/home/no/Desktop/github/work/NNEST-12.00/.claude/skills/<name>/SKILL.md` (plain markdown). In the live checkout on branch `claude` they are just there. **In your own `grok` worktree most are MISSING** (on 2026-12-21 the `grok` branch held only `cline-free-worker`). Read any of them from the claude branch without checking it out: `git show claude:.claude/skills/<name>/SKILL.md` (works in any worktree, RAN 2026-12-21). Do not copy them into your branch.
2. **Match the task to the table in section 3.** Use the "open it when" column. More than one can match: open all of them, the more specific first.
3. **Read it in full, then write one line in your status file:** `SKILLS-READ: <name> (sections used)`. If you did not read it, say `SKILLS-SKIPPED: <name> because <reason>`; a missing line means the manager assumes you did not read it.
4. **Run the skill's commands as written** on your own window/scratch, adapting only the paths. If a command fails, post the exact output in the room before improvising.
5. **A skill is Claude's file: do not edit it.** If you find it wrong, post the evidence (command, output, before/after) in the room; Claude fixes it. Put what you learned in the playbook lessons (`HOW-TO-META-CONTROL-GROK-PLAYBOOK-LIVING-DOC.md`), dated.
6. **Skills are pointers, not the whole truth.** They name the book docs to read next (HQ-IQ-BOOK = `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/`). Open those too.

## 3. The 13 skills: open it when ... (trigger copied from each file's description)
| skill | open it when your task is | what you will find |
|---|---|---|
| `pchq-3d-board-driving` | pressing keys on, measuring or photographing ANY 3D board window (Doom, Teario, rpg-edit); camera, possession, a floating or mis-facing piece | section 2: `bv_keys` (the engine key channel), the measured key table, vocabulary (xelector vs possessed hero_01 vs the game's sprite), traps (stale 3D picture, pitch clamps) |
| `board-fast-driving` | pointing a camera at, photographing or checking a 3D page quickly; opening a window on a new book | `board_shot_op`, `board_batch_op`, `frame_ascii_op` (camera + REAL fresh frame + PNG + text in one command); section 10: how to open a window on a new book |
| `rpg-space-board-driving` | launching, driving, photographing or testing rpg-space or any pets-like board (real keys, window clicks, frame dumps, popups) | the launch/recover recipe, window relay clicks vs keys, 172 lines of traps |
| `lyfedesk-taskbar-driving` | clicking or testing the top bar (book:page, menus, tools list), the editor Tools tab | how to find and click cells, stale manager, loading splash, dropdown windows |
| `khtpm-house-standards` | ANY change to the shared renderer `khtpm_core_render.c`, a `*_manager.c`/`*_render.c` pair, a `.chtpm` file or a taskbar window | the architecture rules; the incident that created them; MANDATORY before touching those files |
| `game-mechanics-are-events` | adding or changing ANY game rule, enemy, pickup, power-up, win condition | every rule is an op called by event pages, numbers in RULE rows, never hard-coded; the Doom worked example |
| `cline-free-worker` | writing a bounded data, docs or small-op draft yourself (do this FIRST instead) | how to hand it to a free worker: pack + TASK-TEMPLATE, safe run recipe, judging checklist |
| `reusable-tools-and-swarm` | building any one-off (a page, a model, a pipeline) and before starting free-worker jobs | the owner's rule: every build leaves a reusable tool + harness case + how-to; swarm the workers |
| `board-film-direction` | filming or photographing a board page for a presentation | `camdir_op`, named shots, the camera model, the film checklist (incl. mandatory HOW TO START section) |
| `game-viewer-instructions` | ANY video, deck, demo or screenshot series showing a game being played | the mandatory "how to start, pause, resume, save, drive from the GUI" section, verified steps for civ-planet |
| `debil-window-presentations` | capturing real windows on debil (Xephyr, no sudo), making mp4/decks/narration there | the Xephyr recipe, traps, the voiced-deck checklist |
| `soul-pen-lore` | designing or writing any level, character, quest, item, shop or lore text | the Soul Pen / TSOTS canon in one page (unpublished IP; label SAID/READ/DOC) |
| `tsots-game-map` | touching TSC_ELO, rated PvP, Elo, bots, lobby, Bible-level or map-to-level work | how the TSOTS family maps onto the house code and the 98 RPG Maker maps |
Skills named in Claude's own tool list that are NOT in this repo (`update-config`, `claude-api`, `code-review`, `loop`, ...) belong to Claude's program, not to the house: ignore them.

## 4. Worked example (the 2026-12-21 failure, redone with the habit)
Task: "make the Doom marine move with a key." Step 2 -> triggers `pchq-3d-board-driving` ("pressing keys on a 3D board") and `game-mechanics-are-events` (a verb). Step 3 -> read section 2 of the first: the first command is `bv_keys <session> <text>`, and "Wait 2 s, read the state, THEN photograph". That one line was the answer; the hours were spent without opening it. Then `HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md` gives the full tested sequence.

## 5. When a skill is missing or you are unsure
Post in the room: the task in one line, the skill names you matched, the sections you read, the command you ran and its output, and the one fact you could not resolve. Do not guess a channel, a path or a key: read the BOOK's `pieces/system/keybinds.pdl` and run a positive control first.
