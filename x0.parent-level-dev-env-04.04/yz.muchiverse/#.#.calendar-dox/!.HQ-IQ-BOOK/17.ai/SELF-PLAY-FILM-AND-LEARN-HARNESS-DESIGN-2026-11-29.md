# Self-play, film and learn harness (design, 2026-11-29, decision D184)

**Status: DESIGN ONLY. Nothing is built.** Owner, SAID 2026-11-29: "i want to make a harness that randomly but smartly plays sessions and films them and each session is different and narrated by an avatar ... and it can learn and we can see a meta report at the end." Labels: SAID = the owner's words, READ = a file was opened, DOC = a standing house note, ASSUMED = my choice, open to change.

## 1. What it is, in one paragraph
A harness that plays a game many times by itself. Each session is different (a new seed and a different option set) and the player is random but smart (biased toward sensible moves). The sessions are filmed on the real window, an avatar narrates each film from fixed template lines, and each session writes one result row. Later sessions lean toward what scored well (learning). After N sessions a meta report shows the table, the best and worst runs with their videos, which decisions mattered, and a learning curve. First game: the WU Sim (rules op `@.apps/wu/ops/wu_op.c`, phone app `&.hq-apps/app-edit/projects/wu/`).

**Owner addendum, SAID 2026-11-29 (same day): "the filming can be turned on or off" and "since everything is replayed compilation / film can be made after ofc".** Two consequences, both adopted: (1) **filming is a switch** (a setting of the batch, off by default, so a learning batch costs no window time); (2) **a film is never a live recording but a REPLAY of a session's ledger rows**, so it can be made at any time after the batch (an hour or a week later), for any session, on demand, and a session that was not filmed is not lost. The film pass is therefore a separate step that reads session rows; the play pass never needs a window or a camera.

## 2. The pieces and what the house already has
| Piece | Job | Exists today (READ unless noted) |
|---|---|---|
| Player policy | seeded random choice of the next decision, weighted by simple sense (price near a coverage-based guess, cash above the floor, only open decisions) | `wu_op` verbs `options`, `stage`, `proforma`, `decide`, `submit`, `rescue`; the policy itself is NEW |
| Fast runner | plays a whole game through `wu_op` with no window (thousands of runs) | NEW (a C op); the rules op is the authority, the runner only appends rows through its verbs |
| Session row | one ledger-style row per session: seed, options, policy weights, score per quarter, final score | NEW; same pipe-row shape as every house ledger |
| Learner | updates the policy weights from session rows (a weighted table, no outside model) | `tool_log_op`, `tool_score_op`, `tool_ab_op` exist in `&.widgits/_shared-lib/ops/+x/` (DOC: `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md`); whether they fit is the first thing to read in the build |
| Film driver | replays a CHOSEN session on the real phone window through the phone's own buttons (`wu_phone_op ui_*`, relay clicks) and photographs each step | click helper and photo recipe proven 2026-11-29 (phone design doc section 9); the replayer is NEW |
| Narrator | one fixed template line per step, built from the move and its result; a model never sets a number | avatar decks `4b`, `7b`, `8b` in XO nov-29 (READ); template lines are NEW |
| Film builder | TTS, subtitles, ffmpeg | the deck pipeline; runs on debil (owner rule, 2026-11-29) |
| Meta report | one page: session table, best and worst films, decision importance, learning curve | report pipeline and the `easel` chart tool; the report op is NEW |

## 3. The loop
1. **Seed and setup:** pick seed S and an option set (`staged`, `cashfloor`, `autostock`, `quarters` from `wu_op options`; more later). The option set is part of the session row.
2. **Play fast:** the runner starts a game in a scratch ledger (`wu_op new <kind> name=value ...`) and for each quarter lets the policy `decide` (only keys `wu_op stage` lists), then `submit`. A refusal is a signal, not an error: it is logged and the policy avoids that move next time.
3. **Score:** the `RESULT` rows and the final scorecard are the loss (the harness verdict is the loss, DOC).
4. **Learn:** the learner reads the session rows and nudges the weights (for example, the weight of "sales force near the city share" up when it correlated with a higher final score). Learning is per batch, not per move, so a batch is reproducible from its seeds.
5. **Report:** after N sessions, the meta report (it needs no film).
6. **Film pass (OPTIONAL, a switch, can run any time later):** if filming is on, or when you ask for one session later, pick sessions by rule (the best, the worst, one random per batch, or the ones you name) and REPLAY their ledger rows on the real phone window (slow, about 2 s per press), photographing after each step. The replay is checked: its final result row must equal the session's row, or the film is refused.
7. **Narrate and build (part of the film pass):** template lines, EN voice and JA subs (DOC: the presentation language rule), built on debil. The report then links the films that exist and says which sessions have none yet.

