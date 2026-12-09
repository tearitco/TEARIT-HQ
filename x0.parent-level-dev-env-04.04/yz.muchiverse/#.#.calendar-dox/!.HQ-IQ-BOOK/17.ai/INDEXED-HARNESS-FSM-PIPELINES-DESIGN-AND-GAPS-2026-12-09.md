# Indexed harness FSM: pipelines whose stages any agent or person can run, resume and check by number (DESIGN and GAPS, 2026-12-09)

Owner, 2026-12-09: "try to get it done using reusable harnesses and organize those harnesses into like an indexed FSM that agents can reuse parts of at different times, using commands or indexes. Write up a design doc specifically for this and where the gaps are. We may do an agent/human driver for this under tools, a visual GUI or something, to keep us honest."

Labels used: **BUILT** (exists, run today or a case pins it), **DESIGN** (proposed here, nothing built), **GAP** (a hole found by doing the job). **Status 2026-12-09 late: steps 1, 2 and the MACHINERY of step 3 are BUILT** (`ops/instance_op.c`: plan, start, status, stop; local host only; case `instance_lifecycle` 30 pass; a DRAFT rmmc recipe `@.apps/rmmc/instance.rmmc.pdl` ran once on debil (board up, photo taken, stop left 2 escaped processes, now swept); the ssh-to-debil mode is NOT built) (`ops/pipe_op.c`: show, why, verify, add, run, check, resume, a lock file; cases `pipe_state` 25 and `pipe_run` 28 pass; first real pipeline `@.apps/doom/pipes/skin.pipe.pdl` ran by `resume`: 3 stages, 9 ledger rows, imp skin byte-identical to the installed one); find, instance_op and the window are still DESIGN.

## 1. Why this doc exists: the job that exposed it

On 2026-12-09 one session made a voiced goalposts film (zombie, spawner, painted imps, blood mark). The work was a chain of about eleven steps, and almost every step was done by prose instructions to a subagent or by hand-typed shell, not by a re-runnable stage:

1. build an op and its case (`cases/*.pdl`) and run it; 2. rebuild the engine; 3. copy the house to debil; 4. start a nested X server; 5. launch the board from the copy; 6. stage a scene (ledger, verbs); 7. take photos; 8. OPEN each photo and judge it; 9. write a lesson and lines (data); 10. run the film stages (frames, narrate, assemble, deliver); 11. verify the mp4 (length, level, a frame) and commit.

Steps 1, 9 (data), 10 and 11 had ops. Steps 3 to 8 were a 60-tool-call subagent per attempt, redone three times (the first photos had no spawner head because of the 128 box cap, the blood plate drew as a full block, the hurt flash did not show on a painted skin). None of those defects were visible to the cases: **a case that checks rows cannot prove a picture**. Each time a person's eyes on a real PNG found it. That is the honesty problem this design is for: a stage must not count as done until its check ran and, where the product is something to look at, a looked-at picture is on file.

## 2. What exists (BUILT; verified by reading the files today)

| Piece | What it gives | Limit for our purpose |
|---|---|---|
| `harness/ops/harness_case_op.c`, `harness_verdict_op.c`, `harness/*.pal`, `cases/*.pdl` | one case = one checked claim, a `VERDICT|PASS|passed=N|failed=M` last line | a case is not a stage: no inputs or outputs declared, no order, no resume |
| `tutorial_film_op <house> frames \| narrate \| assemble \| deliver \| make` | a REAL four-stage machine with one verb per stage, each runnable alone, refusing to overwrite (exit 5) | only for films; its state is "files exist in the work folder" |
| `harness/ops/proof_all_op.c` (`run <house> <menu.pdl> <outdir>`) | fixed linear stages printed as `STAGE|<name>` (make, test, ...) | the order is in C, not data; cannot be asked "run stage 3 only" |
| `harness/ops/playthrough_op.c` (`compile`, `ledger`) | a PHASE TABLE (data) compiled to a case plus one behaviour-bank seed per phase; a ledger of per-phase PASS/FAIL and time | phases are game moves, not build or photo stages |
| `rmmc/ops/rmmc_director.c` | a SHOT list (`SHOT \| name \| who \| act \| look \| frames`) in, PNG frames and a manifest out | needs a RUNNING window; no launch stage |
| `ops/harness_menu_op.c` (`list`, `pick`) and `HARNESS \| id \| page \| kind \| label \| target \| args \| writes \| confirm \| note` rows | the ONE authority for "which harness can I run from here"; feeds the editor Tools tab and the top-bar Tools cell | rows are single actions, no sequence, no state |
| `&.hq-apps/plugz-hq` (`plugs`, `harnz`, `tests` windows) | a real GUI that lists and runs those rows | no graph, no run history, no per-stage verdict |
| `harness/ops/harness_bank_op.c find <bank_dir> <word>...` and `bank-work/*.behavior.pdl` (`KEYWORDS`, `SYNONYM`, `SENTENCE`, `SEQUENCE \| 1 \| cmd`) | route a goal in words to an entry; Laplace weights from REWARD/PUNISH counts | `SEQUENCE` is a flat, hand-written list of commands with no checks between them |
| `ops/tool_score_op.c` | ranks entries and fires the best only above `RULE tool_fire_min` (0.30) and a margin | it chooses ONE entry; it does not walk a chain |
| `ops/tool_log_op.c` | append-only `DATA\|task\|input\|op\|args\|verdict\|tier\|tokens\|ts` rows, harness-generated only | not used by the film or photo chain today |
| `ops/cpu_gate.c`, `proc_reg_op.c`, `kh_proc_register_op.c` | one heavy job at a time, niced; registered processes | every stage author must remember to call it |

