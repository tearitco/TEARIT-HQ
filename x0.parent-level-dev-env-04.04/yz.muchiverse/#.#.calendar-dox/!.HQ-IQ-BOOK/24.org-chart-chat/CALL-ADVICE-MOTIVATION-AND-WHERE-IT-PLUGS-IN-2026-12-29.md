# Advice from the 2026-12-29 call, and what we already have for it
The advice came from an outside AI on JB's call (it cannot see our repo). JB asked: which of this have we done before, and hook it into our own loops.
| Advice | Already in the house | Hooked today |
|---|---|---|
| One owner per piece | org chart (`org_op tree`), pet keepers in `pets.pdl` | move `own` |
| Pair up on hard bugs | bonds and gifts (`bond_op`), pet sparring rows | move `pair` |
| Say small wins | motivation ledger `win` rows, Nebuli's spoken report | move `win` |
| Say why it matters | skill `ai-entity-product-vision` | move `why` |
| Learn what works (FSM + in-real-life loop) | `@.apps/motivation`: nudge, grace, win or lose, weight = (wins+1)/(tries+2) | the four moves are tried and scored like the rest |
**Not built:** file-level code owners, feature flags, pair sessions on the replay-key bug, extra clones.
**Caution:** a new move has no tries, so its weight says nothing yet.

## Review: meaningful or fluff (Boss, 2026-12-29)
| Item | Verdict | Next step |
|---|---|---|
| Replay protection by sequence number or timestamp | **Meaningful**: a live open bug (old keys replayed at start) | give it to the soldier pair; prefer a sequence or byte offset, not file time |
| A named owner for each module (CODEOWNERS style) | **Meaningful and cheap**, we lack it | one `OWNER | path | desk` table |
| Short post-mortem after a paired fix | Useful, cheap | one note per fix |
| Ownership and pairing as FSM states | A fair shape, only half said (the advice cut off) | add states only when a rule needs them |
| Feature flags | Little new: `.pdl` rows already switch behaviour | none |
| Own a piece, pair, say wins, say why | Standard management advice | already moves in the duckling loop |
| Small-talk openers | Light, fine for Hazel | none |
| In-house FSMs with IRL/RL loops, Emma clones | **JB's idea, not the advisor's** (mic mislabelled it; the advisor echoed it) | see below |

**The loop itself, honestly:** 9 finished tries over 13 moves (4 wins, 5 losses). It cannot yet tell one move from another, and a "win" is only a desk going busy, which may happen without any nudge. It becomes meaningful with (1) a no-nudge control row, (2) a win that means a finished, rerun result, (3) far more tries.
