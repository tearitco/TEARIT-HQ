# Scoreboard: are the agents learning?

Made by `bench_op md` from 2 row(s). Do not edit: add a row and make it again.

| Benchmark | Version | Learner | Runs | First | Latest | Latest baseline | Reading |
|---|---|---|---|---|---|---|---|
| toolcall-7-made-up-tools | v1 | d1-gemma3-270m | 2 | 9/24 | 10/24 | 3/24 (same model, no examples) | within noise: not shown to have changed |

"Backfill" rows were copied from the files of a past run. Nobody reran them.

## Every run

| Date | Learner | Benchmark | Ver | Score | Baseline | Judge | How | Held-out set | Proof | Note |
|---|---|---|---|---|---|---|---|---|---|---|
| 2026-12-28 | d1-gemma3-270m | toolcall-7-made-up-tools | v1 | 9/24 | 3/24 same model, no examples | score_d1.py | backfill | 827eea335106 | bench/proof/d1-fewshot.rows.jsonl + d1-zero.rows.jsonl | run A: 14 examples, none for the reply tool |
| 2026-12-28 | d1-gemma3-270m | toolcall-7-made-up-tools | v1 | 10/24 | 3/24 same model, no examples | score_d1.py | backfill | 827eea335106 | bench/proof/d1-fewshot2.rows.jsonl + d1-zero.rows.jsonl | run B: 14 other examples, all 7 tools; chosen after seeing A |
