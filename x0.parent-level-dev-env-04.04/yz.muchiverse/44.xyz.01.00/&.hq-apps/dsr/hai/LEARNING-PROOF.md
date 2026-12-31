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

# Appendix: the real output and how each part works

## How hai answers
A state machine over a ledger, no neural network. It matches your words to meanings it was taught; confidence = share of content words matched x trust in that meaning. It only proposes commands.

### A real chat
```
you> what is flip
You taught me about "flip": You told me: buy cheap against book, sell when it is dear again. Do not count on more than a 10 to 100 percent jump, and it can go down, so act. (confidence 50%)
  why: you taught me "flip": 1 hit of 1 content words x trust 0.50 = 50%
you> tell me your strategy
You taught me about "strategy": You told me your loop: find stocks near book value, buy and flip them; buy goods and bonds low and sell high; then start a bank, start a company and buy others with it. (confidence 50%)
  why: you taught me "strategy": 1 hit of 1 content words x trust 0.50 = 50%
```

### Proposing and playing
```
you> play 7
For "play" I would propose: hai/play-win.ps1 -Seed 7. I only propose it; I never run anything from this chat. (confidence 100%)
  why: you bound "play" to the action dsr.play, so I propose its command as text (certain: you told me; nothing is executed)
Run it? (y/n)> y
robot     median/yr   won  broke   moves refused   (1 games of 36 months, 1155 presses, 12 s)
hai           38.0%     1      0     216       0
digest 6b8bb91877ad9e6f  clicks 0  waited 0 s
rules broken: 0
hai made 216 moves. The first ten:
  buy COBB 104
  buy SWBD 66
  buy HOPY 62
  buy HUMM 43
  buy SWCH 59
  buy GUSH 42
  buy ALEM 43
  buy SOAP 61
  buy SWCH 42
  buy HABR 20
worth at the end, in dollars: 26,281 (started with 10,000)
every move is in C:\Users\jbro8\tools\hai\games\game-7.log
```

### Asking why
```
you> why did bot-2 buy?
In month 15, bot-2 chose to buy 100 shares of WIND for itself (score 182; doing nothing scores 100). Why:
  for:     the price is 49% under book value  (under, +98)
  for:     its general taste for buying shares  (buy, +60)
  for:     the analyst rates it +1 (+2 strong buy, -2 strong sell)  (good, +30)
  against: its return on equity scores -6  (roe, -6)
In month 23, bot-2 chose to have its holding company buy 100 shares of WIND (score 236; doing nothing scores 100). Why:
  for:     the price is 50% under book value  (under, +100)
  for:     its general taste for having its company buy  (cobuy, +60)
  for:     the analyst rates it +2 (+2 strong buy, -2 strong sell)  (good, +60)
  for:     it already holds 10% of that company's shares  (owned, +10)
  for:     its return on equity scores +6  (roe, +6)
  (bot-2 has 2 earlier such moves on record)
```

### Teaching one weight
```
you> lesson: buy under book more
I read that as MORE: how much being under book value counts when buying.
  The weight "under" would go from 2 to 3 (+1).
This is for the computer players of this custom game.
Teach it? (y/n)> y
Taught.

you> why did bot-2 buy?
In month 15, bot-2 chose to buy 100 shares of WIND for itself (score 182; doing nothing scores 100). Why:
  for:     the price is 49% under book value  (under, +147)
  for:     its general taste for buying shares  (buy, +60)
  for:     the analyst rates it +1 (+2 strong buy, -2 strong sell)  (good, +30)
  against: its return on equity scores -6  (roe, -6)
  The weights have changed since that move, so the pluses and minuses are as it would judge now.
In month 23, bot-2 chose to have its holding company buy 100 shares of WIND (score 236; doing nothing scores 100). Why:
  for:     the price is 50% under book value  (under, +150)
  for:     its general taste for having its company buy  (cobuy, +60)
  for:     the analyst rates it +2 (+2 strong buy, -2 strong sell)  (good, +60)
  for:     it already holds 10% of that company's shares  (owned, +10)
  for:     its return on equity scores +6  (roe, +6)
  The weights have changed since that move, so the pluses and minuses are as it would judge now.
  (bot-2 has 2 earlier such moves on record)
```

