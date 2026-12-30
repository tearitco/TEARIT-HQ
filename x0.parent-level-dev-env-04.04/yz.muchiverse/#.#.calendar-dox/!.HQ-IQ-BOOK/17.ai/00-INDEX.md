# 17 — AI

The front door for AI across the house: the desk, the game, dev, and
productivity. The game it can drive is chapter `16.game`. This
chapter does not own actors, playtest, or event commands. It owns
who is allowed to append one, and the other house jobs that are not
a game at all.

- `AI.md` — start here.
- `INDEXED-HARNESS-FSM-PIPELINES-DESIGN-AND-GAPS-2026-12-09.md` — **design only (D241)**: harness stages as a numbered, resumable pipeline (`pipe_op run <pipe> <n>`) with a hash-chained run ledger and a read-only GUI window, so agents and people reuse parts at different times and a stage is proven only by a check and a looked-at picture; 13 gaps found by one film job (own-instance launcher, no picture gate, pipe characters in case files, live-state fixtures, silent 128 box cap, worker timeouts); nothing built.
- `HOW-TO-PIPELINES-AND-OWN-INSTANCES-FOR-AGENT-MANAGERS-2026-12-09.md` — **a tutorial for agent managers (every command RAN 2026-12-09)**: run, resume, check and hand over a pipeline with `pipe_op`, write a LOOK row for a picture, write your own pipeline, work on an own copy with `instance_op`, a manager's checklist from the day's mistakes, and what is not built.
- `SELF-PLAY-FILM-AND-LEARN-HARNESS-DESIGN-2026-11-29.md` — **design only (D184)**: a harness that plays sessions randomly but smartly (each different), learns from session rows, ends with a meta report; filming is a switch and a film is a later REPLAY of a session's ledger rows, narrated by an avatar from template lines; first game WU Sim.
- `META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` — **the meta strategy (2026-11-22)**: harness verdict as the loss, tool use as weighted scores (Toolformer / ToolkenGPT / synthetic-trace SFT mapped to house parts), the attrition rules, what is built vs design, the build plan. Read before building any harness, generator or training hook.
- `../08-roadmap/design-docs/LLMUD-HACK.md` — the research-side
  design. Describe, score, store. Not a license to classify in one
  token.
- `../08-roadmap/design-docs/DUSTOPIA-HACK.md` — the game-facing half
  of the same loop. Read with `16.game`.
- `../13.agent-coms/KILO/claude-2-kilo-9.17.md` — the only new C
  currently named for AI is the event commands `ai_describe`,
  `ai_fsm_transition`, and `ai_goap_plan`. None are in the registry.
- `../13.agent-coms/README.md` — Co-lab, the approval room. It is not
  the local model.
- `AUTO-AND-AUTO-STUDIO-DESIGN.md` — design (not built): per-user `auto` and `auto-studio`, relay-injection conductor, tiered brains, trained subs, safety rails, slices A0-A8. `AUTO-TOYS-AND-AGENT-LEVERAGE.md` — how it drives the 2026-10 toys and multiplies agents. Hand-off folder: `12.calendar/2026-10-14/`.
- `../16.game/DECISION-LEDGER-AND-DAILY-REVIEW.md` — the built decision ledger (one DEC row per actor choice) and the daily review verb; the learner input the behavior bank will read.
- `HARNESS-AS-GAME-BRAIN.md` — the whole picture of harness as judge and memory for in-game AI: game verb, ledger, phase table, harness verdict, RESULT ledger, behavior-bank weights, concept bank / tomom / pet decisions, with an ASCII diagram, what is built vs designed, the AI hook, and the planned decision ledger (2026-10-17).

- `API-REGISTRY-AND-CAPS.md` - living record of free-API caps, probe runs and worker grades (2026-10-27).
- `AI-ROADMAP-MICRO-AI-AND-IN-HOUSE-MODELS-2026-11-05.md` — the one-page AI roadmap: flywheel, micro-AI, token minimization, in-house data and models, chain receipts (2026-11-05).
- `TEACHING-CLINE-TO-MAKE-THINGS-AND-CONCEPT-BANKS-DESIGN-2026-12-08.md` — how the harness TEACHES the free worker (`cline`): job types as data, judge ops that say what is wrong, one repair round, a score ledger and a Laplace weight per job type, a curriculum, concept banks, clouds as places (idea). First slice BUILT (`cline_judge_op`, `cline_job_op --judge --repair --ledger`, case `cline_teach` 35).
- `AGENT-BENCHMARKS-SCOREBOARD-2026-12-28.md` - the scoreboard of benchmark runs (`bench_op`), what it says so far (no learning shown) and which past runs could not be entered.
- `BANKS-AND-MODELS-ONE-CONTRACT-AUDIT-2026-12-29.md` - every concept bank and model, where formats clash, one small contract (inputs, pick, why rows that add up, score file, model swap), adoption cheapest first (audit and design; no code).
- `ROBOT-PLAYERS-FAKE-TESTERS-FOR-ANY-HOUSE-GAME-2026-12-29.md` - fake players that test a game: one engine on brain_op, chains as data, eight robots for the market desk, league, tuner, and a robot on the real window (built, 2026-12-29).
