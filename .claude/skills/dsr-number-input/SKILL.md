---
name: dsr-number-input
description: How a player types a number in Desk Street Raider (the <cli_io> box), how an agent drives it, and the rule that every window asking for an amount must have one. Read before adding or changing any buy, sell, borrow, option, futures, goods, bond, hedge or management window in &.hq-apps/dsr.
---

# Typing a number in Desk Street Raider

## The rule (jb, 2026-12-29)
Buying and selling is done by TYPING A NUMBER in a `<cli_io>` box. Percent and "all" buttons are extras: they may stay, but never stand alone. The original game asks "how many", so a window with buttons only is not parity, and the buttons may be removed later for strictness while the box stays.

For every window that asks for an amount:
1. The box is the FIRST line, above any preset buttons. The nav cursor is usually on it, but not always: a reused window can keep the old cursor place, so look.
2. Its label is a question with its unit and ends in a colon and a space: `How many shares to buy? Type a number: `. The typed digits are drawn straight after the label.
3. It uses class `num-${th}`, not `btn-${th}`: it must not look like one more button (jb missed it when it was the last line and looked like one).
4. A number that is too large or not a number is refused with a message that says the limit. Nothing is cut down silently. One exception, on purpose: repaying more than is owed pays the debt off.
5. A confirm window with the price, the fee and the total follows.

## Where the boxes are
- `popup.xhtpm`: written out by hand (`tbuy`, `tsell`, `tborrow`, `trepay`, the `typed` boxes). Repeat `ab` holds the shared amount box (hedge, options sold short).
- `ops/dsr_howmany.h`: the "how many?" and "sure?" windows for corporate bonds, advances, stock offered, business assets sold or offered, and the advisor fee (reports `hmq<k>`, `hmc<k>q<n>`; verbs `hmn`, `hmp-<percent>`, `hmyes`). Add a kind there before writing a new window by hand.
- `ops/dsr_*menus.h`: `mn_type("<verb>", "<label>")` gives a generic window its one box (repeat `bx`, drawn before the buttons). `mn_amount(d)` gives the Amount button and the box together.
- Two kinds of verb. A window's own verb (`tbuy 37`) goes on to a confirm window (`tbuy 37` writes `ASK|buyn-37`; `ask-yes` then writes the `TBUY` row). Borrowing and repaying have no confirm. `typed 37` writes `AMT|5|37` in the ledger, and the next trade button uses it (`d.amt == 5`, the number is `d.typed`). An op that computes a size must look at `d.amt == 5` first.

## Add one
1. Generic window: call `mn_type`. Hand-written window: add a `<cli_io id="x${zi}" target_id="x${zi}" ... class="top w10 ${sz} num-${th}" action="'${PKG}/ops/+x/dsr_op.+x' 'verb'"/>` row FIRST in its repeat. `${zi}` is only the desk size ("m" or nothing). The renderer empties the box when Enter is pressed (`default_cli_io_handle_key` in `_.monads/_.livedesk-taskbar/ops/khtpm_core_render.c`).
2. In the op, read the typed text (last argument), refuse bad input with a reason, and write one ledger row.
3. Replay the old games: a size limit added to a ledger row must accept every row that was accepted before.
4. Add a case that sends the verb with a typed number, one that is too large, and one that checks the box is in `state/pop_ui.txt`.

## Drive it
From the command line: `dsr_op.+x <verb> <package dir> <house dir> <number>`, for example `tbuy ... 37`. This tests the op, not the box.

By the relay (this tests the box, house nav driving):
1. Take the number in the window's title (`#21448`). That process owns the relay file `#.desktop/entity_menu_history/<that number>.txt`. The desk window and the small window can be two processes; keys sent to the wrong file do nothing. Append only.
2. Look at a picture first: `[>]` marks the cursor. If it is not on the box, move to the box's nav number.
3. `KEY_PRESSED: 13` arms the box (it shows `[^]`). Then one line for each digit (`KEY_PRESSED: 51` is 3, `55` is 7). Then `KEY_PRESSED: 13` sends it.
4. The confirm window opens, usually with the cursor on Yes. Look, then `KEY_PRESSED: 13` again.
5. After a shared `typed` box the window stays open AND the box stays armed: send `KEY_PRESSED: 27` (Esc) before moving to a trade button, or your keys go into the box.
6. Prove it: the last ledger row, for example `TBUY|NIMB|37|2469`, and an opened picture.
Digits sent BEFORE the box is armed are nav jumps and press other buttons.

By mouse: one click on the box arms it, then type and press Enter.

## Traps
- With a company you control on the desk, Buy Stock opens that company's window, whose first box asks for a SYMBOL. Digits typed there give "No company found with stock symbol 37". Press Player, or "Buy ... for Yourself", to trade for yourself.
- A typed amount stays in force (`AMT|5|n`) until the Amount button or another typed number changes it. Show the number in the window.
- Never test in jb's own game. Use a scratch copy.

- A box is not proof that the number is used. Hedge showed "Amount: typed 3" and traded 100 lots; Offer To Sell Stock and the swap form ignored the number too (found by a second reader, fixed 2026-12-29). For every box, check the number in the LEDGER ROW.

## What was tried (2026-12-29, scratch copy, small size, Night)
Bought 37 shares by keys only (confirm window, row written). Typed 12 to sell and got the right confirm window. The windows that had no box until then: Sell Options Short, a company selling options, Hedge.

## What the reader accepts (2026-12-29)
Whole numbers, also `1,000` and `$1,000`. A comma in the wrong place is refused. Shares, lots and percents: up to 999,999,999 (`dsr_typedval`). Dollars: up to nine trillion (`dsr_typeddol`), only where the sum is compared with what there is BEFORE anything is multiplied by it.

## Still without a box
The number of computer players (none, one or two): it steps.

## Two traps in the box itself (2026-12-29 evening)
- **Old numbers come back.** The shared window program keeps what was typed in a box as long as it finds the same box again, and it finds it by `target_id` first, then `id`. Type 20, press Esc, open the window again, type 20: the box said 2020. So every box in `popup.xhtpm` ends its `target_id` in `-${bxn}`, a count of the windows opened (`opens` in `dsr_core.h`). A new box needs it too. Changing only `id` does nothing.
- **Keep the question short.** At the small size the box shows about 38 characters, question included. "How many dollars? Type a number: " left room for four digits. Ask "How many dollars? " and photograph it with 1,234,567 typed in.
- Test it as a person would: type, leave, come back, type again, Enter, then read the ledger row.