## How a move is chosen
```
A move's score is a weighted sum:   score = Σ weight(f) × fact(f)
brain_op takes the highest. Doing nothing ("pass") scores 100.

bot-2, month 15: buy 100 WIND          (state\botwhy.txt)

  fact          value   weight   product
  buy               1  ×    60  =     60
  under (% below)  49  ×     2  =     98
  good (analyst)    1  ×    30  =     30
  roe              -6  ×     1  =     -6
                                 -------
  score                              182   > 100, so it buys

After "lesson: buy under book more" (weight 2 -> 3):
  under            49  ×     3  =    147   -> score 231
```

## The learning rule
```
The learning rule  (ops/dsr_player_op.c, "tune")

best = play(w, games A), play(w, games B)     # mean growth a year
repeat 60 times:
    k    = a random weight
    old  = w[k]
    w[k] = old ± a step (about half its size)
    new  = play(w, games A), play(w, games B)
    if new.A > best.A  and  new.B >= best.B:
        best = new                 # kept
    else:
        w[k] = old                 # back

Stochastic coordinate hill climbing, with a second set of games
as a guard. No gradient, no network. ~30 readable weights.
6 runs -> the one best on separate games is chosen ->
tested once on 40 games nothing had touched.
```

## Raw training log
```
Raw training log, run 1  (try | weight | old | new | games A % | games B % | verdict)

0|start|0|0|26.2|28.3|kept
1|repay|53|27|26.2|0.0|back
2|futend|10|5|26.2|0.0|back
3|trim|10|15|26.2|0.0|back
4|futs|-5000|-7500|26.2|0.0|back
5|fresh|-200|-100|26.2|0.0|back
6|bad|4|5|26.3|28.2|back
7|turned|5|6|26.2|0.0|back
8|gain|2|3|25.7|0.0|back
9|trim|10|5|26.2|0.0|back
10|opt|-5000|-6250|26.2|0.0|back
11|fresh|-200|-250|26.2|0.0|back
12|under|2|3|29.2|24.3|back
13|futend|10|15|26.2|0.0|back
14|gain|2|1|29.1|29.0|kept
15|gain|1|0|31.3|31.2|kept
16|repay|53|79|31.3|0.0|back
17|sell|20|10|33.0|29.0|back
18|fresh|-200|-300|31.3|0.0|back
```

## Six runs
```
Six runs: practice score against separate games

  run   practice games (A / B)    12 separate games
   1       31.3%  / 31.2%              37.2%   <- chosen
   2       28.3%  / 28.6%              30.2%
   3       47.3%  / 37.3%              29.3%   <- best practice, worst here
   4       43.1%  / 44.7%              34.0%
   5       34.1%  / 25.3%              30.7%
   6       25.4%  / 32.8%              32.6%
```

## Why it works
```
Why it works: what changed in behaviour, same 40 unseen games

  moves made            untrained     trained
  sell                        486         268     -45%
  sell own holding             13           9
  buy                        6939        6702
  buy more                    148         382    +158%

  The one change in the weights:
      WEIGHT | untrained | gain | 2
      WEIGHT | hai       | gain | 0
  "gain" = how much a paper profit argues for selling.
  It now holds its winners and adds to them.
  (Likely also less tax and fee drag; not measured.)
```

## Statistics on the 40 unseen games (trained minus untrained, growth a year)
32 better, 8 worse. Mean +6.3 points (95% bootstrap interval +4.7 to +7.9), median +7.4, worst -4.9, best +17.3. One-sided sign test p = 0.0001.

Per game, largest first:
```
17.30 16.65 15.17 12.40 11.85 11.83 10.79 9.69 9.62 9.50 9.49 8.98 8.38 8.05 8.03 7.97 7.81 
7.79 7.71 7.46 7.28 6.90 6.27 6.27 5.57 5.54 5.24 4.77 4.63 1.97 1.97 1.91 -0.02 -0.23 -0.34 
-0.64 -1.31 -2.38 -3.03 -4.93
```
