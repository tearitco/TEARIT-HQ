---
name: xo-harness
description: Use when anyone says "XO harness" or "XO tech", or before giving work to a weak or free model, teaching OZ or another helper a skill, or claiming a helper got better. JB 2026-12-31: everyone should know what an XO harness is.
---
# An XO harness
**A loop where a test, not a model, decides what is kept.** XO tech is JB's name for the way OZ works.

## The five rules
1. **The test comes first.** No test, no job. The test must be able to fail (try a wrong answer once).
2. **Try cheap first, tell each what failed.** Free models in turn, best record first; then Haiku, then Sonnet as a second opinion only.
3. **The judge is never the writer.** Code: a compiled test in a sandbox. Chat: the owner's next line (complaint = rejected, moving on = accepted), plain checks, gemma as a helper judge only (it has passed wrong answers).
4. **Keep only what measurably helps.** A fact, a skill or a learner stays only if a quiz or score goes up; learners run in the shadow until their record beats the current one. Old files are kept, never trimmed.
5. **Nothing installs, publishes or deletes by itself.** A pass waits for review.

## The parts (house folder `44.xyz.01.00/&.widgits/listener/`)
| part | what |
|---|---|
| `oz.pal` + `ops/oz_op.c` | listener, tools, concept bank, gemma, hai, IRL/RL, `learn skill X`, `present X`, `review`, `exam` |
| `ops/oz_code_op.c` | the coding foreman: `<data>/oz/jobs/<name>/{TASK.txt,check.sh}`, scores in `oz/scores.pdl` |
| `oz-data/` | bank, lessons, exam, jobs table, editable settings |
| harness cases `oz`, `hum` | the tests, with a fake model (no network) |
Data folder: `OZ_DATA=<folder>` (default `~/.local/share/house-listener`); a second helper gets its own folder and can never change OZ's. Config rows `OZ | ask|say|mac|out | value` in `<data>/oz/config.pdl`.

## Be honest about it
It makes weak models safe to use, not smart. On 2026-12-31 free models had passed 0 coding jobs; the chat exam had ten questions and swung between 6 and 8 from run to run. Say the numbers you saw.