## 4. Design-choice test (D184)
**Two shapes.** A: drive the real phone window for every session (what a viewer would see, but about 2 s per press, so a game takes minutes and learning needs thousands of games). B: **two lanes**: a fast lane through `wu_op` for learning, and a film lane that replays only chosen sessions on the real window. **Recommend B.**
1. **One authority per fact:** B. The rules op is the only authority for what a move does; the film lane replays the same ledger rows, so the film cannot disagree with the learning lane. (Test: the replay must reproduce the session's final result row byte for byte, or the film is refused.)
2. **Modular:** the policy, runner, learner, filmer, narrator and report are separate small ops; the game-specific part is only the policy's list of weighted moves, a data table.
3. **Scalable:** the 10th game needs a policy table and template lines, not new harness code, if it has the same verbs (`options`, `stage`, `decide`, `submit`). Rule ops that do not yet have them are the gap to name per game.
4. **Long term:** this is the meta-strategy's loop (a harness verdict is the loss, only harness-generated verified rows are training data, promotion is human-reviewed, an outside model graduates away) made concrete for one game.
5. **House shapes:** pal + case `.pdl` + C ops, pipe-row ledgers, runtime files capped, no Python, no new `.sh`, heavy jobs through `cpu_gate`.
**Why filming can be off and late:** a session is only its ledger rows (no ghost data), and the rules op is deterministic for a ledger, so a replay is exact; nothing visual is lost by not filming during play, and the window time is spent only on sessions someone wants to see.
**Cost and risk:** the film lane is slow and touches a real window (it needs a free phone slot and a restore step); the fast lane may find rules-op loopholes (a policy that "wins" by an exploit), which is a finding about the rules, not a success.

## 5. Rules (each from a standing house rule)
- **No outside model in the learning or the choosing.** A weighted table; the narrator speaks from templates. A model may later DESCRIBE in one fixed line, never set a number (DOC: attrition model).
- **Learned weights are never promoted automatically.** A weight file is a PROJECTION of the session rows (safe to delete, rewritten byte for byte); the policy a human approves is a separate CONFIG file.
- **No ghost data.** The session rows are the only authority; the weights, the reports and the films are projections.
- **Every check needs a control that can fail.** A deliberately bad policy (random, no sense) must score below the smart one over the same seeds, or the learner proves nothing; the same seeds must give the same sessions (reproducibility).
- **Heavy work off this machine.** TTS and ffmpeg on debil; window driving local, niced, temperature-gated (`/sys/class/hwmon/hwmon2/temp1_input` under about 70000); one heavy job at a time through `cpu_gate`. The 2026-11-29 crash came from local presentation batches.
- **The owner's windows.** The film lane uses a free phone slot, records the slot's state first, quits (not closes) afterwards and restores it; ask before driving a live window.
- **Runtime files capped.** Session rows, weights, photos and films each get a cap and a row in `RUNTIME-FILE-GROWTH-STANDARD.md`; the commit that adds a writer states bytes per hour.
- **No real quota burned.** Nothing in this loop calls a network model.

## 6. The meta report (what the owner sees at the end)
A page (md and html, in XO) with: the batch's seeds and option sets; a table of sessions (score, key decisions, refusals); the learning curve (average score per batch, smart vs random control); the best and worst session with links to their films; which decisions and options mattered most (the weights that moved and what they correlated with); rules-op findings (an exploit, a refusal that never fired, a stage that was never reached); and a plain list of what was NOT covered. Every number is read from session rows, not recalled.

## 7. Build order (each step ends with a harness verdict that can fail)
1. **Read first:** the three `tool_*` ops and the meta-strategy doc; decide fit or replace.
2. **Policy + fast runner + session rows** for WU (a C op over `wu_op`); case: same seed gives the same session; bad policy vs smart policy; a refusal is logged, not fatal.
3. **Learner + weights projection** (delete and regenerate byte for byte; a hand-edited session row is refused).
4. **Meta report op** and the first real report from a batch.
5. **Film lane (switchable, runs after the batch):** replay a chosen session on the real phone window; case: the replay's final row equals the session's; case: with filming off no window is touched (control: with it on, one is).
6. **Narrator templates + debil film build**, EN voice and JA subs, avatar.
7. **Second game** to test the "10th consumer" claim (candidate: a game whose rules op already has the same verbs).

## 8. Open questions for the owner
1. **Which sessions get filmed when the switch is on:** all, or best, worst and one random per batch (ASSUMED)? (On or off, and when, is settled: a switch, and any time later.)
2. **What counts as "smart":** a hand-written sense table first (ASSUMED), or start fully random and let the learner find it (slower, a better test of the learner)?
3. **Which score is the loss:** WU's Total Performance (product of ten indicators), final cash, or a blend?
4. **Avatar:** reuse the existing avatar decks' look, or a new one per session so each film feels different?
5. **Where the batches live:** a house folder under `@.apps/wu/` (like the ledger state) or a new shared place, so a second game can use it?

## 9. Not built
Everything above. Do not describe any of it as existing.
