# Dumb learning works: what hai-cli's player learned, and how we know (2026-12-30)

## The claim, no bigger than the evidence
hai's player got better at our market game by the dumbest method there is: change one number, keep it if the score went up, put it back if not.
On 40 games it had never seen, it beat its own untrained self. **That is learning.** No neural net, no GPU, no training data, no theory.

## Why you should care
Learning needs four things: behaviour that can change, a score that cannot be talked into anything, a way to keep or undo a change,
and a test on data the learner never saw. None of the four asks for a clever method. If a team cannot show these four with a simple
method, a more complicated method will not show them either; it will only make the failure harder to read.
Start dumb. Make the clever thing beat the dumb one on unseen games before anyone believes it.

## The setup
- **The game:** Desk Street Raider, our own market simulation. The score is net worth after 36 months, from 10,000 dollars.
- **The learner:** a player that scores every legal move with about 30 readable weights and takes the best one. It sees only what a person can see and presses only buttons a person can press.
- **The start:** weights written by hand from the owner's own way of playing (`hai/untrained.pdl`).
- **The method:** one weight at a time, 60 tries, a change is kept only if it helps on two sets of games. Six such runs, different random games.
- **The rule written first:** `hai/PASS-BAR.md`, before training.

## The result (40 unseen games, same games for everyone)
| Player | Median growth a year | Went broke |
|---|---|---|
| hai after training | **32.9%** | 0 of 40 |
| hai before training | 26.3% | 0 of 40 |
| bargain (plain buy-cheap robot) | 20.6% | 0 of 40 |
| dice (random moves) | -8.5% | 13 of 40 |

Game by game, trained hai ended richer than untrained hai in **32 of 40** games, and richer than bargain in 35 of 40. No game rule was broken.

## What it learned
One number: the weight on `gain` (how much an existing profit argues for selling) went from 2 to 0, in two kept steps (tries 14 and 15).
In words: **stop selling something just because you are up.** It still sells when the price is high against book value.
Nobody told it that. It is a single readable row you can check, argue with or undo.

## The trap the unseen games caught
One of the six runs reached 47% a year on its practice games, the best practice score by far. On separate games it was last (29.3%).
It had learned its practice games, not the market game. Without unseen games we would have shown you that one.

## What this does NOT show
- Nothing about real markets. It is our simulation.
- A small method: it can only re-weigh moves and facts it was given. It cannot invent a move or a new fact.
- A modest gain (6.6 points of median growth), on 40 games of one game length.
- hai the chat did not learn by itself from talking. hai holds the owner's words, explains moves and takes lessons after a yes; the measured learning is in its player's weights.

## Do it again yourself (Windows)
    dsr_player_op tune   <dsr folder> <scratch> <log> <first seed> 4 36 10000 hai 60
    dsr_player_op league <dsr folder> <scratch> <log> 900000 40 36 10000 hai
Training takes about 100 minutes a run on one core; the unseen test about 10 minutes.

## Next steps, cheapest first
1. Train on more games per try, so luck fools it less.
2. Let it try facts it does not weigh today.
3. Only then try something cleverer, and make it beat 32.9% on fresh unseen games.
