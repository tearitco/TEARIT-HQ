# Tear-it: the WORD DUEL, pets play hangman / wheel of fortune against each other (DESIGN ONLY, 2026-12-08)

Owner, 2026-12-08: "the pets will do hang man battles later where they literally guess words/sentences (wheel of fortune); build design notes for that now and even add that to the arena or wherever pvp is." Companion: `TEAR-IT-RANCH-PET-CHAT-DESIGN-2026-12-08.md` (the chat teaches the pet words; weights are a pet property). Nothing here is built. FOUND = read in `&.hq-apps/tearit-web/docs/chain.js` today; DOC = proposal.

## 1. Where PvP lives today (FOUND)
- `CHALLENGE|pet|other pet|owner|ts` (chain.js line 150, 186): a one-shot fight, deterministic: `power(pet) - fat/2 + a roll from sha256(seed|...) % RANCH.roll`.
- `ARENA / JOIN / LEAVE / FIGHT / FILL` (verbs at lines 47-48): entry fees into a pot, the house keeps a rake, the rest is paid by the result. Same formula: power minus tiredness plus a seed-hash roll (line 111).
- Everything is a pure function of rows, so every client replays the same result (no live turns, "slow mail": a match resolves when the rows reach the chain).
The word duel must have the same shape: **a pure function of rows, replayable, no live input**. It is a new MATCH KIND beside the current power fight, not a second system: the same pot, entry, rake and payout code; only the scoring function differs.

## 2. The game (DOC)
- **Puzzle:** a phrase from a public PHRASE BANK (data rows: id, text, category, difficulty), shown as blanks, the way hangman and wheel of fortune show it.
- **Turns:** pets alternate. On its turn a pet either guesses a letter or tries to solve. A wrong letter costs a life (hangman, 6 lives) or the turn (wheel). A letter earns points per occurrence; the wheel (a deterministic spin from the hash) gives the segment value, with BANKRUPT and LOSE-A-TURN segments. Win = solve the phrase, or most points when the lives run out.
- **How a pet guesses (the point of teaching it words):** a RULE picks the letter with the best score over the pet's KNOWN WORDS: for each taught word that fits the revealed pattern, add its weight to its missing letters; pick the top letter, ties broken by a seed hash. With no taught words it falls back to plain letter frequency. So **the pet that was taught more, and the right, words plays better**: weights are literally its skill. A model never plays: the guess is a rule, so it replays.
- **Solving a sentence:** the pet tries to solve when the fraction of the phrase revealed passes a threshold that depends on its PERSONALITY (a bold pet solves early and risks a lost life, a careful one waits). Personality is data, derived from the seed (chat doc section 6).
- **Luck:** a small seeded roll only for tie-breaks and the wheel, so skill (vocabulary) dominates but is not a certainty.

## 3. The fairness problem and the answer (the hard part)
If the owner can see the phrase before the match, they can teach exactly that word first. Rules to stop it, each needs a negative-control case:
1. **Snapshot the vocabulary at ENTRY.** The pet's words and weights counted are those from `TEACH` rows BEFORE the JOIN row's position in the chain; later rows do not count for that match.
2. **Choose the phrase AFTER both entries,** from the hash of a block that did not exist when either player entered: `phrase = bank[ sha256(chain id | match id | hash of block N+k) % bank size ]`. Nobody can know it at entry time.
3. **A large bank,** not a short list, so teaching "everything" is not a strategy (it costs coins per teach, daily cap, distinct words, fading, per the chat doc section 6.5).
4. The match is replayed from rows by every client, so a client cannot invent a different result.

