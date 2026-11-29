# Self-play, film and learn harness (design, 2026-11-29, decision D184)

**Status: DESIGN ONLY. Nothing is built.** Owner, SAID 2026-11-29: "i want to make a harness that randomly but smartly plays sessions and films them and each session is different and narrated by an avatar ... and it can learn and we can see a meta report at the end." Labels: SAID = the owner's words, READ = a file was opened, DOC = a standing house note, ASSUMED = my choice, open to change.

## 1. What it is, in one paragraph
A harness that plays a game many times by itself. Each session is different (a new seed and a different option set) and the player is random but smart (biased toward sensible moves). The sessions are filmed on the real window, an avatar narrates each film from fixed template lines, and each session writes one result row. Later sessions lean toward what scored well (learning). After N sessions a meta report shows the table, the best and worst runs with their videos, which decisions mattered, and a learning curve. First game: the WU Sim (rules op `@.apps/wu/ops/wu_op.c`, phone app `&.hq-apps/app-edit/projects/wu/`).

**Owner addendum, SAID 2026-11-29 (same day): "the filming can be turned on or off" and "since everything is replayed compilation / film can be made after ofc".** Two consequences, both adopted: (1) **filming is a switch** (a setting of the batch, off by default, so a learning batch costs no window time); (2) **a film is never a live recording but a REPLAY of a session's ledger rows**, so it can be made at any time after the batch (an hour or a week later), for any session, on demand, and a session that was not filmed is not lost. The film pass is therefore a separate step that reads session rows; the play pass never needs a window or a camera.

