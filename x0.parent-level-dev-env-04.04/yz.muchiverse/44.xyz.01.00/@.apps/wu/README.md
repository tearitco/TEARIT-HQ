# wu (in-house copy of the WU business simulation, 2026-11-29)
The in-house port of the HTML sim `&.hq-apps/wu-web/docs/index.html` (published at https://jbro885wgu.github.io/wu-sim/). Read `&.hq-apps/wu-web/design/` first: sources, formulas, decisions, assumptions.
- `ops/wu_op.c`: the rules, one op (decision D172). Integer-rounded RESULT rows; the ledger is the only authority; `verify` replays it and refuses a forged row (exit 14) or an edited rule number.
- `rules.pdl`: every number, READ / FITTED / ASSUMED as labelled there.
- Harness: case `wu` (`&.widgits/_shared-lib/harness/cases/wu.pdl`).
- Rescue lab: `wu_op <ledger> rescue <hold|pm|size|grow|big> <n>` (plans A-D and F), pinned to the web engine by case `wu`.
- NOT built (honest): the editor / +phone screens, event pages and blueprintz view;  the save-as-txt file (the ledger is the save). The op is the verified core; the screens are the next step (`+phone` layout spec first).

## Game options and the stage rule (D183, 2026-11-29)
`rules.pdl` OPT rows (`staged`, `cashfloor`, `autostock`, `quarters`) are chosen at start: `wu_op <ledger> new <new|q6> name=value ...` writes `OPT|name|value` rows after `NEW` (only non-default values); an OPT row after the first decision refuses the ledger (exit 14). `wu_op <ledger> options` lists name|default|current|min|max|step|label (defaults when there is no game: a setup screen reads it). STAGE rows say the first quarter each decision key is open; `wu_op <ledger> stage` lists the open keys; `decide` refuses a closed key (exit 4, nothing written) and a forged closed decision refuses the ledger, unless `staged=0`. `rescue` is refused on a `new` company. The web page's JS stage rule is still a second copy (labelled debt).