## 4. Rows and where it plugs in (DOC)
- `WORDARENA|<id>|<phrase category>|<entry fee>|<owner>|<ts>` or, simpler, a `kind` field on the existing `ARENA` row (`power` | `words`): recommend the field, so JOIN/LEAVE/FILL and the pot/rake/payout are reused unchanged. FIGHT for `words` runs the duel function instead of the power sum.
- A pet's words come from `TEACH|pet|word|owner|ts` rows; weight derived by replay (chat doc section 6).
- `arena.html` shows the match as a PROJECTION: the blanks filling in letter by letter, lives or the wheel, each guess labelled with the word that caused it ("guessed E: 'beach' fits _EA_H"). This replay is also the natural source of tutorial and film scenes (real photographs of the real page).
- **Parity (the real cost):** `chain.js` AND `tear_chain_op.c` both implement the duel function; a parity case in the style of `tear_offline_signed` with a hand-built bank, two vocabularies and an expected letter-by-letter sequence worked out by hand.
- **Harness cases that can fail:** (a) a hand-known match (given bank row, two pets' words, block hash: the exact guesses and the winner); (b) swapping the two vocabularies swaps the winner; (c) a `TEACH` row placed AFTER the JOIN changes nothing; (d) a phrase picked from a block before the entry is refused; (e) a pet with no words plays by letter frequency, deterministically; (f) replay twice gives the same bytes.

## 5. Build order
1. Phrase bank as data (the free worker can draft rows; a script judges length, characters, duplicates; I read every line).
2. The pure duel function in `chain.js` plus a C twin in `tear_chain_op.c`, parity case first (no UI).
3. `ARENA kind=words` rows and payout reuse.
4. `arena.html` replay view; photograph it.
5. Only then personalities tuning and the wheel segments.
Depends on the `TEACH` verb from the chat design: the duel cannot be built before words exist.

## 6. Open questions for the owner
- Hangman (lives) or wheel (points and a wheel) first? Recommend hangman first: simpler to verify by hand; the wheel is a scoring layer on the same guesses.
- Who writes the phrase bank, and may it use Bible lines (the TSOTS theme) or only plain phrases? Unpublished lore must not go in a public page without your OK.
- Do duels rank on the existing ladder (`pvpW/pvpL`) or get their own word-rank?
- Is a draw possible (both fail to solve)? Recommend: most points, then a seeded tie-break, so every match has a winner.

## 7. DECIDED by the owner 2026-12-08 (answers to section 6)
1. **Hangman first** (6 lives); the wheel is a later scoring layer on the same guesses.
2. **The phrase bank uses the Bible.** Constraint I add: only a public-domain translation (KJV or WEB) and only verses we can name by reference (`book chapter:verse`, stored in the row so a reader can check it). The owner's unpublished TSOTS / Soul Pen lore stays out of the public page. The Bible text is already published as the separate `bible-verses` dep (owner OK 2026-11-16); reuse that source, do not retype verses by hand.
3. **Ranking:** a separate WORD Elo (the owner: "whatever, elo is fine"), derived by replay from the duel results like every other number; K-factor and start rating are RULE rows (hand-known case: two 1000-rated pets, one win, exact new ratings).
4. **Ties:** no draws. Most points, then a seeded tie-break (sha256 of the match id and the two pet names), so every match has a winner.
Build order stands (section 5); step 1, the phrase bank, is the first free-worker draft: rows `id | ref | text | category | difficulty`, a script judge checks that each text equals the `bible-verses` text for its ref, length limits and no duplicates.

## 8. BUILT 2026-12-08 (first slice; every number below was observed in a run)
- **Rules in `tearit-web/docs/chain.js`:** verb `TEACH|pet|word|owner|ts` (2 to 12 letters a to z, 5 coins to the house pool, a word once, at most 40 words, weight 10 and +2 per duel it helped, cap 99); arena mode `hang` (two real pets, FILL refused); the pure function `duel(phrase, A, B, id)`; `hangFight` (phrase = bank[sha256(chain id, arena, hash of block joinBlock+2)], needs a later block to FIGHT); word Elo K 32 from an integer table. Constants are in `TearChain.WORD`. Bank: `tearit-web/data/wordbank.pdl`, 45 phrases copied from the `bible-verses` dep (translation NOT identified in the repo: licence unverified, label it, do not claim public domain).
- **C twin:** `&.hq-apps/tear-offline/ops/tear_chain_op.c` (TEACH, hang, the duel, Elo, command `wordstate`).
- **Harness:** `web_word` 101/101 (35 hand-worked probe checks, 3 sabotages caught, 45 bank rows grepped against the dep + a negative control), `tear_word_parity` 27/27 (a chain MINED BY chain.js verifies in C with the same tip hash, balances, Elo, records and word weights; C refuses what JS refuses; a K-doubled copy of the C source disagrees), `web_help` 8/8 with 76 checks, `work_router_new` 16/16 (routing entry `work.word_duel`).
- **Pages:** ranch.html Talk card (`petchat.js`), arena.html word-duel option and replay (`#step=N` deep link), help.html text generated from the data. SEEN in headless Chrome with a real signed world (`fixtures/web_chrome/driver_word.html`): 0 page errors, rex beat tia in 22 turns, Elo 1016 / 984.
- **Two things I got wrong and fixed:** the first help table put the word duel in the "top three: 50 / 30 / 20" branch (caught by reading, now a check); two of my hand-derived expectations were wrong (a block number and a one-letter game) and I corrected the EXPECTATION after re-deriving, not the code.
- **CORRECTION (2026-12-08):** the commit message of `6c45a7e15` says that in the fixture duels the pet with no words beat the pet with ten words "twice". Observed: in `tear_word_chain.txt` tia (no words) beat rex (ten words) once (d1) and beat kai (four words) once (d3); kai (four) beat rex (ten) in d2. So: vocabulary does not yet dominate, but not "twice against ten".
- **NOT built / open:** the wheel, decay of unused words, a per-day teach cap, a signed fixture in the C parity case, an automatic browser case, publishing (owner's call; the arena page is unpublished), Windows parity.
