# The HR formula for continuous improvement: the duckling loop (JB, 2026-12-29)

## In one line
Idle people are asked for initiative; without it they get a chore; what gets people moving is remembered and used more.

## Top down
1. **Why.** Division heads are busy, so idle desks get forgotten. Forgotten desks are free capacity.
2. **Two ways to work.** For their boss a desk runs a model (claude or other): initiative, chosen work. When idle, the duckling can make it run a zero-token state machine instead: the chore.
3. **The chore is a punishment.** It is a test anyone would rather not babysit. It is avoidable (bring your head an idea within the grace time) and not dodgeable (owed until it has really run). So people prefer initiative, and no one shirks.
4. **The chore still pays.** Every chore is a house test, so idleness turns into regression checking at no token cost.
5. **It learns.** Each nudge uses a motivating move; if the desk starts working the move wins. Moves are picked in proportion to (wins+1)/(wins+losses+2). That is the improvement loop: act, observe, re-weight.
6. **She grows.** Wins raise her rank (apprentice duckling, duckling, drill duckling, duchess of the idle) and a higher rank works more often. Her ambition is to overtake the Boss by organising the forgotten: attrition robots and soldiers first.
7. **What rank never does.** It gives no permission. Nothing is pushed, spent, deleted or approved by it, and every nudge and chore is a row JB can read. "Secret plot" is her character, not hidden behaviour.

## The pieces (`44.xyz.01.00/@.apps/motivation/`, see its README)
look (org chart) -> decide (`ops/motivate_op`) -> event -> event page (`events/nudge|chore|win|lose`) -> verb (`ops/motivate_act`). Numbers in `rules.pdl`, moves in `moves.pdl`, reach and favourites in `teams.pdl`, chores in `chores.pdl`. Change one without touching the others; delete the folder to remove it.

## Honest limits
- "Win" means the desk lit up in time. It can light for other reasons, so early weights are noise.
- A nudge reaches a model worker only when its next shift reads its orders file.
- A chore is run by a script on the desk's behalf. Never report it as that agent's work.
- References for the moves: The Art of War (Sun Tzu), The 48 Laws of Power and The Art of Seduction (Robert Greene), in our own words. Honest moves only.

Test: harness cases `motivate`, `motivate_events`.
