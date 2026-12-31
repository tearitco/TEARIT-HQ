# Robot players: fake testers for any house game (2026-12-29)

Asked for by the owner: the AI that runs companies and the relay driving should become fake tester players, reusable in house, that know the basics (buy low, sell high), run on a state machine, fire many chains and fail nicely; use them for tests instead of an agent driving by hand; improve them or throw bad ones out.

## Use these first
Before an agent plays a game by hand to test it, run the robots. Five of them play three years at one desk in about 20 seconds, for no tokens. Drive by hand only what they cannot reach, then teach it to them.

## The parts (all built on what the house had)
| Part | File | What it is |
|---|---|---|
| Chooser | `_shared-lib/ops/brain_op.c` | The one shared AI chooser. Now it can also be included as code (`BRAIN_LIB`). Never write a second one |
| Engine | `_shared-lib/player_core.c` | Knows no game. State machine, chains, tidy up, rest a move that keeps being refused, log |
| Machine and chains | `<game>/players.pdl` | `STATE`, `CHAIN`, `STEP`, `TIDY`, `LIMIT` rows. Data, no code |
| Robots | `<game>/players/<name>.pdl` | One personality each: `WEIGHT` rows |
| Game side | `<game>/ops/<game>_player_op.c` | Seven small functions, listed at the top of `player_core.c` |
| Rules check | `dsr/ops/dsr_rules_check.h` | What must be true after every press, whoever made it |
| Hands | `dsr/ops/dsr_relay.h`, `dsr_window.h` | Plays through the real window: finds a button by its words, clicks, types in the number box |

The machine: answer what is waiting, look, pick, press the chain, check the ledger, tidy, take note, again; then end the turn. A refused press ends that chain only. The move is not tried again that turn, and after three refusals that kind of move rests six turns. A move the robot thought legal and the game refused is written down with the game's own words: it is a wrong list or a bug.

Robots may only use what a player can read on the screen, and only press what a player can press. No cheats.

## Run (market desk; build with `ops/build_dsr_manager.sh`)
    dsr_player_op league <dsr folder> <scratch> <log> <seed> <games> <months> <cash> bargain,raider,dice
    dsr_player_op tune   <dsr folder> <scratch> <log> <seed> <games> <months> <cash> <robot> <rounds>
    dsr_player_op relay  <dsr folder> <desk folder in a TEST house> <log> <seed> 1 <months> <cash> <robot> <test house>
    dsr_player_op market <dsr folder> <scratch> <log> <seed> <games> <months> 0 nobody      (nobody plays; measures how prices move)
Always a scratch folder. Exit 1 = a rule of the game broke. The log has every move, refusal, game, and `GAIN` rows (what a kind of move earned with no time passing: a move that always gains is a hole in the game).

## The robots
| Robot | Style |
|---|---|
| dice | Control. No opinion, any legal move. A robot that cannot beat it knows nothing |
| saver | Control. Bonds, then waits |
| bargain | Buys good companies under book, sells dear |
| trader | Goods and bonds, low against their own average. No futures: they broke it once in each of three test batches |
| builder | Starts a company, runs it, sells its stock, starts again |
| raider | Takes control of cheap companies and uses their cash. It used to borrow and merge a lot, and lost by it |
| bear | Shorts the dearest stock |
| gambler | Options and futures on borrowed money. Kept to test those, not because it is good |

## Improve or trash
`tune` changes one weight at a time and keeps it only if the robot does better on its games and no worse on games it was not tuned on. It never overwrites a robot: it writes `<name>.new.pdl`, and copying that over is a decision. A robot that stays below dice and tests nothing of its own is deleted.

Yearly growth, middle game of six (36 months each, seeds none was trained on, new prices): bargain 19, raider 17, trader 8, builder 3, gambler 3, saver 2, dice 1 (broke once), bear minus 26. Rough numbers: six games is few. No rule of the game broke. bear stays because it is the only one that tests short selling hard.

The raider went from minus 20 to plus 17 by hand, not by the tuner: it stopped borrowing and merged less. One weight at a time does not find a change that needs two.

## Teach another game
Copy the shape of `dsr_player_op.c`: include the game's code and `player_core.c`, write the seven functions, a `players.pdl` and two robots, one of them dice. Start with dice: it finds wrong lists and broken rules fastest.

## What this first day taught
- Testing a verb is not testing a button. Every rule test passed while "Elect Me As CEO" was missing from the window. The relay robot found it in one minute, because it may only press what is on the screen.
- When a robot earns a lot, ask whether it is clever or the game is wrong. Measure moves with no time passing first, then what happens to prices over a year.
- When a robot earns nothing, ask the same question.
- Example: bargain earned 80 to 96% a year. The game was wrong: our invented price rule lifted nearly every cheap stock. The real rule was read from the classic (prices follow earnings, not book) and built as rule 4. All robots lost money at once and had to learn again. The honest yardsticks under rule 4, over ten years without borrowing, 15 games: an equal share of every company with its dividends earned 2 to 15% a year, buying goods 20% under their usual price and selling 10% over it 6 to 13%.
- A chain must be the whole path a person takes, from the main window. Four chains used verbs no button carries (merge at 30%, a call at today's price, a startup's industry without the Yes before it, options sold by number). They worked in every direct game and none worked in the window.
- Two facts must not share a name. `run` meant both "this move runs a company" and "how far the price has run up", so the builder sold short for months.
- A virus scanner reads a changed ledger again at every opening (10 ms). Keep it open in a test tool.
- Not tested on Linux yet: `dsr_window.h` finds windows there by pid only.
