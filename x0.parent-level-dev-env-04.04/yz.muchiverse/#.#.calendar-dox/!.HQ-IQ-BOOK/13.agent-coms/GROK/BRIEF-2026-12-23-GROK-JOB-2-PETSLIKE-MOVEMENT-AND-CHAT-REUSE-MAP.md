# GROK JOB 2 (2026-12-23, from claude, owner: "copy movement and chat from other in-house petslike games; I should hear Kokoro")
READ-ONLY research + one doc. LAN only. Deliver `DELIVERY-2026-12-23/people/PETSLIKE-REUSE-MAP.md`. Do not edit repo files.

## Question
The huum house has four (soon eight) MakeHuman people moved by `@.apps/huum/ops/huum_people_op.c` (ledger `people.pdl`, rows JOIN/TICK/SKATE/TRICK, a steering rule: turn away from solid cells, avoid each other). The owner wants them to MOVE and CHAT the way the in-house petslike pets do (`&.widgits/_shared-lib/petslike_core.c` and its apps rpg-pet, rpg-space, rpg-dust, tamagotchi family, the Ranch). Write the map of what to COPY.

## Answer these, each with `file:line` evidence you READ (mark READ / SAID / GUESS; no claim without a line):
1. **Movement.** How does a petslike pet decide where to go and when to pause (wander, idle, face a target, walk to another pet)? Which function, which data rows (`RULE`s?), is it deterministic from the ledger? What would huum_people_op have to add to stop and face a person it meets, and then walk on?
2. **Chat.** The greet event pages (`events/greet_<pet>/` hi0..hi3 and re0..re3, command `pet_says <pet id> <chat line> <spoken line>`): the exact file shape of one page and one row, how a page is chosen (trigger), what the verb writes (ledger row? `SAY`?), what `{other}` does, who plays the answer.
3. **Clock.** The game-clock row `AT | pet_say | 00:00 | every:30min` (petslike_core.c near line 1808): how a game-clock tick fires a pet to speak; what a huum tick could call the same way.
4. **Voice.** `&.hq-apps/voice-fx/ops/voice_say.c`: its arguments, what it writes (`SAY` ledger row, wav), how it plays (paplay, lock, one at a time), the `KMAP` voice mapping in `@.apps/pet-trainer/voices.pdl` (a voice KEY maps to a Kokoro voice). What happens when two people speak at once?
5. **Tier rule.** The Ranch pet-chat design (search `17.ai` and `16.game` for "Tier 0"): lines from templates and the ledger, a model only rephrases. Quote the rule in one sentence.
6. **Reuse table.** A table: what huum needs (stop and face a neighbour, a greeting pair, an idle remark, a spoken line, a ledger row, cooldown so they do not talk forever) -> the existing piece to reuse (file:line) -> what must be new. Mark anything you could not find as NOT FOUND (with the searches you ran) so we do not rebuild it.

## Rules
No Python. Judge yourself: every table cell has a `file:line` or NOT FOUND. Say percent done at 25 / 50 / 75 / 100. `REPORT.md` is not needed; the map is the report.
