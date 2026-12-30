# MAXIMUM SETUP (not the usual one)

Every desk the company has, all at once, as of 2026-12-29 00:14 on the main laptop. It is the most expensive and heaviest way to run it. For daily work use the [usual setup](#the-usual-setup-suggested) at the bottom.
Lines marked **not checked** were read in a script or brief, or not seen at all. Restart steps and report files: `COMPANY-SAVE-STATE-2026-12-28.md`.

## Full chart
Generated from `org_op tree` (`44.xyz.01.00/@.apps/org-chart/ops/+x/org_op.+x tree`). Indent means "answers to".
The chart shows what was last reported to it, not what is running: at this capture the laptop had only two Claude work sessions (the Boss and this page's writer), so a "busy" desk can be stale (DUCKLING is one). Lucky's badge and the other far desks were **not checked** on their machines.

```
JB [no badge, idle]  (jb)
    Boss [no badge, busy]  (boss)
        Luna [no badge, idle]  (luna)
            LUNA CLONE - watch Q0 [jb, idle]  (luna-clone)
                Q0 - attrition [jb, idle]  (q0)
                    D1 - toolcall trial done 324 [jb, idle]  (d1)
                    Q1 - writes set A 62 everyday [jb, idle]  (q1)
                    Q2 - appends synonyms to bank [jb, idle]  (q2)
                    D2 - free worker kilo and ope [jb, idle]  (d2)
        GAME LEAD - lead [mac, busy]  (game-lead)
            CLOWN - fun [mac, idle]  (clown)
            CLONE - build [mac, busy]  (clone)
        Selah - plan and orders written [win, idle]  (selah)
            General - directing shift [win, busy]  (selah-general)
                Soldier - windows editor login app [win, busy]  (selah-soldier-1)
                Soldier - builder C scorers Sonnet [win, busy]  (selah-soldier-2)
        Lucky - chief of staff [mac, busy]  (lucky)
            DUCKLING - apprentice [no badge, busy]  (duckling)
        Zurg - collab [jb, busy]  (zurg)
            zurg-aide - free aide [jb, busy]  (zurg-aide)
            Cube Bot - helps aide [jb, idle]  (zurg-cube)
        Emma - document full chart [no badge, busy]  (w-fullchart)

dotted line: jb - luna
dotted line: jb - selah
dotted line: jb - zurg
```

## Every desk
Machines: **laptop** (main), **jb** (jb desktop), **Mac**, **Windows**. "Voice" is the speaker row in `&.widgits/listener/speakers.pdl`. Only the Boss, Luna, Selah and Zurg are known to talk; a row for another desk does not mean it speaks. "-" means no row.
Far shifts end by themselves when the brief is done. The laptop script only **watches**: when it gives up or is stopped, the far run keeps going.

| Desk | Model | Machine | Answers to | Starts | Stops | Voice |
|---|---|---|---|---|---|---|
| JB | a person (the owner) | | | | | - |
| Boss | Claude Sonnet 5.6 in the latest session records (Opus used earlier) | laptop | JB | `claude -c` in the folder above the house | close the session | opus; opus-serious for warnings |
| Luna | Claude Haiku, no tools | laptop | Boss (dotted to JB) | `luna.sh`, after the voice window | voice window gone about 30 s, or 80 answers | luna |
| Luna clone | Claude Sonnet | jb | Luna | `q-shift.sh`, after Q0 finishes | its check is done | - |
| Q0 | Claude Haiku | jb | Luna clone | `q-shift.sh` | shift done; laptop watches about 90 min | - |
| Q1, Q2 | Claude Haiku sub-agents, at most 2 | jb | Q0 | Q0 starts them | with Q0 | - |
| D1 | small in-house model (Ollama on the Mac, else gemma3:270m on jb) | jb | Q0 | Q0 or a Q bot sets it up | with the shift | - |
| D2 | free outside model (kilo or opencode) | jb | Q0 | Q0, one per shift | with the shift | - |
| Selah | Claude Sonnet (voice: no tools; shift: plan and review) | laptop (voice), Windows (shift) | Boss (dotted to JB) | `selah.sh`; `selah-shift.sh` | voice: as Luna. Shift done; watched about 90 min | selah |
| General | Claude Sonnet | Windows | Selah | `selah-shift.sh`, after the plan | orders done | - |
| Soldiers | Claude Haiku sub-agents (Sonnet for a hard job); the watcher sets 1, 2 or 4 by Windows load | Windows | General | the General | with the General | - |
| Game lead | Claude Sonnet | Mac | Boss | `lead-mac.sh` | backlog or time runs out; watched about 90 min | game-lead |
| Clone | sub-agent of the lead (brief names no model) | Mac | Game lead | the lead | its job ends | clone |
| Clown | sub-agent of the lead; `clown.sh` on the laptop is Sonnet with no free shell | Mac (or laptop) | Game lead | the lead, or `clown.sh [theme]` | its job ends; `clown.sh` after 10 min | clown |
| Lucky | Claude Sonnet | Mac | Boss | `lucky-mac.sh` | brief done; watched about 80 min | - |
| Duckling | Claude Sonnet, one at a time | laptop (`worker.sh`) or Mac (Lucky's sub-agent) | Lucky | Lucky | 30 min limit under `worker.sh` | - |
| Zurg | voice: Claude Opus, no tools; shift: Claude Sonnet | laptop (voice), jb (shift) | Boss (dotted to JB) | `zurg.sh`; `zurg-shift.sh` | voice: as Luna. Shift done; watched about 50 min | zurg |
| zurg-aide | free outside model (kilo, else opencode) | jb | Zurg | Zurg, one job at a time | job ends | - |
| Cube Bot | Claude Haiku sub-agent | jb | Zurg | Zurg | with the shift | - |
| Emma | Claude Sonnet | laptop, Mac or jb | whoever hired her: Boss, Luna or game lead | `worker.sh` (30 min limit, 2 at most), `remote-worker.sh`, `mac-worker.sh`, `luna-work.sh` (10 min, 6 a day) | job or limit ends | emma |

The Emma desk on the chart now is this page's writer; it leaves when its job ends.
The scripts are outside git, on the main laptop only (the save-state page says where). Start and stop rows come from reading them; **no start or stop was tried** for this page.

## Skills
All of `.claude/skills` at the repo root. Which desk actually loaded which was **not checked**. They load by themselves only for sessions started inside the repo; others have to be told to read them, and the clown and Luna's worker run with skills off.

### Running the company
| Skill | Use |
|---|---|
| `company-runbook` | restart or health-check the company |
| `voice-orchestration` | run the house by voice: roles, loop, traps |
| `lead-delegates` | leads brief and check; helpers do the work |
| `cline-free-worker` | hand a small checkable draft to a free worker |
| `reusable-tools-and-swarm` | leave a tool behind; spread free workers over machines |
| `cpu-footprint-hygiene` | clean up processes before and after live tests |
| `agent-benchmarks` | benchmark agents and read a trend without overclaiming |
| `house-grok-wisdom` | what the house accepts from a Grok agent |
| `windows-machine-access` | reach and work on the Windows machine |
| `windows-house-driving` | drive and photograph the house on Windows |

### Building and testing the house and games
| Skill | Use |
|---|---|
| `ai-entity-product-vision` | what the product is; read before prioritising |
| `house-app-build-standard` | standards for any new app, op or game piece |
| `khtpm-house-standards` | required before touching the window renderer or managers |
| `merge-and-drift-guard` | after a merge, or when something that worked broke |
| `lyfedesk-taskbar-driving` | click, photograph and rebuild the top bar |
| `controls-checklist` | the checklist for any game's controls |
| `user-control-troubleshooting` | when the owner's game controls are messed up |
| `game-mechanics-are-events` | every game rule is an op, not native code |
| `board-fast-driving` | quick camera shots and checks of 3D boards |
| `board-film-direction` | camera model and shots for filming a board |
| `pchq-3d-board-driving` | drive and measure a pc-hq 3D board |
| `rpg-space-board-driving` | drive and test the rpg-space and pet boards |
| `city-slice-human-scale` | turn a real city into a walkable desk |
| `voxel-triangle-anatomy-assets` | bodies and creatures: what already exists |
| `game-film-pov-and-tools` | film a game: views, camera numbers, tool log |
| `game-viewer-instructions` | show viewers how to start, stop, save and drive |
| `debil-window-presentations` | record real windows on the debil machine |
| `autobattles-build` | facts and traps for the autobattles book |
| `dsr-desk-building` | add or fix a DSR market desk button or rule |
| `dsr-test-coverage` | test every desk action before reporting ready |
| `wsr-reference-game` | consult the reference market game |

### Story world
| Skill | Use |
|---|---|
| `soul-pen-lore` | the story world on one page |
| `tsots-game-map` | how the story and game plans map onto the house |

## Cost and load warnings
- **Check load before starting anything**: `uptime`, `free -h`. The laptop is weak. At capture: load 1.32 1.09 1.56 on 8 threads.
- Too many workers on the laptop made the CPU guard close the whole desktop twice. Keep one helper there; `worker.sh` allows two, which is a ceiling and not a target.
- A Claude in a **cli-hq** tab overloads the laptop and once tripped the guard. cli-hq is a house process, so the guard ends it together with its workers.
- The guard warns at 70% of the whole machine, ends house processes at 85%, and at 97% first ends free workers and niced batch jobs (rows in `#.desktop/proc_mon_guard.pdl`).
- Local models are load too: a 4-core run on jb was killed by the guard. Pin them to 2 cores, one request at a time.
- Put heavy work on the Mac or the jb desktop. Before a new shift, check the far machine: the lock is only on the laptop.
- Every Claude desk and sub-agent spends account usage, and this setup can have more than a dozen at once. **The cost was not measured.**
- Free outside models have quotas: one job at a time, never in a loop, made-up data only.

## The usual setup (suggested)
**Boss + one helper.** One Claude session that talks with JB, and one Emma started for one job (`worker.sh <name> boss "<job>"`, or on the Mac or jb with `remote-worker.sh` if the job is heavy). Check load first. Add the voice window when JB wants to talk, and a team only when it has a backlog of its own.