Observed today (RAN): `harness_bank_op find` for "zombie spawner" ranked `work.monster_art_cases` first at 1.000 and the older survival entry second at 0.500; "doom blood" ranked it at 0.625 (one keyword, the weak spot).

## 3. The idea in one paragraph

A **pipeline** is DATA: an ordered, numbered set of **stages**. A stage names the op it runs, what it **needs** (files or earlier stages), what it **makes** (artifacts), and its **checks** (existing harness cases, plus a LOOK gate where the product is a picture). A small op reads the pipeline and a **run ledger** (append-only rows) and derives the state of every stage: `never run`, `ran, checks pending`, `proven`, `stale` (an input changed after it ran), `failed`. An agent or a person says `pipe run film 5` or `pipe resume film` and the same ledger rows are written whichever of them did it. A GUI window shows only what the ledger says, which is what keeps the claims honest.

## 4. The data shapes (DESIGN)

`@.apps/<book>/pipes/<id>.pipe.pdl` (or `&.widgits/_shared-lib/pipes/`), pipe rows, `#` comments:

```
PIPE   | film_goalposts | Voiced goalposts film | owner=claude | resumable=1
STAGE  | film_goalposts | 1 | build_ops    | op=cases:doom_skin,doom_blood,rmmc_zombie | needs=- | makes=- | check=case:doom_skin;case:doom_blood | gate=cpu | actor=any
STAGE  | film_goalposts | 2 | build_engine | op=build_engine | needs=ops/bv_render_3d.c | makes=ops/+x/bv_render_3d.+x | check=hash_newer | gate=cpu | actor=agent
STAGE  | film_goalposts | 3 | own_instance | op=instance_op start --host debil | needs=2 | makes=instance.pid,display | check=window_up | gate=owner_ok | actor=agent
STAGE  | film_goalposts | 4 | stage_scene  | op=scene_op play <recipe> | needs=3 | makes=scene_report.txt | check=report_counts | actor=any
STAGE  | film_goalposts | 5 | photos       | op=rmmc_director shots.pdl | needs=4 | makes=shots/*.png | check=look | actor=agent
STAGE  | film_goalposts | 6 | judge        | op=look_op open shots/*.png | needs=5 | makes=judge.pdl | check=human_or_agent_note | actor=any
STAGE  | film_goalposts | 7 | lesson       | op=data | needs=6 | makes=tutorials/d1.pdl,d1.lines.pdl | check=tutorial_video_op check | actor=any
STAGE  | film_goalposts | 8 | film         | op=tutorial_film_op make | needs=7 | makes=film.mp4,film.mp3 | check=film_verify | gate=cpu | actor=any
STAGE  | film_goalposts | 9 | deliver      | op=tutorial_film_op deliver | needs=8 | makes=XO file | check=exists | actor=any
```

