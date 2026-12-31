# Cursword: a sword that answers to his name

He is a finite state machine. The rows of the machine are the commands of his event pages, one page per state.
A sentence comes in, the page of the current state runs, and the first row that holds moves him on.

    FROM | heard | TO | action

| State | He is | Leaves it by |
|---|---|---|
| idle | waiting for his name | a sentence that names him |
| called | deciding what was asked (same sentence) | at once |
| thinking | waiting for the brain (same sentence) | at once |
| speaking | saying the reply; deaf meanwhile | the listener says `spoken`, or 20 s |
| listening | open for "use haiku" and the like without his name | his name, or 20 s back to idle |

The state is never stored on its own: it is read back from the append-only `ledger.txt`.

## Where to read and change the rows

Right-click Cursword, `Events (hq)`: five pages (triggers idle, called, thinking, speaking, listening), one command per row.
In a terminal, `ops/+x/cursword_op.+x table` prints them all. Do not edit `event.pal` or `cmd_N.sh`: the editor writes them.

| Column | Values |
|---|---|
| heard (every word must hold) | `named` `unnamed` `first` (the sentence starts with his name) `bare` (his name only) `more` `use_events` `use_hai` `use_haiku` `which` `spoken` `anything` |
| action | `-` `greet` (a fixed reply) `answer` (ask the brain) `which` `brain_events` `brain_hai` `brain_haiku` |

## Words and numbers: `cursword.pdl` (save; nothing to rebuild)

His names (`CALL`), fixed replies, the phrases that switch the brain, what he says about it, the waits, the time limits,
and `ROLE`, the only thing haiku is told besides the sentence.

## The three brains

| Brain | What answers | Switch |
|---|---|---|
| `events` (default) | the `REPLY` rows | "cursword use events", `cursword_op use events` |
| `hai` | the house's own model, `hai_chat turn`, with a throwaway ledger and his name cut out | "cursword use hai" |
| `haiku` | the claude CLI, model haiku, no tools, safe mode, in a fresh temp folder | "cursword use haiku" |

"cursword which brain" says which is on. A switching sentence must be only that (plus his name and words like "please").

**Haiku gets more than the sentence.** The claude CLI adds the account email, the date, the OS and the folder it runs in
(checked 2026-12-30; no flag tried removes them). A reply holding an email address or a home path is not spoken.

**A model is asked only for a sentence that starts with his name** ("cursword, what..."; "hey" or "um" before it is fine).
A sentence that only mentions "curse word" further on gets a fixed reply. To loosen it, change `first` to `named` on the called page. After a bare "cursword" the question needs his name again:
a follow-up without it could as well be the television. To allow it, add on the listening page:
`listening | unnamed | thinking | answer`.

The `hai` brain cannot learn from him: its ledger is thrown away after each sentence.

## Learning (brain `events`)

He takes in every chat line (`events/heard`), picks which of his sentences to say, and learns from `good cursword` / `no cursword`. `cursword why` says the numbers behind the last pick.
Learning changes what he says, never what he may run: `commands.pdl` is not touched.

**It keeps what was said near him** in `<data>/cursword/learn/rows.txt` (mode 0600, archived to `rows.NNNNNN.txt` at the `CAP`, never trimmed), visitors and television included. `LEARN | off` in `learn.pdl` stops it.

| File | What |
|---|---|
| `learn.pdl` | on/off, the lead channel, the channels (one row each), extra replies, seed words, reward words, caps |
| `brain.pdl` | the grand brain rows (reward, why, scores), tried before the active table |
| `tables/direct.pdl` | a second FSM table; `cursword_op use-table direct`, back with `use-table called` |
| `ops/cursword_learn.c`, `ops/cursword_lstm.c` | the channels: naive Bayes, repetition, hai-cli's counter formula, a small LSTM |

Typed: `cursword_op good | no | why | scores | weights | replay`. Naive Bayes (`nb`) answers; the others shadow it and are scored on the same rewards. Harness cases `cursword_learn`, `cursword_lstm`.

## Voice

The `cursword` row of `&.widgits/listener/speakers.pdl`; `airy1`, `airy2` or `airy3` picks the whisper.

## Pieces

`ops/cursword_op.c` (the one program), `test/stub_model.c` (stands in for both models in the test),
harness case `cursword`, `HOWTO-WIRE.md` (what a listener runs).
