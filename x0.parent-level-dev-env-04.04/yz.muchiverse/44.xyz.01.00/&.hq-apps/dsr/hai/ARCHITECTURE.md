# How the learning players are built (2026-12-31)

## State now
All four additions are built. The scorer is still small and every number is a named row you can edit.

    legal moves + facts (the move's facts, plus s_ facts: month, market mood, growth, rates, your cash, debt, holdings, worth, tax due)
        |
        v
    score = plain weights
          + sum over concepts ( share of each expert x how much it cares ) x concept     concept bank + mixture of experts
          + sum over attention heads  HEAD x what was heard from the other moves        attention
        |
        v
    best score wins; the chain of button presses runs; the ledger is checked

    learning (rewrites only the rows):
      review_op irl    copy another player's choices
      review_op play   own games; each choice judged against a value estimate of the position

## The parts, and where to edit
| part | rows | where |
|---|---|---|
| concepts: cheap, quality, momentum, take_profit, borrowing, control, cash_to_use, tax_due | `CONCEPT`, `BIAS` | `hai/concepts.pdl` (start), `players/<name>.net` (learned) |
| experts: good_times, hard_times, my_books | `GATE` (when it gets the say), `EXPERT` (what it cares about) | same |
| attention heads: same_kind, better_deal, make_room | `ASK`, `OFFER`, `TELL`, `HEAD` | same |
| value estimate | `VALUE` | `players/<name>.value` |
| plain weights | `WEIGHT` | `players/<name>.pdl` |

Rules of the bank:
- A concept only ever uses the facts that have a row. To let it learn a new one, add the row with weight 0.
- To switch a part off, set its `EXPERT` or `HEAD` weights to 0. With all of them 0 the player is the plain weighted sum.
- A player uses the net only when `players/<name>.net` sits beside its weights. The desk's own computer players have none.

To try a hand edit: change a row in a `.net` file and run one game with `dsr_player_op league`.

## Measured (light test only)
| player | median growth a year, 40 unseen games |
|---|---|
| untrained | 26.3% |
| trained by hill climbing | 32.9% |
| new net copying that player, 12 passes | 31.1% (picks its move 77% of the time) |

- The new parts have **not** been shown to beat the old trained player.
- The game reviewer with the new net has not been run to the end.
- No test isolates what experts or attention add.
- Learned concept weights can drift in meaning. Read the rows before trusting a name.
- Linux was not tested.
