# Banks and models: what exists, where they clash, one small contract (audit and design, 2026-12-29)

No code changed. **READ** = I opened the file (line given where it matters). **RAN** = run today. **SAVED** = an old harness result on disk, not rerun. **MINE** = my judgment or design, not tested. Paths are under `44.xyz.01.00/`; `L/` = `&.widgits/_shared-lib/`, `CB/` = `&.widgits/concept-bank/`. User data (`xyzfs/`) was not opened.

**In one line:** most of our decisions come from text rows a person can read, but almost none of the choosers says **why** it picked. RAN: `tool_score_op` for "nearest neighbours spoke master vectors" printed `RANK|1|0.625|work.concept_report` and `FIRE|...`, with no word and no weight behind the 0.625.

## 1. What exists

| Bank or model | Format and path | Who reads it | Can a person see why it decided? |
|---|---|---|---|
| Behavior bank, 726 harness + 32 work entries | `BEHAVIOR/KEYWORDS/SYNONYM/COUNTS/WEIGHT` rows, `L/harness/bank{,-work}/` | `harness_bank_op find`, `tool_score_op` (READ `harness_bank_op.c:96-122`) | **Partly.** Rows are plain; the output is only score, id, file |
| `brain_op` + personalities (86 WEIGHT rows) | `WEIGHT \| personality \| feature \| integer`; `@.apps/chimochio/personalities.pdl` | Chimochio ops; SAVED `brain` 19/0 (2026-12-10) | **Partly.** Exact sum, but prints only the action (`brain_op.c:345`) |
| Concept spokes (80) and masters (16) | `NODE/SLOT \| i \| POINTS_TO= \| WEIGHT=`; `CB/data/{spokes,masters}/` | `ai_describe`, `concept_report_op`, `concept_bank_ctx` (into a prompt), editor HQ | Numbers yes, reasons mostly no: **only 4 of 80 spoke files have a SOURCE row** |
| Hidden layer (46 approved phrases, a word table) | `WORD \| w \| n= \| energy= ...`; `CB/data/hidden/` | `hidden_layer forward`, `gate_op`, palette studio | **Yes, mostly.** Averages of reviewed rows; prints `source=` and `known=`, not which words |
| Material attention gate | `KEY/BIAS/WORDAFF` rows; `@.apps/generator-hq/events/gen_material/` | `gate_op` (softmax, `gate_op.c:1-9`) | **Partly.** Hand-set rows, deterministic; I did not check what it prints per term |
| Chimochio board attention | `RULE` weights + ledger | `chim_attention_op` | **Yes.** Prints `terms=` per pair (`chim_attention_op.c:92`) |
| Entity concept lists | `CONCEPT \| id \| parent \| realized by \| status`; `concepts.pdl` in rmmc, simple-machines, doom | people, cases, pack generator | Facts, not a model |
| Tunable weights (pets, Eden) | `key=int` + `JOINT` rows and a TUNE ledger | `pet_event.sh`, Eden, `joint_tune` | **Yes.** Every move has a proposer and a reason (READ `joint_tune.c:1-13`) |
| Entity word banks | `words.txt`, CANON/ALIAS/WEIGHT/SOURCE | `wordbank_*_op` | Yes (READ header of `wordbank_score_op.c`; data not opened) |
| hai concepts and packs (separate repo `#.hai/harnecient-hai`) | `CONCEPT \| id \| words \| reply \| label`, `SEED`, `DEFINE/ALIAS/SAY`, `ACTION` | hai chat; `/pack` | **Partly.** States a confidence %, calibration (ECE) exists (`hai_chat_core.c:731,1094`); no per-word breakdown seen |
| tomom (hand-built, dormant) | float matrices and vocab, `#.Z.HUMAN_LLM/3.stage.llm.tomom@.../` | its own C chatbot; `tomom-hq` editor | **No.** Black box, section 4 |
| Outside models | gemma3:270m on the Mac (Ollama), free `opencode` workers, Groq and OpenRouter, vosk (speech in), Kokoro (voice) | pet teach, `entity-cli`, job ops, film ops | **No.** Black box |

Score files (not models): `bench/scoreboard.pdl` (hash-chained, held-out set and baseline required; RAN `list`, chain accepted), `CB/state/tool_log.txt` (19 rows), `#.desktop/jobrows.txt` (11), `#.desktop/cline_scores.txt` (5).

## 2. Where the formats clash (READ)

