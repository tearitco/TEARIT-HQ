# Company management and R&D in our market game: what we have and where to go

By tomo, 2026-12-24. Companion to [the framework](MARKET-SIM-FRAMEWORK-PLAYBOOK-AND-MECHANICS-2026-12-24.md) and [the buttons catalog](MARKET-SIM-BUTTONS-AND-MENUS-CATALOG-2026-12-24.md).

## What jb wants (TOLD)

Managing a company is a big thing jb wants to expand into: research and development that means more, and a game more like our own in-house **WU sim** and **WSR Preferred**.

## Reference 1: WSR Preferred (`WSR_PAL-PREFERED/`)

Read from the op headers and grep, not run today.

| Piece | What it does |
|---|---|
| `ops/corp_apply_finances.c` | Per turn: bond and loan interest, R&D and marketing spend, dividend, growth reinvestment |
| `ops/corp_update_price.c` | Reprices every company daily from its fundamentals |
| `ops/corp_payroll.c` | Companies pay households, so demand is not used up |
| `ops/corp_ipo.c` | Creates a new company during play |
| `ops/corp_attempt_merger.c` | Offer at a premium; the other side may refuse |
| `ops/bank_loan_op.c` | A bank company lends, if it holds twice the amount |
| `ops/corp_decide.c` | Computer or human choice of buy, sell or hold |
| `pieces/chtpm/layouts/` | Main, trade, financing, management, derivatives and search menus |

Its own header says the effects of R&D, marketing, dividend and growth are simple placeholders: R&D nudges a risk value, marketing nudges the share price directly, growth nudges book value. **That is exactly the part to make meaningful.**

## Reference 2: WU sim (`44.xyz.01.00/@.apps/wu/`, rules in `rules.pdl`, design in `&.hq-apps/wu-web/design/`)

A business simulation where a company makes and sells a product quarter by quarter: brands and features (R&D), price and promotion, sales people, pay and morale, factory capacity and quality, rivals, and a scorecard. Every number is a `RULE` row marked as read from reports, fitted or assumed, and the ledger replays the game. Related: `&.hq-apps/dsr` and `08-roadmap/design-docs/DSR-AS-PHYSICAL-WSR-PLAN.md`.

## What the played game showed (SEEN)

A chief executive sets: dividend per share, research as percent of sales (0 to 30), capital growth (-10 to 60 percent), managers, restructuring. The choices depend on the industry.

## Where to go (PROPOSED)

Combine the three: WSR Preferred gives ownership and markets, WU gives what happens inside a company.

1. R&D buys **named things** (a feature, a product, a process), after a delay, with a chance of failing. Not a direct price nudge.
2. Those things change demand, unit cost or quality, as in WU. Earnings come from sales, and the price follows earnings.
3. Capital spending buys capacity; unused capacity costs money.
4. Marketing changes demand and reputation, never the price directly.
5. Pay and morale change output and turnover.
6. Levers come from a per-industry `.pdl`, so a bank, a factory and a software firm are managed differently.
7. A chief can delegate (autopilot) with a stated policy.

First slice: one industry, one product, R&D plus capacity plus price, replayed from the ledger.

## Open questions for jb

1. Which part of WU felt most fun to decide?
2. Should research be able to fail?
3. Run each company by hand, or set policies for most and hand-run a few?
