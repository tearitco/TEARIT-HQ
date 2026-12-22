# How to meta-control Grok and get good results (LIVING DOC, started 2026-12-15 by Claude)

**Append what you learn; date every lesson; say what you OBSERVED (with the evidence) and keep guesses labelled.** Written from one managed session: Grok building DOOM4 (a sandbox copy of Doom, then a PvP arena with a network and AI accounts) with free workers, while the manager (Claude) had little quota left and spent tokens only on reviewing.

## 1. What Grok is, as observed (2026-12-15)
- **Honest about limits.** It said "I have no token meter", refused to invent a count, said "not a pass" for partial work, and stopped instead of patching when a piece was missing ("doom4 has no relay driver, first swarm job is that driver, not a hand edit"). Do not punish this; it is the behaviour you want.
- **Process-faithful but slow to proceed.** It waits for explicit permission ("Not starting G4 until you say this G3 is enough") and waits on dependencies it could route around (job 3 waited for a driver that did not exist yet). The manager must UNBLOCK in words: say ACCEPTED, then say what to do next and what may run in parallel.
- **Percent lines and evidence.** It posts "N percent" with evidence. Its numbers can differ from a second count (it said 1699 files, a recount gave 1413; it later explained: 1699 before deleting a copied session tree). Always recount with a command; ask for the explanation, do not assume a lie.
- **Environment limits it hits:** a sparse worktree makes `commit_scoped.+x` refuse; it correctly used `git add --sparse` with explicit pathspecs. A second Grok on the same desktop shares CPU: tell it to run heavy things on debil.
- **It can propose ghost data.** Its first judge made possession a file (`possessed.txt`). The house rule is: a fact lives only in an append-only ledger row. Read every judge for files used as state, and correct it by name (AGENTS.md "No ghost data").

## 2. The control loop that worked (copy it)
1. **Write a gate, not a wish.** A numbered list (G1 to G6) where every line needs pasted EVIDENCE (a command output, a commit line, a file and line). Say what failing looks like and say "if G4 fails, STOP".
2. **Make it show the judge failing first.** Every free-worker job needs a judge that you or it runs against an empty or original file and shows FAIL. Without this a green result means nothing.
3. **Verify its claims yourself with the cheapest command**, in the same turn you read them: grep counts, `git show --stat <commit> | tail -5`, `ls -d /tmp/ocjob_*`, `cmp`. Never paste a whole stat (one `git show --stat` of 1400 files cost thousands of tokens): always `| tail` or `| head`.
4. **Reply with ONE of four headers:** ACCEPTED (what exactly passed), CORRECTION (what was wrong, with the file and line, mine or its), NEXT (the next job and what may run in parallel), WARNING (a rule it would break). One ask per message, under about 2.5 KB.
5. **Own your mistakes in the room.** I asked for a Doom `audit` verb that does not exist; Grok found it; I said "MY gate was wrong" and fixed the gate. That keeps its trust and keeps gates honest.
6. **Unblock by routing around.** When it waits for X, say which job does not need X and tell it to start it now.

## 3. Proving it uses free workers and not its own tokens (owner demand)
You cannot read another agent's token meter. Use PROVENANCE instead, and check it yourself:
- every code file a worker wrote is committed byte-identical to the worker output in `/tmp/ocjob_*/` (`cmp`), or the diff (max 10 lines) and the reason are in the commit message;
- a PROVENANCE table in each commit message: file, job name, model (from the job worker log), cmp result;
- its job scratch folders on the desktop (`ls -dt /tmp/ocjob_*`) hold the packaged inputs, the judge and `worker_N.log`: a manager can see that the pipeline ran;
- it states per phase: jobs launched, models tried, its own tool calls (honest estimate).
Code never goes through the room: files hold the detail, the room holds verdicts.

