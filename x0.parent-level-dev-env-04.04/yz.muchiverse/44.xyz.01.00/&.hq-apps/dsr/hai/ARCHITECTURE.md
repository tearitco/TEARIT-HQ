# How the learning players are built (2026-12-31)

## The whole thing on one page

    the game (ledger)                the only authority on what happened
        |  legal moves + facts       dsr_player_legal.h
        v
    scorer: score = sum of weight x fact      brain_op.c, weights in players/<name>.pdl
        |  best score (or a draw, if a "temp" weight row is set)
        v
    chain of button presses          players.pdl, run by player_core.c
        |  check the ledger row
        v
    the game (ledger)  ... next move, next month

    learning happens outside that loop and only rewrites the weights file:
      hill climbing   dsr_player_op   change one weight, play, keep if better
      IRL             irl_op          fit the weights to another player's choices
      game reviewer   review_op       after games, move weights toward choices that were followed by growth

    hai chat                          answers from a ledger, explains moves, proposes commands, asks y/n

## The parts
| part | what it is | size |
|---|---|---|
| model | one linear layer: a weight for each fact of a move | about 40 to 50 numbers |
| choice | highest score; "pass" has its own score | |
| harness | a state machine written as data rows: wake, look, pick, run, check, tidy, note, rest | |
| memory | the append-only ledger and the move log | |
| pal | orders long steps (one game per step) | |
| hai | a state machine over taught words, no neural network | |

## What has been measured (median growth a year, 40 unseen games)
| player | result |
|---|---|
| untrained | 26.3% |
| trained by hill climbing (`hai`) | 32.9% |
| IRL copy of `hai` from one game / six games | 32.0% / 32.9% |
| game reviewer, two 30-epoch runs | 26.3% (kept the untrained weights: no gain) |

## Compared with a transformer
| transformer | here |
|---|---|
| tokens of text | legal moves, each a short list of facts |
| attention: tokens look at each other | **none**: each move is scored alone |
| many layers, billions of weights | one layer, about 45 weights |
| softmax over next token | softmax over legal moves (IRL and reviewer use this idea) |
| loss and backpropagation over epochs | same step, one layer deep (reviewer) |

The good side: every weight can be read and every choice added up by hand. The limit: it cannot notice combinations ("cheap AND rates falling") or how moves relate to each other or to earlier months.

## Where a bigger model would plug in (none of this is built)
1. **More facts** first: cycle position, bond yield, tax due. Cheapest, stays readable.
2. **One small hidden layer** so facts can combine.
3. **A value estimate** of the position, for the reviewer to compare against (actor and critic).
4. **Attention over the legal moves and the last months.** This is the transformer step. It needs far more games than a desktop run has used so far.

Only the scorer would change. The legal list, the button chains, the ledger checks and the test games stay.
