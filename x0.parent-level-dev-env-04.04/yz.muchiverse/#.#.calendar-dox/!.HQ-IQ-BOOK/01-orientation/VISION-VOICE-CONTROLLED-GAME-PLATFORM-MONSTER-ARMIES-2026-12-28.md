# The vision: a voice-controlled game platform where players learn to manage AI agents by commanding monster armies

Spoken by the owner (JB) on 2026-12-28 while playing Tmojio and directing Claude by voice. The words were written down by the house's own ear, so small wording errors are the machine's.

## In JB's words
- "I'm envisioning a voice-controlled game platform, of multi-agent voice control, teaching non-vibe-coders to manage agents ... the same as managing you guys, but through monsters and battles."
- "I want the user to have the same experience as I am having right now."
- "I want the user to be able to use our voice controls to control their own monster army, and have them trained or fed whenever they need, by local in-house AI we make through the attrition."
- "[The monsters] rarely ask the user for intervention, but the user should be able to intervene whenever they want."

## What it means
| In the room today | In the game |
|---|---|
| JB, the owner | the player |
| the boss (Claude Opus): plans, hands out jobs, checks, reports | the captain of the army |
| the worker (Claude Sonnet): does the jobs in a copy, says what was not tested | the monsters |
| short progress reports, 25 / 50 / 75 / 100 | the army reports aloud |
| "drop the old reply when I speak again", "do not interrupt" | the same manners, built into the platform |
A player who commands a monster army well has learned to brief, delegate, check and step in: the skills of managing AI agents, without writing code.

## Principles taken from the day it was said
1. Voice first; the mouse and keys always work too.
2. Monsters decide for themselves; the player may step in at any time.
3. Local AI. An outside model may teach, and must graduate away (17.ai, the attrition documents).
4. Every order and what it became is kept as a row: that is the training data and the replay.
5. The rules decide what is legal, never a model.

## Where it stands (2026-12-28)
BUILT: hearing and speaking on our own machines, the voice window, volume and mute per voice, Tmojio with menus, move squares, walking monsters and a clock that waits.
NOT BUILT: spoken orders to monsters, level-ups, items, coins and shops, class skills and magic, the match editor for players, story, PvP, any trained local model.
Steps and order: `16.game/TMOJIO-OPEN-WORLD-STORY-RANKED-COLLECT-IDEAS-AND-MOCKUPS-2026-12-27.md` (the two sections dated 2026-12-28). Product frame: skill `ai-entity-product-vision`.

## Added the same evening (spoken by the owner; keep the idea, not to be built yet)
- **Bodies for the helpers.** The boss, Emma, Luna and JB each become an entity with a body: shown on the bottom bar and the left bar, later in 3D, together in a working place of their own in the middle of the screen.
- **The chat and the voice light move to the right bar** of that place, and can be collapsed.
- **Roles:** Luna (Haiku) talks with the player, reads a status page and takes notes for the boss; a Sonnet boss plans and tests; workers build; Opus only for the hardest problems. Who is in charge of the chat is an open question.
- Built as a first version: `luna.sh`, `status.txt` and `notes.txt` in the listener's data folder (outside the repository). Emma speaks with the French voice (`ff_siwis`), chosen by ear.
