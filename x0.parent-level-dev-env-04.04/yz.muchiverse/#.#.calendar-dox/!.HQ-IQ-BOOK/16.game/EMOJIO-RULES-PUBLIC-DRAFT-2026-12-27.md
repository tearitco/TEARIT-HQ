# 🎲 Emojio: a board game you play with emoji (public rules draft, 2026-12-27)

**Status: a design. Nothing here is built or playtested.** Every number is a starting guess to be tuned by playing. This page uses only generic pieces and rules; it contains no story, characters or private notes.

## What it is
Emojio is a turn-based, chess-like board game for two players (an AI can be one of them). The board, the pieces and the moves are all written in emoji, so you can play in a terminal, a chat window or a phone message, and a screen reader can read it aloud.

## The board
A 10 by 10 grid. Columns are A to J, rows are 1 to 10. Each square shows one emoji.

| Square | Emoji | Meaning |
|---|---|---|
| floor | ⬜ | anyone can enter |
| wall | 🟫 | blocks movement and sight |
| water | 🟦 | blocks everyone except the 🐎 and 🦌 riders |
| grass | 🟩 | floor that hides a piece at night |

## The pieces
Each side has 8 pieces: 1 ruler, 2 guards, 2 archers, 1 mage, 1 rider, 1 worker.

| Role | Side A | Side B | Idea |
|---|---|---|---|
| ruler | 👑 | 🐲 | lose it and you lose the game |
| guard | 💂 | 🐺 | strong close fighter |
| archer | 🏹 | 🦅 | attacks from 2 to 3 squares away |
| mage | 🧙 | 🦉 | slow, hits several squares |
| rider | 🐎 | 🦌 | moves far, weak in a fight |
| worker | 🧑 | 🐗 | gathers coins, builds, carries |

Each piece has **hp** ❤️, **energy** ⚡, **hunger** 🍗 and **loyalty** 💞. All start full.

## A turn
1. You get **2 actions**, then your turn ends.
2. After both players have played, **one game hour passes**. Hours 1 to 12 are day 🌞, 13 to 24 are night 🌙.
3. At night, a piece can only see enemies within 2 squares, and every piece loses energy faster.

## Your actions
| Emoji | Action | What it does |
|---|---|---|
| ➡️ | move | walk up to your energy-limited range |
| ⚔️ | attack | hurt a piece next to you (or in range for 🏹 and 🧙) |
| 🔓 | win over | try to turn an enemy piece to your side (see loyalty) |
| 🤝 | trade | swap coins or supplies with a piece next to you |
| 🛡️ | defend | halve damage until your next turn |
| 💤 | rest | recover energy and a little hp; the piece skips its turn |
| 🍗 | eat | spend a supply to restore hunger |
| ⏭️ | pass | do nothing |
| 🏳️ | resign | give up the game |

Looking at any piece's status is free and does not use an action.

## Bodies and needs
- **Energy** limits how far a piece can move and how hard it can hit. Moving and attacking use it up; resting restores it.
- **Hunger** falls a little every hour. Below 30%, the piece loses hp and energy until it eats.
- A piece at 10% hp or less is **knocked out**: it cannot act but can be helped back up. At 0% it is out of the game.

## Loyalty and winning a piece over
Each piece has **loyalty** 💞. Using 🔓 on an enemy next to you lowers its loyalty by an amount based on your piece's charm. If it reaches zero, the piece joins your side. Pieces that are hungry, tired or knocked out are easier to win over. You cannot win over a ruler.

## Coins and trade
Workers gather 💰 from marked squares. Coins buy supplies (🍗 food, 🩹 bandages). Prices go up when many supplies are bought in the same hour, and come back down slowly. Trading is only between adjacent pieces.

## Winning
- Capture the other side's ruler, **or**
- the other side has no pieces that can act, **or**
- the other side resigns or runs out of its time limit (default 2 minutes per turn).

## Playing it
- **Writing a move:** piece, square, action, target, for example `🧙 B4 ➡️ C5`.
- **Seeing the board:** the game prints the grid and a status line for each piece. A `list` command prints every piece by name and square for screen readers.
- **Hidden range:** the game does not show how far a piece can move. You learn it by playing, like in chess.
- **Illegal moves are refused** with a plain reason and cost nothing.

## Playing the computer
The computer chooses from the legal actions using a **personality**: a set of weights such as "likes attacking", "likes trading", "plays safe". You can pick a personality and a difficulty. Higher difficulty makes the computer's pieces stronger; it does not make it a smarter planner, and the game tells you so.

## What is not decided
- Whether the day is 12 or 24 hours long.
- Board size, number of pieces and every number above.
- Whether to add a fourth and later bigger board for 4 players.
- Emoji width: the game will only use emoji that render as one square wide in common terminals.

## Contribution note
This is a design draft, free to discuss and revise. It does not describe a finished game.
