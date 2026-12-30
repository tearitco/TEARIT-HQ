# The Avantasy MUD (Lord Greybeard's realm, JB 2026-12-29)
The game itself is the king's to invent; none of it is here yet. This folder holds the first mechanic around it: **guilt**.
When the king is idle and someone on his helper list is idle too, he guilts them into working on the MUD with him.
- Data: `guilt.pdl` (helpers, lines, cooldown). Ledger: `epoch|king|helper|line`, append only, never trimmed.
- Op: `ops/guilt_op.c` reads `org_op tree`; events: `events/guilt` (blueprintz) calls it; verbs in `verbs.pdl` (`verbgen gen @.apps/avantasy`).
- Test: harness case `avantasy_guilt`.
