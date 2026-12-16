# The Macro Game Platform

> The layer that surrounds all the stories. This document is written from the author's
> framing of how the franchise will be played. Anything the author has not stated is marked
> **open** rather than filled in.

## The idea

Soul Pen is not only a shelf of books. It is a persistent world the player enters, and the
books are its canon - "the bible". The player is not the reader but a presence inside the
cycle, and play happens inside the stories themselves.

In one paragraph: **you begin as a clone, spawning nearest your last story save point - or
as a spirit - or, for Tear-It Co, perhaps as a free terumon at Centroid University, who can
play through the levels of the bible. You start with caveman-level civilized characters:
they have no advanced knowledge or technology. From there you build very primitive
civilization-style armies and work your way up through the levels.** That gameplay
surrounds everything else in this package.

## The three ways in

| Entry | Rule (as stated) | Where it comes from |
|---|---|---|
| **Clone** | Spawn nearest your last story save point. | The franchise's clone-soul economy: the SolPen is powered by clone souls, the Vampire clones need blood, Sol breeds clone sons, and Article Eleven declares the Sovereignty of the Pieces. |
| **Spirit** | Begin bodiless. **Open:** what a spirit can do, whether it can possess, help or only watch. | The soul is the franchise's unit of value - souls are harvested, freed, emptied, woven. |
| **Free terumon** | At **Centroid University**, for **Tear-It Co**. Can play through levels of the bible. | *The Centroid* is the school of the multiverse; terumon are the franchise's evolvable pet-entity class (see below). |

## Terumon - the 10 elementals

Terumon are **the 10 elementals** - the franchise's evolvable entity class, also known in
circulation as *fuzzpets*, *dustpets* and *muchipets* (the canonical name is still an open
decision in the design notes). From the Terumon dev spec:

- They start as **dustballs** - a minimal, undifferentiated base form - and evolve visibly
  (color, size, traits) as they are trained.
- They **learn within owner-set learning limits** rather than open-endedly. The named limit
  dimensions are **direction** (what it may grow toward), **size** (how large a data file it
  may become), **strength of training**, **schools** (which curricula it attends, via the
  tomom school model), and **environment** (which other terumon surround it).
- They exist in **two modes**: in-game as a real entity learning from its world, and in
  isolation as a standalone chatbot that can search the web or distill from larger models.
- They can learn skills, become inanimate objects if directed, be **"milked" for raw
  molecules** (chemical output depends on what they are fed), and take part in a full
  creature economy: eating, fighting, reproducing, trading, selling on a store.
- The intended feel is light - a Tamagotchi or digital pet - but with **infinite evolution
  tech trees** instead of a fixed evolution chart.

That is why a "free terumon at Centroid University" is such a natural player avatar: it is a
pet that attends school, and the school is the whole multiverse.

## Progression

1. **Start primitive.** Caveman-level civilized characters. No advanced knowledge, no
   advanced tech. You are not Lucky; you are a small civilization.
2. **Build.** Gather, survive, organize - "very primitive civilization style armies".
3. **Ascend the levels.** Play through the levels of the bible, moving from the primitive
   era toward the advanced eras the books describe (undersea cities, mecha, virtual worlds,
   the Centroid itself).
4. **Loop.** Death returns you toward a save point, and the cycle continues - the same
   structure the Eden cycle and the T&T tabletop describe.

## Save points

A **story save point** is the unit of persistence: the last place in the canon your run is
anchored to. Spawning "nearest your last story save point" implies:

- progress is per-player and continuous across sessions;
- the books double as checkpoints, so the more of the bible you have played, the further
  forward you can spawn;
- **open:** whether save points are book-level or scene-level, and whether they are shared
  between clones and spirits.

## How the platform maps onto the books

| Platform element | Evidence in the franchise |
|---|---|
| Clone as the starting self | clone souls power the SolPen (*Sol Pen*); clone sons (*Metal Sun*); clone-blood economy (*Red Rock*) |
| Respawn / loop | the Eden recursion, "Breakers of the Loop", the T&T loop (see `01-timeline.md`) |
| Spirit | souls harvested, freed into the Unlit Void (*Breakers*), souls emptied from the Soul Pen |
| Centroid University | *The Centroid: School of the Multiverse* - houses, Creation Class, Angler Seeds, the Golden Ratio |
| Terumon / Tear-It Co | terumon are the 10 elementals - evolvable pets that attend schools; Tear-It cards (*DEATH-KRYO!*, *The Centroid*) |
| Levels of the bible | the 25 books in this package |
| Primitive armies | caveman-level civs - the starting tier, before the undersea, mecha and virtual eras |
| Agency over the world | the SolPen writes reality; Article Eleven: Sovereignty of the Pieces |

## Earlier prototypes in the library

- **The T&T tabletop** (`103=+T&T.local.sum`) - the game origin: a 16x16 grid, lead pieces
  Lucky, the Nihilator, Sol and Luna, sentience emerging, ending in Article Eleven.
- **The CYOA lab** (`8888.SP.CYOA-LAB-rw&b`) - choose-your-own-adventure content and a
  "story generator using FSM / lite-LLM" plan, which is the closest thing yet to the levels
  of the bible being playable.
- **The Terumon dev track** (`XO.terumon-dev`, spec in `8.TERUMONてるもん/TERUMON-DEV-PROMPT.md`)
  - the evolvable pet with learning limits, chemistry output and a creature economy: the
    player's own body inside the platform.

## Open questions for the author

- What makes a terumon **free**, and how do the 10 elementals map onto its evolution tree?
- Can a **spirit** player act, or only observe and possess?
- Is progression **one global ladder** through the bible, or **per-level eras** that can be
  replayed in any order?
- Do **armies and civilizations persist** across respawns, or reset at each save point?
- Do the three entry modes (clone, spirit, terumon) meet in the same world?