1. **Two `tool_rules.pdl` with different numbers:** `CB/tool_rules.pdl:17` margin **0.45**; `L/concept-bank/tool_rules.pdl:5` margin **0.40**. The cases use the first. I found no reader of the second (grep).
2. **"WEIGHT" means five things:** an entry's pass rate, a personality's feature integer, a spoke pointer (-1..1), a word-bank valence, and `w_x=10` key=value.
3. **"CONCEPT" has three shapes:** house status rows, hai's word-list rows, and `NODE` files in the concept bank.
4. **`JOBROW` has two shapes:** `oc_job_op.c:48` writes 10 fields, `accept`, an ISO time; `art_swarm_op.c:79` writes 7 fields, `ACCEPTED`, epoch seconds.
5. **Three Laplace rules:** `(r+1)/(r+p+2)`; `k=5` for tool weights (`tool_rules.pdl`); integer with prior 50 for worker jobs (`cline_judge_op.c` header).
6. **Separators:** `DATA|a|b` in the tool log, ` | ` nearly everywhere else (`brain_op` requires it).
7. **Counts and reader use different lanes:** gate runs write `bank/dev`, `find` reads `bank/live` (`harness_bank_op.c:46,102`). Today 697 dev files have counts and 20 live files do, so most router ranks rest on the 0.5 default, not on measured results. This is by design (dev is kept apart); whether the router should also learn from dev is **your call**.

SAVED, seen on the way: `work_router` (2026-12-23) and `concept_bank` (2026-12-10) last results contain FAIL rows. Not rerun.

## 3. One small contract (MINE, design only)

Plain text rows, ` | ` separated. It sits **beside** today's output, so existing cases keep passing.

| Part | Rule |
|---|---|
| Register | one file `models.pdl`: `MODEL \| job \| name \| exec line \| weights file \| readable=yes/partly/no` |
| Input | a query line, or `brain_op`'s `ACT <text> ; feature=value ; ...` file (already the house's best shape) |
| Output | `PICK \| <text> \| <score>`; `NOPICK \| <reason>` when below threshold |
| Evidence (`--why`) | `WHY \| <text> \| <word or feature> \| <weight> \| <value> \| <part> \| <file:line>`; **the parts must add up to the score**, and a harness case checks that |
| Score file | the existing `bench_op` ledger: held-out set, baseline, hash chain. No second scoreboard |
| Swap | change the one `MODEL` row for that job; keep it only if `bench_op` on the same set is not worse |

The test for "not a black box" is the sum: if the WHY parts do not rebuild the score, it fails. A model that cannot do that says `readable=no` and is judged by its score only.

## 4. Black boxes, and the honest way to look inside

- **tomom:** the files are readable numbers with no readable reason. Also, `tomom-hq`'s Meta-RL and Vocab tabs edit files the chatbot does not read (`tomom_manager.c:43-45`). Honest path: score it on a held-out set first; then **leave-one-word-out** (drop a word, see how the output moves). Attention scores can be printed, but they are not by themselves an explanation.
- **LLMs, vosk, Kokoro:** we cannot explain the weights. We can pin the model name and version in `MODEL`, log input and output (not private speech), judge the output with a rule, and bench it.
- **Spoke weights with no SOURCE (76 of 80):** not opaque code, but nobody can say why 0.7733. Fix is a `SOURCE` or `WHY` row per file, or mark it a guess.

## 5. What each needs to meet it, cheapest first (MINE)

| # | What | Needs | Size |
|---|---|---|---|
| 1 | Two `tool_rules.pdl` | delete or point the 0.40 copy at the 0.45 one, after one more grep | XS |
| 2 | Everything | write `models.pdl` rows (data only) | XS |
| 3 | Chimochio attention | print `terms=` as `WHY` rows | S |
| 4 | `brain_op` | `--why`; it already has every term. Case: parts add up | S |
| 5 | Behavior bank / `tool_score_op` | `--why`: matched word, row type, its weight, entry weight, lane | S |
| 6 | Hidden layer, `gate_op` | `--why`: per word and per dimension parts | S |
| 7 | `art_swarm` rows | write the `oc_job` JOBROW shape; old rows stay | S |
| 8 | Outside models | `MODEL` row with pinned version, `readable=no`, one bench each | S per model |
| 9 | Router, `brain_op` on the scoreboard | a frozen blind held-out set written by someone else (the attrition pillar rules) | M |
| 10 | hai | `--why` from the matched words; separate repo | M |
| 11 | 76 spoke files | a reason per weight, by a person or marked guess | M |
| 12 | Concept and weight shapes | **do not convert.** Give each a small reader that emits `ACT`/`WHY` rows | M |
| 13 | tomom | held-out score, leave-one-out, then decide whether it stays | L |

**Suggested first slice:** 1, 2 and 4, then 5. After that the everyday router can answer "why this tool?" with rows that add up.

## 6. Not covered

No code or case was run except one `tool_score_op` query and one `bench_op list`. I did not open every `concepts.pdl`, the tomom internals beyond its headers and saving code, `^.hai-phone/`, `^.hai-server/`, or anything under `xyzfs/`. The counts are from today's files.
