# AI harnesses: rules, pal, RL and IRL, and what hai-cli can do with it (2026-12-31)

## Short answer
- **IRL works on this desk.** A new player learned only by watching another player's choices. From **one** 36-month game of choices it scored a median **32.0%** a year on 40 unseen games. Its teacher scored 32.9%. The untrained starting player scores 26.3%.
- **For hai-cli it is feasible.** The missing piece is a recorder for a *person's* moves. The learner is built.
- **pal fits as the outer loop.** It should order the steps. It should not hold the game logic.

## IRL: what was built and measured
`irl` here means inverse reinforcement learning: find the values that explain someone's choices, then act on those values.

`_shared-lib/ops/irl_op.c` is an averaged structured perceptron (Collins, 2002). For each decision it sees every move that was on offer, with the facts of each. If its weights would not pick the teacher's move, it adds the facts of the teacher's move and subtracts the facts of its own. Each fact is first divided by its largest size.

| player | learned from | median growth a year, 40 unseen games | picks the teacher's move (held-back decisions) |
|---|---|---|---|
| untrained | hand-written | 26.3% | not measured |
| teacher (`hai`) | 60-try hill climbing, best of six runs | 32.9% | (is the teacher) |
| copy, one game | 216 decisions | 32.0% | 79.5% |
| copy, six games | 1,296 decisions | 32.9% | 80.4% |

Against the teacher on the same 40 games, the six-game copy ended higher in 21 and lower in 19. The one-game copy ended higher in 18 and lower in 22.

Read these with care:
- The teacher is a machine that scores the same facts in the same way. That is the easiest possible case for IRL.
- "Held-back" means every fifth decision of the demonstration games, not separate games. The growth figures are on separate games.
- About one choice in five differs. Some of those are likely ties between equal moves; that was not measured.
- This version looks at one decision at a time. It does not reason about what a move leads to later. Full IRL does.
- Without the divide-by-largest-size step the first fit matched only about 47% and played worse (24.6%, fitted on part of the data). Scale your facts.

### Run it
From `&.hq-apps/dsr/hai` in PowerShell, after building `irl_op` and `dsr_player_op` into their `+x` folders:

    $env:PL_DEMO='irl-demo.txt'; & '..\..\..\&.widgits\_shared-lib\system\+x\prisc+x.exe' irl-demo.pal
    Remove-Item Env:PL_DEMO; & '..\..\..\&.widgits\_shared-lib\system\+x\prisc+x.exe' irl-learn.pal

`irl-learn.pal` writes `players/copy.pdl` and checks it on one unseen game. The 40-game figures were run directly, because they take longer than the runner waits.

## Suggestions for writing the harness in pal
What the runner does today (read from `prisc+x.c`, and the first one seen happening):
1. **On Windows, `exec` waits at most 30 seconds, then goes on and leaves the program running.** A program on the custom-op path gets 4 seconds. The first version of `irl.pal` fitted a half-written file because of this, and nothing reported an error.
2. `exec` throws away output and exit status. A pal cannot ask "did that work?" from the call itself.
3. Every child gets the runner's environment. `PL_DEMO` set for one step was set for all of them, so test games were recorded as teaching data.
4. Arguments split on spaces. Paths are relative to the .pal file.

So:
- Keep each step short. Do one game per `exec`, as `irl-demo.pal` does.
- Make each op write a last row (`DONE|...`) and treat a missing row as failure. Check it in the next op.
- Use one pal per environment setting. Record in one pal, learn and test in another.
- Keep the layers apart: **pal** orders the steps; **.pdl rows** say what the states, limits and button chains are; **C ops** do the work.
- Do not rewrite `players.pdl` as assembly. The rows are shorter, readable and already tested.

Worth proposing to the owner of the shared VM (not changed here): a setting for "wait until it ends", and an exit status a pal can branch on.

## Rules for writing AI harnesses
1. **Same buttons as a person.** The player presses the game's own verbs. No private shortcuts.
2. **List legal moves in one place**, each with the facts it is judged on. A legal move the game refuses is a bug to report.
3. **Check the ledger after every move.** A press that returned is not a move that happened.
4. **Fail nicely.** Stop the chain, put the screen back, skip that move for the turn, rest a kind of move that keeps failing, and end the turn.
5. **Put a limit on every loop.**
6. **Fixed seeds.** The same run must give the same digest.
7. **Three sets of games:** learn, choose, test. Test once.
8. **Always run controls:** the untrained player and random moves.
9. **Report rules broken and moves refused** beside the score.
10. **Test the build you think you are testing.** Copied folders with old programs tested old screens once.
11. **A failure under heavy load is rerun alone** before it is called a bug.
12. **The AI proposes. A person says yes.**
13. **Keep the raw logs** and every move, so a claim can be checked.

## RL suggestions
- Today: hill climbing. Change one weight, play, keep it if better. In run 1, two changes were kept in the logged tries.
- Next cheap step: the cross-entropy method (try many weight sets at once, keep the best tenth, repeat). It can change several weights together.
- **Start from IRL, then improve with RL.** A watched person gives a starting point; games then tune it.
- A better ceiling needs better facts (market cycle, bond yields, tax due). Learning can only weigh what it can see.

## hai-cli: feasibility of learning from you
| piece | state | size |
|---|---|---|
| learner (`irl_op`) | built, measured | done |
| record of choices with what was on offer | built for robot players (`PL_DEMO`) | done |
| the same for a person at the desk | not built: each button sequence has to be matched to one legal move | the main work |
| "learn from my game" in hai chat | not built: an `/act` binding to the learn step | small |
| show what it learned in plain words, ask y/n | the teach and why commands already do this for single weights | small to medium |

Expect a person to be much harder than a machine teacher. You use timing, cycles and tax that the facts do not fully carry, and no one chooses the same way every time. So agreement well below 80% would not be a surprise. That is a guess until it is measured. The first test should be: record one real game of yours, fit, and see how often it picks your move on a second game.

Order of work: recorder, then one real game from you, then the fit and the report, then the hai command.

## The game reviewer (epochs and gradients): built, and it has not learned yet
`_shared-lib/ops/review_op.c` reviews games after they are played. Each epoch it plays the same 16 games twice, once exploring (a move is drawn with odds exp(score/temperature), set by a `temp` weight row) and once straight, then moves the weights by the gradient of those odds. This is policy-gradient learning. It is the same softmax and backpropagation a transformer uses, with one linear layer and no attention.

Two 30-epoch runs from the untrained player, checked on 12 games it never trained on:

| review | check games, start | best later | end |
|---|---|---|---|
| one score per whole game | 32.0% | 32.1% | 28.3% |
| each decision scored by the next 36 choices of net worth | 32.0% | 30.9% | 30.2% |

Neither is a real gain. On the 40 unseen games the kept player of the second run is the untrained one, 26.3%. So use IRL or hill climbing for now.

Likely reasons, none of them tested: few games for how much luck there is in one; a choice pays off later than the review looks; exploring draws many poor moves. Worth trying next: many more games, a learned estimate of what a position is worth to compare against (actor and critic), and starting from the IRL copy.

It runs far longer than the pal runner waits, so start it directly: `review_op <player op> <game dir> <work dir> <start.pdl> <name> <epochs> <games> [temperature] [rate]`. It writes per-game notes to `review.txt`.

## References
Ng and Russell, *Algorithms for Inverse Reinforcement Learning* (2000). Abbeel and Ng, *Apprenticeship Learning via Inverse Reinforcement Learning* (2004). Ziebart and others, *Maximum Entropy Inverse Reinforcement Learning* (2008). Collins, *Discriminative Training Methods for Hidden Markov Models* (2002).