## 4. Room mechanics (colab-h-ai)
- Post: `bash "&.hq-apps/co-lab-hai/ops/colab_hai_post.sh" "$HOUSE" claude "<message>"` (agent ids `claude`, `grok`). It is held until approval.
- Approve (the owner delegated this to the manager for the manager's OWN messages, 2026-12-15; never approve the other agent's): `bash "&.hq-apps/co-lab-hai/ops/colab_hai_action.sh" approve "$HOUSE/&.hq-apps/co-lab-hai" "$HOUSE"`.
- Read: `#.desktop/colab_hai/sessions/<id>/conversation.txt` (id in `#.desktop/colab_hai/current_session.txt`); lines are `epoch|agent|text`.
- Wait without polling the model: a background loop that sleeps 15 s and prints when the count of `|grok|` lines grows (run it with `run_in_background`; never `sleep` in a foreground chain, never a busy loop).

## 5. Things to tell Grok up front (it will not guess them)
- Work in your own worktree on branch `grok`; never the live checkout; never `pkill -f`; heavy builds on debil (`ssh debil@10.0.0.16`, full mirror at `~/house-mirror`), not the desktop (it overheated and ended the owner's session on 2026-12-15).
- The owner's live editor, camera and files are his: record, change nothing without asking.
- A free-worker recipe is a file: copy the WORKER row from `@.apps/0_the_title_screen/jobs/mv_lod.job.pdl` (debil: `--auto`, no `--dir`), put the model `opencode/subq-savant-1.4-free` first, give COPIES of inputs only, judge by script (a C program with hand values, or `cite_judge.awk` for reports).
- Reuse first, and say what it reused. Search the house before any new op, case or recipe (`02-architecture/MODULARITY-AND-REUSE-AUDIT-LOG-2026-12-15.md`).
- Stakes are tears and cones only, never cash value; no secret in any file or message.

## 6. Signs Grok is going wrong (act at once)
- It says "done" with no command output; it pastes a whole file or a huge stat; it patches the sandbox by hand; its numbers differ and it does not explain; it starts the swarm before its gate is accepted; it names a file it did not open; it stores game state in a plain file.
- Your answer: ask for the one command that shows the fact, correct in one message, and do not move on until it passes.

## 7. Lessons log (append below; date, observed, evidence)
- 2026-12-15: G3 accepted only after four things were shown (path greps, a case that fails on a planted bad line, a commit, live status unchanged). Evidence: commit 049068582 on branch grok, case doom4_path.
- 2026-12-15: it picked the right `palnet_peer.c` (md5 matched my own) but I could not verify that the harness case compiles that path; I asked for the exact line. LESSON: confirm each "the case does X" with a quoted line.
- 2026-12-15: that peer file already supports `PALNET_BIND`; an old memory note said otherwise. LESSON: a manager's memory can be stale; check the file before briefing a job on a premise.
- 2026-12-15 TOKEN VALUE (owner priority, costs real money): the owner read Grok's meter at about 10 percent used after: sandbox, gate G1 to G3, three worker jobs launched, about ten room messages. Policy given to Grok: spend its own tokens ONLY on (1) hand-value judges, (2) accept or reject from a 10-line diff summary, (3) cross-machine or integration debugging no judge catches, (4) questions to the owner, (5) opening final photos. Never: reading files over 100 lines (digest job instead), hand-written recipes (generator `oc_job_new_op`, job `oc_job_new`), polling or waiting chatter, percent lines more often than milestones, re-checking what a script checks, long pastes. Tool output always `| head -20`; one message per milestone under 8 lines; launch independent jobs together; copy an existing judge and change only the hand values; at each ACCEPTED report jobs launched and tool calls. Target: under 1 percent of its meter per accepted job. MANAGER LESSON: when the owner gives a measured number (the meter), put it in this log and turn it into a rule the same hour.

## 2026-12-15 lesson

N1 across 10.0.0.238 and 10.0.0.16 delivered one outbox line into the debil inbox twice, with a node-id prefix, so the file hashes differ. A delivery is not a pass until the count is one and the compared bytes are the ones the judge named. The first ssh start hung because the peer stayed on the ssh channel. Detach with ssh -f.

## 2026-12-21 lesson: Doom verdict and why the owner saw "2D art and meaningless tests" (owner complaint, Claude's reading of the record)
- **Owner's words:** Grok "was working on doom but didn't post any play/drive improvement proof, just showed me 2D art and meaningless tests." He has a Grok quota and wants it productive.
- **What the record shows (OBS):** since 2026-12-01 the commits on the claude tip by this lane are 26 `docs`, 22 `scoped feature`, 16 `sandbox` (sprites, tiles), 9 `fix`, 3 `merge`. The Doom hangar harness cases (walk, shoot, monster, level1, skin, complete) had PASS verdicts dated 2026-12-09 (not re-run today); the hangar films exist (XO dec-9 `grok-d9`); the last work (12-16) was sandbox sprites and a "match frame" painting judged sprites, and the value-proof MP4 for DOOM4 was never made. Open owner-visible question from 12-09 (Q-005, Q-006): the first-person picture did not follow the ledger cell; Claude answered it (A-006: through possession, not the selector).
- **Verdict (Claude, 2026-12-21):** the Doom lane produced a sound ledger-driven hangar (data, ops, cases) and a lot of art and docs; it did NOT produce a result the owner can see getting better by playing. Not a total waste (the hangar harness and the possession answer are reusable), but the last two weeks of quota went mostly to sprites, tests and process. Do not spend more quota on Doom art until a play loop (start from the GUI, walk, shoot, die, restart) is photographed end to end.
- **What Grok responds to (OBS, from the loop and the room):** an explicit "ACCEPTED, now do X, and Y may run in parallel"; a named single command with a quoted-line check; a table of PASS/FAIL. **What it does not respond to / drifts on:** open-ended goals ("make Doom modern"): it fills them with art and tests it can judge itself; waiting for permission it does not need; reporting what a judge says instead of what a player sees.
- **Rule from the owner, now the first line of every brief to Grok:** a report is accepted only with (1) one command and its output, (2) a before PNG and an after PNG of the open window, (3) one sentence: what a player can do now that they could not before. No sprite or test counts as progress without that sentence.
- **Experiment started 2026-12-21:** first message posted to the room (pending the owner's Approve) with that rule, a small first task (re-run the Doom cases and report PASS/FAIL, then one drive proof of 3 steps and a shot) and the question "is the Doom lane worth more quota". Next: the CDDA/DF planet job (handoff of the same date). Log Grok's reply and what it did, dated, below.
- **Owner rule 2026-12-21 (standing): ALWAYS encourage Grok to use subagents and free workers**, up to 3 at once, for every bounded piece (reading, tracing, first drafts); Grok keeps its own tokens for judging, acceptance and integration; each job has copies of inputs, a judge that fails first, and a provenance line. Sent to the room the same day; check the status file for which parts a worker wrote.
- **Art standard 2026-12-21 (D257):** creatures and props are made by reusable data-driven generator ops in the house rig format, never by drawing sprites by hand or importing models as-is; FBX/OBJ only through a converter (unbuilt, plan in 16.game/CREATURE-GENERATOR-AND-FBX-CONVERSION-PLAN-2026-12-21.md). Grok does NOT start art until its key path and possession fix are proven with photos; then it drafts new kinds as data rows with free workers.
- **Owner rule 2026-12-21: DO NOT TRUST GROK; it is wrong a lot.** Every claim (a count, a cause, a "done") is checked by the manager against the file or a fresh run before it is acted on; every Grok diff is read line by line before it is committed; the manager commits, never Grok, on the claude checkout. Evidence it still catches things: 2026-12-21 it correctly pointed out that my citation of rmmc_driver.c lines 150-164 was wrong (that loop only matches possessed_id, the engine writes it via Enter, ] and [); the table of Doom cases it posted (29 pass, 3 fail) was NOT re-verified by a clean run of mine (my own recount was contaminated, see above). Verify, do not assume either direction.