**Owner answers, SAID 2026-11-29 (review round):** "if filming epochs show best/last or w/e otherwise just 1 session but yes epochs option is good for rl etc. avatars depend on personality eventually. can have weights/concepts 2 decide imo i love that." Adopted:
- **Epochs are an option.** A run is either ONE session (default; film that one session if filming is on) or N EPOCHS (a batch, learning between epochs, for RL-style training). With epochs and filming on, the film pass shows the **best and the last** session of the run (the owner's "best/last or w/e": the rule is data, so it can be changed to first/best/last/worst). With epochs off and filming on, exactly the one session is filmed.
- **Personality is weights and concepts.** An avatar's personality is a set of concept weights (for example cautious, aggressive, thrifty, greedy for market share, loves advertising). The SAME weights (a) bias the player policy's choices and (b) select the narrator's template lines. "Eventually": the first build has one neutral personality and a hand-written sense table; the personality slot exists in the session row from day one so nothing has to be redesigned later (section 10).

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
2. **Policy + fast runner + session rows** for WU (a C op over `wu_op`; the session row has a personality slot and an epochs option from day one, one neutral personality); case: same seed gives the same session; bad policy vs smart policy; a refusal is logged, not fatal.
3. **Learner + weights projection** (delete and regenerate byte for byte; a hand-edited session row is refused).
4. **Meta report op** and the first real report from a batch.
5. **Film lane (switchable, runs after the batch):** replay a chosen session on the real phone window; case: the replay's final row equals the session's; case: with filming off no window is touched (control: with it on, one is).
6. **Narrator templates + debil film build**, EN voice and JA subs, avatar.
7. **Second game** to test the "10th consumer" claim (candidate: a game whose rules op already has the same verbs).

## 8. Open questions for the owner
1. ~~Which sessions get filmed~~ **ANSWERED:** one session when epochs are off; best and last when epochs are on (a data rule). On or off, and when, is also settled.
2. ~~What counts as smart~~ **ANSWERED (owner 2026-11-29: "smart should have weighted biases"):** smart = weighted biases. The starting weights are hand-set per concept (section 10), the learner moves them inside an allowed range, and a pure-random policy stays as the control that must score lower.
3. ~~Which score is the loss~~ **ANSWERED (owner: "blend is good"):** a blend. The blend is a CONFIG row set (`LOSS | term | weight`, terms such as Total Performance, final cash, quarters survived, refusals avoided), so changing it is a data edit, and every session row stores the blend's hash so scores from different blends are never compared.
4. ~~Avatar~~ **ANSWERED (direction):** the avatar depends on its personality (weights and concepts), eventually; first build has one avatar and the personality slot.
5. ~~Where the batches live~~ **ANSWERED (direction; owner: a folder like assets, maybe a different repo in the future):** see section 11.

## 10. Personality: weights and concepts decide (why this shape)
- **A personality is a row of weights over named concepts** (a CONFIG file: `PERS | name | concept | weight`), the same kind of table the house already keeps for concept weights (DOC: the concept bank and the attrition model in the meta-strategy doc). A session row records which personality played it.
- **One source for play and voice.** The policy picks a move by weighted score; the narrator picks the sentence from the concept that carried the most weight in that decision ("I am keeping cash high because I weigh caution 0.8"). The line is true because it is derived from the same numbers that caused the move; the narrator never invents a reason and a model never sets a number.
- **Variety without noise.** Each session differs because a personality, a seed and an option set differ, so two films look and sound different for a reason a viewer can follow, not because dice rolled.
- **Learning per personality.** The learner updates weights inside a personality's allowed range, so the meta report can say which personality scored best, which concept paid off, and whether a learned personality drifted somewhere odd. A population of personalities playing the same seeds is also a fair test of the learner (a league, not one lucky run).
- **Avatars become entities.** The same personality row can later belong to a hai or pal entity (DOC: hai/pals reuse guide), so an avatar that plays WU is one the owner can meet elsewhere; that is the long-term pull toward the house's entity and civilization plans.
- **Promotion stays human.** A learned personality is a projection; the personality the owner approves is a separate CONFIG file (section 5).

## 11. Where batches live, and how big they get (sizes are ESTIMATES, not measured; measure with the first batch)
- **Rule:** batches are NOT code and NOT game state of the live desk. They go in one assets-style folder, `<house>/assets/self-play/<game>/<batch-id>/`, shared by every game (the second game adds a sibling folder, no new place). It is gitignored in the code repo, capped on disk with a second guard and a row in `RUNTIME-FILE-GROWTH-STANDARD.md` (DOC: runtime files must have an enforced cap).
- **What a batch holds:** `sessions.txt` (one pipe row per session: seed, personality, options, loss-blend hash, per-quarter scores, final loss), `ledgers/<session>.txt` (the game's own ledger, the only authority for a replay), `weights/` (projections), `report.md` and `.html`, and `films/` (the mp4s, if made).
- **Size estimate (ASSUMED, to be measured):** a session row about 1 KB; a WU ledger about 16 quarters x 20 to 40 rows x about 30 bytes = 10 to 20 KB. So 10,000 sessions of rows and ledgers is on the order of 100 to 200 MB and can live on disk; 1,000 sessions is about 15 MB. Films are the heavy part: tens of MB each, so a handful per epoch run, never one per session, which is why filming is a switch and a late replay.
- **A separate repo in the future (owner's idea):** a good fit for the ROWS side: `sessions.txt`, ledgers, weights and reports are small, text, append-only and reproducible, so a data repo (for example `self-play-data`) can hold them with history, like the house's `user/*` data branches but PUBLIC-safe only after a check that no private data is in a row. Films stay OUT of git (large binaries; keep on disk or a release asset). Not decided: build the folder first, measure, then move to a repo when a batch size or a second consumer makes it worth it. Never push anything to a public repo without the owner.

## 12. Retention: do not keep every epoch (owner 2026-11-29: "we dont need to keep that many epochs ... archive ... compact ... w/e that's crazy")
- **Principle:** keep the smallest thing that can bring a session back. A session is deterministic (seed + personality weights snapshot + options + policy version + the rules hash), so its ledger can be REGENERATED and then checked against its stored result row; the ledger itself is a cache, not the authority. (The authority is still one ledger per game; this only says which ledgers we bother to store.)
- **Three tiers per batch (the numbers are data, not code):**
  1. **Keep forever (tier 1):** the batch's `sessions.txt` rows (about 1 KB each), the report, and for each epoch only the weights snapshot at the epoch's end. This is what the meta report and a regeneration need.
  2. **Keep the ledger (tier 2):** only the sessions that matter: each epoch's best, the run's last, the run's best and worst overall, and anything the owner pins or a film was made from. About a dozen ledgers per run, not thousands.
  3. **Compact (tier 3):** every other session's ledger is dropped after its row is written; if one is wanted later it is regenerated from its row and verified against the row's result (a mismatch means the policy or rules changed: refuse and say so, never silently differ).
- **Epoch compaction:** after a run ends, each epoch collapses to one summary row (mean, best, worst, spread, weights at the end) and its per-session rows are archived (see below). A 1,000-epoch run keeps about 1,000 summary rows plus a dozen ledgers, which is kilobytes to a few MB, not hundreds.
- **Archive, then the repo:** a finished run is packed into one compressed file (`<batch-id>.tar.xz` with a manifest of paths and sha256) in the assets folder; the data repo (section 11) takes the archive's manifest, the summary rows and the report, never the films and not necessarily the full archive. Old archives can be deleted from disk once the repo has them and a re-check of the checksums passes.
- **Caps still apply:** the folder has an enforced size cap and a second guard (DOC: runtime file growth standard); compaction runs by rule when a batch ends or the cap nears, and a failed compaction leaves everything in place (never delete before the archive is verified).
- **Harness checks that can fail:** regenerating a dropped ledger reproduces its stored result row (control: a changed rules hash makes the regeneration refuse); compaction never deletes a tier-2 ledger (control: delete one by hand and the audit fails); the archive's checksums match before any deletion.
- **Not decided:** the exact tier-2 list (best/last/worst is ASSUMED), and whether epochs of a RL run need a rolling "last K" window of ledgers kept for debugging.

## 9. Not built
Everything above. Do not describe any of it as existing.
