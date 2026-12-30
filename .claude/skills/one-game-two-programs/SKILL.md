---
name: one-game-two-programs
description: Use before fixing, building or publishing anything in a game that exists both on the desktop (rpg-edit) and on the web (HTML), e.g. Chimochio. One game, two programs; change and test both; optionally one shared chain for entity history.
---

# One game, two programs (JB, 2026-12-30)

**One game:** one set of rules and one way it should feel to play. Like Monopoly in a browser and on a console: the same game, not the same program or the same running match.

| Word JB uses | Means |
|---|---|
| "backend" | the desktop version, played inside rpg-edit (for Chimochio: desk `tsots-alpha` / `map071`, right-click menu, ops in `@.apps/chimochio/`) |
| "front end" | the web version (`&.hq-apps/tearit-web/docs/soulpen.html`, built by `@.apps/chimochio/tools/gen_soulpen.mjs`) |

It is NOT a server with a page talking to it. The two share no code and no match.

## Rules
1. A change to a rule or control is made in BOTH, **desktop first**, then mirrored to the web.
2. **Parity is UI and UX too**, not only rules: the same actions are offered (start, move, capture, skill, end turn), and the player sees the same feedback (why something was refused, actions left).
3. Test each on its own, the way a player uses it. A pass in one proves nothing about the other. A rules op passing is not "the desktop works".
4. Publish the web page only after both work.

## Shared entity history (required "if desired"; NOT BUILT on 2026-12-30)
An entity's history (a unit, a pet) should be able to live on **one shared blockchain** that both versions read and write, so it is the same creature on desktop and web. It is an option, not forced.
Use the chain the house already has, do not invent a second one: `&.hq-apps/tearit-web/docs/chain.js` and `&.hq-apps/tear-offline/ops/tear_chain_op.c` (a rule changes in BOTH; design `16.game/TEAR-IT-WEB-WALLETS-KEYS-AND-ONE-SHARED-CHAIN-DESIGN-2026-11-30.md`).
Today: Chimochio on desktop keeps its own ledger; the web viewer keeps nothing after a reload; neither touches the chain.

## Known gaps in Chimochio (found 2026-12-30, fix desktop first)
- The desktop right-click menu has no End turn and no Start game; a refused move shows nothing. With one move per unit and two actions per turn, a desktop player gets stuck.
- The web page has the two limits (house copy, commit 30de8c7f7), NOT published: the public page is still the 15 December viewer.

## The direction (JB, 2026-12-30)
- **In future all entities should be on the chain.** Chimo-online has a blockchain; the house has its own chain (`041.pal-chain⛓️`, `&.hq-apps/chain-hq`, `&.widgits/chain-events`). "Chimo-online" was not found in the folders checked: ask JB where it is before building on it.
- **Today house entities are NOT on a chain.** Minting is "paper" by design (`piece_mint.c` header, 2026-10-28: no chain, price and fee 0); it derives a wallet id but writes only local files. TEAR-IT web pets do live on the web chain.
- The WD MyCloud gives the extra space to explore go-to-market blockchain practices later (full history, backups). Wallets and keys never go there without JB deciding how they are protected.