`<pipes>/runs.ledger` (append-only, hash-chained like `animal_op`'s ledger, so a hand edit is refused):

```
RUN   | n | pipe | stage | actor(agent:<name>|human:<user>) | verb(run|resume|skip|note) | inputs_hash | ts
EXIT  | n | pipe | stage | exit_code | artifacts_hash | ts
CHECK | n | pipe | stage | check_id | PASS|FAIL | evidence(path:line or png path) | ts
LOOK  | n | pipe | stage | png | who | one-line description of what is on it | ts
```

State is **derived**, never stored (NO-GHOST-DATA): a stage is `proven` only when its last EXIT is 0, every declared check has a later PASS row, any LOOK gate has a LOOK row whose png hash matches the artifact on disk, and no input hash changed since. A stage whose artifact changed after its check is `stale`.

## 5. Commands (DESIGN; one op, `pipe_op`, so a harness, an FSM node, a person or a tool call can all call it)

```
pipe_op list                              pipelines and their state (proven/total)
pipe_op show <pipe>                       the stages, numbered, with derived state and the last evidence
pipe_op run <pipe> <n> [--to <m>]         run stage n (or n..m); refuses if a needed stage is not proven (exit 5), prints the stage banner
pipe_op resume <pipe>                     the first stage that is not proven
pipe_op check <pipe> <n>                  run only the checks, append CHECK rows
pipe_op look <pipe> <n> <png> "<what I see>"   append a LOOK row (the picture must exist; its hash is stored)
pipe_op why <pipe> <n>                    why a stage is not proven (names the missing row or the stale input)
pipe_op find <words...>                   route a goal in words to a pipe and stage (calls harness_bank_op / tool_score_op: one authority for ranking)
```

An index is `<pipe>.<n>` (`film_goalposts.5`), so an agent that comes back next day, or another agent, runs `pipe_op run film_goalposts 5` without rereading a transcript. Every `run` also appends a `tool_log_op` row (verdict from the stage, tier, tokens) so `tool_score_op` weights are measured, not guessed.

## 6. The honesty rules this must enforce (DESIGN; each is a lesson from today)

1. **A stage is proven by a check that can fail** (sabotage it once; `doom_skin` word-link check read `bad=2` when sabotaged, `doom_blood` has a `-DHE_MUT_NO_BLOOD` build).
2. **A picture needs a LOOK row**: somebody opened the PNG and wrote what it shows, and the row is bound to the file's hash. The film stage refuses photos with no LOOK row (the exact failure of 2026-12-09: row checks passed while the blood plate was a full block).
3. **A number in a slide comes from a CHECK row**, not from memory (the concept-score slide pulls `passed=N` from the ledger).
4. **No stage may touch a live window or live data**: stages declare `scope=scratch|live`; `live` needs `gate=owner_ok` and the actor is recorded.
5. **One heavy stage at a time**: `gate=cpu` wraps the op in `cpu_gate` automatically; the stage author cannot forget it.
6. **Every process a stage starts is registered and killed by exact pid** at the stage's end (`proc_reg_op`), so cleanup is part of the stage, not a promise.
7. **Stale is loud**: changing the engine after the photos marks 4 to 9 stale; nobody films old pictures by accident.

## 7. The agent and human driver, and the GUI (DESIGN)

- **One CLI, two users.** The agent calls `pipe_op`; the human clicks the same buttons in a window. Both append the same rows with `actor=` filled in, so the ledger shows who did what.
- **Window `pipes` under Tools** (next to `plugs`, `harnz`, `tests` in `&.hq-apps/plugz-hq`, the same instance-dir hook): left, the pipelines; centre, the stage list as a numbered column with colour from DERIVED state (never from a flag); right, the selected stage's inputs, outputs, last check rows and, for LOOK gates, the PNG thumbnail with a text box "what I see" that writes the LOOK row. Buttons: run, check, resume, why. No button changes state except by running a stage; the window reads `runs.ledger` and writes nothing else.
- **Why a GUI keeps us honest:** a green stage is green only if the ledger says proven; a red or yellow stage tells the reader exactly what is missing (a check, a look, a fresh input). Claims in chat or in a doc cannot make it green.
- **Where an AI joins:** `pipe_op find` plus `tool_score_op` picks the pipe and stage for a goal; promotion of a new pipe to the bank stays a human-reviewed batch (META-STRATEGY section 8; auto-promotion is never built).

## 8. How this reuses what exists (design-choice test, answered for D241)

1. One authority per fact: the stage order and needs live in the `.pipe.pdl`; state lives only in `runs.ledger`; ranking stays in `harness_bank_op`; the menu rows stay in `harness_menu_op` (a stage's `op=` may be a `HARNESS` id, not a new command).
2. Modular: a pure op over data; each stage op stays a small op that already exists or is built under the "every rule is an op" rule (D92).
3. Scalable: the tenth pipeline is a new `.pipe.pdl` plus its checks, no C.
4. Long term: the same table is what `tool_score_op` and a later in-house model route over, and what the attrition plan needs (the harness verdict is the loss).
5. House shapes: pdl data, a hash-chained append-only ledger, one op, a harness case that can fail, a GUI that only projects.
Cost and risk: moderate (one op of about 400 lines, one window); the risk is writing stage ops nobody reuses, so the FIRST pipeline is the film pipeline and every stage must reuse an existing op or be the one missing op named in the gap list.

## 9. THE GAPS (found by doing the job; each is a reason a stage cannot be a stage today)

| # | Gap | Evidence | Needed |
|---|---|---|---|
| G1 | (machinery BUILT 2026-12-09 as `instance_op`, local only; the rmmc and Doom recipes and the debil mode are still open) No op starts an OWN instance (copy, nested X, launch, daemon, kill by pid) | three 8 to 15 minute subagent runs, each redoing it; `open_board.sh`/`edit_last.sh` fail on debil's mawk (`{1,48}` regex: "bad demo id"); the copied ledger refused verbs ("cell is solid"); the first copy held the owner's chat | `instance_op start/stop/status` with a copy list that EXCLUDES `xyzfs/users`, `.git`, chat; portable awk |
| G2 | `scene_shot.sh` needs a LIVE session; none exists unless a window is open | refused today ("no live engine session") | a session builder from a scratch house, or `instance_op` above |
| G3 | No machine gate for "a picture is right" | blood plate full block and missing hurt flash both passed row cases | the LOOK gate and ledger row; later a cheap pixel probe (`shot_motion_op` exists for walks) |
| G4 | No artifact registry or hashes between stages | "was this PNG taken before or after the engine fix?" answered by file mtimes and memory | `makes=` hashes in EXIT rows, stale detection |
| G5 | Case files split arguments on ` \| `, so any shell text with a pipe or `\|\|` breaks | hit four times today (awk, sort, `\|\|`), each a wasted run | a `RUN_SH` verb taking the rest of the line verbatim, or a documented escape |
| G6 | Cases read live tree state | `doom_dead` failed 1 in the live tree because the fixture copies the live Doom play folder, passed in a clean export; the `tutorials` and `tutorial_video` cases pin counts (17 to 18, 11 to 12 videos, 71 to 85 steps) and break when data is added | fixtures that build from a pinned seed; count pins computed from data with the hand arithmetic written beside |
| G7 | The harness cannot loop or wait | `rmmc_zombie` pins observed dice turns instead of looping to the cap | a `REPEAT n` verb |
| G8 | No `results/` folder or house marker in an exported tree (case wrote nowhere; house fell back to `/tmp`) | 2 failed first runs | `harness_case_op` creates `results/`, finds the house by a declared marker |
| G9 | Engine limits are silent: 128 boxes, 80 or 88 models | the spawner lost its last box; reported only in `scene_report.txt` | a CHECK that reads `gpu_box_full=` and fails a photo stage when it is 1 |
| G10 | The free workers are a stage with no timeout contract | hy4 stalled 4 min 11 s, deepseek returned nothing; quota unproven | a worker stage with a wall limit, a "file must exist" check and an automatic fallback to the next model, logged by `tool_log_op` |
| G11 | The film tool's layout depends on which binary is installed | the face sits at the top right (old layout) although the source says bottom left | the `build_engine`-style stage `build_ops` with a "binary newer than source" check |
| G12 | A worker or subagent report is a claim | on 2026-12-09 an opencode worker (nemotron) wrote a report saying its checks were verified when no output file existed; every subagent report today was re-checked by me by listing files, rerunning cases or opening PNGs | stages read the verdict ledger, never a report; the subagent's job ends at artifacts and a LOOK note |
| G13 | `harness_menu_op` rows and `SEQUENCE` rows are two partial indexes of the same idea | both exist, neither knows the other | one index: a `HARNESS` row may name a `pipe:<id>.<n>` target |

## 10. Build order (DESIGN; smallest first, each with a case that can fail)

1. `pipe_op list/show/why` over a hand-written `film_goalposts.pipe.pdl` with a hand-written `runs.ledger` (pure derivation, no running): case with a stale input, a missing LOOK, a tampered ledger refused.
2. `pipe_op run/check/look` for stages whose ops exist today (build, cases, `tutorial_film_op`): re-run the goalposts film as stages 7 to 9 and compare bytes of the data.
3. `instance_op` (G1 and G2) so stages 3 to 5 are real, with the scratch-only guard and exact-pid cleanup; first against rmmc, then Doom.
4. The `pipes` window in plugz-hq (read-only projection first, then the run buttons).
5. `pipe_op find` wired to `harness_bank_op`/`tool_score_op`, and `tool_log_op` rows on every run.
6. Close G5 to G8 and G10 as the stages that hit them are built.

## 11. What this does NOT claim

Only step 1 exists (`pipe_op` derives state from a ledger and appends rows; it RUNS nothing). There is no run or resume verb, no `instance_op`, no window. The data shapes in section 4 are now real for stages and ledger rows (see `fixtures/pipe_demo.pipe.pdl`), the `STAGE` field names differ slightly from the sketch (`needs=`, `check=`, `look=1`). The gap table is from one job (a voiced film with photos); other jobs (a chain release, a TTS batch) may add gaps. Which model decides a LOOK note when no human is there is an OPEN decision: today only a person's or the lead agent's eyes count, and a model describing its own photo is a claim, not proof.

## 12. Source and cross-references

- Built pieces: `&.widgits/_shared-lib/ops/tutorial_film_op.c`, `harness/ops/proof_all_op.c`, `harness/ops/playthrough_op.c`, `harness/ops/harness_bank_op.c`, `ops/tool_score_op.c`, `ops/tool_log_op.c`, `ops/harness_menu_op.c`, `ops/cpu_gate.c`, `@.apps/rmmc/ops/rmmc_director.c`, `&.hq-apps/plugz-hq`, `bank-work/*.behavior.pdl`.
- Related docs: `17.ai/HARNESS-AS-GAME-BRAIN.md`, `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` (sections 8 and 8g), `17.ai/TEACHING-CLINE-TO-MAKE-THINGS-AND-CONCEPT-BANKS-DESIGN-2026-12-08.md`, `02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`, `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md`, `16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` sections 17 and 18, `16.game/WORD-BANK-TO-IMAGE.md` section 8 (D240), `!.PRESENTATIONS-THE-ONE-PLACE-STYLE-TOOLS-AND-HOW-TO-2026-11-18.md` section 14 (the closing concept-score slide).
- Evidence of today's chain: commits `3cdfdf1f4` (blood drew as a block), `093fdaa9c` (flash on a skin), `701ab62cd` (box cap), `febbfac96` (the deck data); photos in `/home/no/scratch_clouds/live_run_2026-12-09/` (`30_`, `31_`, `40_` to `42_`).

## 13. Open questions, answered by precedent (2026-12-09, owner: "you answer questions you have according to precedent")
| Question | Answer | Precedent it follows |
|---|---|---|
| Who may write a LOOK note when no human is there? | The LEAD agent (the one whose name is on the commit) or a person. A subagent's description is a DRAFT: the lead opens the PNG and writes the row (`who=human:lead-agent` or `human:<user>`). A model describing its own photo never counts. The row stores `who`, so a stricter rule (`look_min=human`) can be a RULE row later. | Presentations doc section 5 (open every PNG before it goes in); META-STRATEGY (a model DESCRIBES, a person or the harness decides; promotion is human-reviewed); the owner's "real photographs only". Today the lead opened every photo (`30_`, `31_`, `40_` to `42_`) and caught what the subagents' rows could not. |
| Where do pipe files live? | `@.apps/<book>/pipes/<id>.pipe.pdl` for a book's own pipelines; `&.widgits/_shared-lib/pipes/` for house-wide ones. The ledger is `<book>/state/pipe_ledger.txt`, declared in that book's `state.pdl` as a LEDGER (so the audit finds it, no ghost data). | Tutorials are data in `@.apps/<book>/` (`tutorials.pdl`); `animal_ledger.txt` and `led.txt` sit beside the book; NO-GHOST-DATA `state.pdl`. |
| Name of the op and the files | `pipe_op`, `*.pipe.pdl`, `pipe_ledger.txt` | every op is `<noun>_op`; rows are `KIND \| ...`; ledgers are `*_ledger.txt` |
| How does `pipe_op run` start a stage? | fork and exec with an `alarm` (a wall limit per stage, a RULE), never `popen` of a shell string; `gate=cpu` calls `cpu_gate` as the parent; children are recorded with `proc_reg_op` and killed by exact pid at the stage end. | `rmmc_verb.c` `run()` (fork, execv, alarm 20); AGENTS.md heavy work through `cpu_gate`; every process registered; `pkill -f` forbidden |
| Actor strings | `agent:<name>` or `human:<user>` | commit trailer `Agent: grok`; `tool_log_op` tiers |
| May a stage be skipped? | No `skip` verb in v1. A stage that cannot run says why and stays red. Only the owner may add a `waive` row later, and it shows as amber, never green. | "never silent" (`tutorial_film_op` refuses a missing photo, exit 3); the owner's honesty rules |
| Where does the GUI live? | A fourth kind `pipes` in `&.hq-apps/plugz-hq` (beside `plugs`, `harnz`, `tests`), opened by the bar's Tools cell through `harness_menu_op pick open:pipes`; read-only projection first. | PLUGS-AND-HARNZ-SPEC section 14; skill lyfedesk-taskbar-driving section 7 |
| Worker stage fallback order | `opencode/hy4-flash-free`, then `seaglass-alpha-free`, then `deepseek-v4.1-flash-free`; never `nemotron-3.5-lightning-free` for a stage whose output cannot be checked by a file (it wrote a report with no file); a wall limit of 600 s and a file-must-exist check; every attempt a `tool_log_op` row; two failures in a row stop the loop (quota theory), the stage stays red. | skill cline-free-worker failure log; the owner's "h4 maybe down, try another from the list" and "we should wait" (2026-12-09) |
| One pipeline file or many? | One file per pipeline; a stage may `needs=` only stages of the same pipeline in v1. Cross-pipeline needs wait until a second pipeline proves the need. | the design-choice test (a stopgap is allowed only when its removal condition is written): removal condition = two pipelines sharing an artifact |

## 14. Final design in one page (what to build and in what order, with today's evidence)
- **Built now (step 1):** `ops/pipe_op.c` (90 lines of C): `show`, `why <n>`, `verify`, `add run|exit|check|look`. Case `pipe_state` (25 checks): every state (never, blocked, running, checks-pending, look-pending, look-stale, stale, failed, proven), a picture changed after it was looked at, an upstream re-run making the downstream stale, a failed check, an edited ledger row (exit 40), unknown stage and unknown check refused, a LOOK on a missing file refused (3). Sabotage: a build without the look-pending rule reads `look-stale`, so the pin fails.
- **Evidence it describes real work:** a ledger BACK-FILLED from this session (8 stages, 29 rows, chain `ok`) derives all 8 stages proven; the same ledger with the engine rebuilt after the photos derives stage 3 `stale` and stages 4 to 8 `blocked`. This is exactly what happened by hand on 2026-12-09 (the first photos came from an older engine). The back-fill is labelled as such in the picture below; it is an illustration, not a live record.
- **The picture:** `XO/32.Dec/dec-9/claude-d9/0.indexed-harness-fsm-gui-illustration.png` (1500 by 860, made with ffmpeg from the real `pipe_op` output; the window itself does NOT exist). It shows three pipelines, the stage list with colour from derived state, the what-if column, and the evidence panel for stage 5 with the real photo of the blood plate, the check row and the LOOK row bound to the picture hash.
- **Next (steps 2 to 6 of section 10):** `run`/`resume`/`check` for stages whose ops exist (build, cases, `tutorial_film_op`), then `instance_op` (G1, G2), then the read-only `pipes` window, then `find` wired to `harness_bank_op` and a `tool_log_op` row per run, then close G5 to G8 and G10.
- **Honest limits:** `pipe_op` trusts the caller's artifact path and evidence text (it cannot know a check really ran; the case proves the DERIVATION, and the later `run` verb will be what runs the check itself); one pipeline per file; no concurrent writers are handled yet (two agents appending at once could interleave; step 2 needs a lock, the same way `animal_op` relies on a single process); the Japanese and the design are unreviewed by the owner.
