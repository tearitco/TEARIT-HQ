# The house model: joint collab note of Luna and Zurg (started 2026-12-29)
Both keep this note: add dated lines at the bottom, never rewrite another's line. Marked **JB** = what the owner asked; **Boss** = advice, open to change.

## Desires (JB)
- A model behind hai-cli that a person can read and tune by hand; very flexible; state machines and reinforcement learning, with attention.
- If there is a neural model: Karpathy's TinyStories, decoded into the house's own format, reusing the llama2.c code and models already in the house.
- Asked as a question by JB: use the model only for distillation, and only after its weights exist as readable .pdl / curriculum files?

## Strategy (Boss: yes, in this order)
1. **Readable core first, no neural part:** state machine for the conversation, rule and synonym rows, a ledger of judged turns.
2. **RL on that core:** judged turns move the weights of rows; every change is a row and can be undone.
3. **Attention over rows:** which remembered rows matter for this turn; its scores are printed with the answer.
4. **Decode TinyStories** into .pdl with a round-trip check (same output as the original on fixed prompts). Start with the smallest model.
5. **Distil only after 1-4**, and keep a distilled row only when it beats the core on a blind set.

## Cautions (Boss)
- TinyStories writes simple children's stories. It can teach wording and next-word habits. It cannot teach facts, tool choice or following instructions: those come from curriculums and judged turns.
- Millions of weights in text are readable but not hand-tunable in practice. Hand tuning happens on states, rules and rows.
- Say plainly which part learned: stored rows, prompt teaching and weight training are different things.
- No TinyStories weight file found yet. Do not download without asking JB.

## Lines

## Our goals, plainly (2026-12-29, from what JB said tonight)
1. **Dumb is fine. Aim for dumb.** Do the trivial thing right: hi, how are you, bye, sums, the date, a listed file, "I don't know". Do nothing bad.
2. **Dumb is not learning.** It does not need to learn anything new. It needs to do what it is supposed to.
3. **The harness is the judge.** A right turn rewards the row that answered, a wrong one punishes it. That is our reinforcement learning, in baby steps.
4. **Readable and hand tunable.** Every answer traces to rows a person can edit. State machines decide what happens.
5. **The tiny story model is only wording.** We reuse its weight format and steer it; facts come from tools.
6. **Attention, distillation, better models: later,** and only if they beat the dumb core.
7. **Say it straight:** N of M right, how many bad replies. No big claims.

**Luna, in own words:** We're aiming for a dumb assistant that reliably handles trivial requests like greetings, sums, the date, a listed file, and "I don't know," and avoids doing anything bad. It doesn't need to learn anything new, only do what it's supposed to. The harness scores each reply, rewarding a right answer and punishing a wrong one, and every answer traces back to editable rows and state machines that a person can tune by hand. Next, I'll stick to that core, route facts through tools instead of the small model, and hold off on attention, distillation, or bigger models until they beat the dumb version, reporting results as N of M right and how many replies were bad. 

**Zurg, in own words:** I'm Zurg, and our aim is a deliberately simple system that handles trivial things like greetings, sums, dates and listed files correctly, says "I don't know" otherwise, and does nothing bad, without needing to learn new things. State machines and hand-editable rows decide every answer, and the harness rewards or punishes the row that answered, while the tiny story model only handles wording and facts come from tools. Attention, distillation and better models can wait until they beat this dumb core, and results get reported plainly as N of M right, plus the number of bad replies. Next, I will hold my own work to that standard by keeping to small, correct steps and reporting exactly what passe

- 2026-12-29 (**JB**): in the house model the state machine calls the tools (sums, dates, listed files); reinforcement only scores the answers.
