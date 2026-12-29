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
