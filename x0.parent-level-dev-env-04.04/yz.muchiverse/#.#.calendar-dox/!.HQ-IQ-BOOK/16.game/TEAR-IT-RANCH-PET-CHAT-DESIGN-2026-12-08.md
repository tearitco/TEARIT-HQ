# Tear-it Ranch: a hai-style chat for each pet (DESIGN ONLY, 2026-12-08)

Owner, 2026-12-08: "look at the hai html page compared to our html page for tearit ranch, I wanted to add the hai chat for each pet." Nothing here is built. Labels: FOUND = read in the repo today, DOC = my proposal.

## 1. What the two pages are (FOUND)
| | hai page | Ranch |
|---|---|---|
| File | `1.^V-hq/hai-desktop-gui.html` (29 KB, "GUI reference only") | `&.hq-apps/tearit-web/docs/ranch.html` (85 lines) + `chat.html` (30 lines) |
| Shape | a left list of chats (`chatList`), a title bar, a message column, a composer; state is a mock `state.chats / messages{chatId: [{role, content}]}` | party chips (`#party`, one per pet), a portrait card, the 2D/3D ranch canvas, action buttons; `chat.html` is a separate PLAYER-to-player page: signed rows on the public chain, slow mail (Submit then a 1 to 3 minute sync), everyone reads everything forever |
| Model | a stub; no call is made | none |
So the ranch already has chat, but it is **player to player and public**. A pet has no voice. What the owner wants is the hai SHAPE (a thread per conversation, a composer) with **one thread per pet**, next to the pet it belongs to.

## 2. The decisions that matter (my recommendation first)
1. **Private, not on the chain. Recommend: a pet thread is local (browser storage `tearit_petchat_<pet>`), never a chain row.** The public chain is readable forever (chat.html says so itself); a conversation with your own pet is not a signed fact and gives no state. Cost: it does not follow you to another browser, same as the wallet card today. A later "keep this thread" export is a separate decision.
2. **Who answers? Recommend: a pet's reply is DERIVED from its ledger state by fixed templates (offline, free, replayable), with an optional model only to rephrase.** The site is public static pages: it cannot reach the owner's LAN Ollama on the Mac (`ai_backend.pdl`) and must hold no API key (house rule: never a key in a page, never burn free quota, `ENTITY-LLM-ENDPOINTS` section 2). So:
   - **Tier 0 (build first):** reply lines chosen by rule from the pet's rows: hunger/rest, wins and rank beaten (`p.best`, `p.wins/p.cups`), pet fights, gym and barn level, last action, items held. Same state, same reply (testable). Species and seed pick a voice (a few template sets).
   - **Tier 1 (optional, off by default):** the player pastes THEIR OWN endpoint URL (their own Ollama) into a preference; the page sends the fixed Tier 0 line plus the player's text and shows the model's rephrase. The model **describes and never sets a number** (META-STRATEGY): it cannot change a stat, price or outcome. The prompt leaves the browser, so the page says so next to the field and sends no wallet or owner name.
   - **Tier 2 (later):** in-house small model; not designed here.
3. **Can chat do things? Recommend: no in the first slice.** Typed commands ("train", "give potion to X") would be a second input path to the verbs; if wanted later they must go through the SAME `TA.act` rows the buttons use (one authority per fact), each shown as a normal ledger row, never a chat side effect.
4. **Where in the page? Recommend: a "Talk" card under the portrait in ranch.html;** the party chips are the thread list (hai's left column), so picking a pet (`TA.setPet`) switches the thread. No new page; the chat.html layout classes (`.msgl`, `.msgl.me`, `#thread`) are reused. Frozen pets answer one fixed line ("frozen: stored safely until you thaw it").

## 3. Design-choice test (the five questions)
One authority per fact: the pet's state stays in the chain rows; the thread is a PREFERENCE-class local file, never read back as input. Modular: one small `petchat.js` (pure `reply(state, pet, text)` plus render), no change to `chain.js` rules, so no parity case with `tear_chain_op.c` is needed. Scalable: the 10th pet is another state, not code; voices are data rows. Long term: Tier 1 and 2 swap the rephrase step without touching Tier 0. House shape: data + one pure module + harness case. Risk: low, it cannot touch money or ownership.

## 4. Build slice and the test that can fail (DOC)
1. `petchat.js` with `reply(state, pet, text)` for Tier 0 (fixed lines from state). Harness case beside `web_chain`: given a hand-built state (hungry pet, 3 wins, rank 2), the reply contains the hand-known facts; a changed state changes the reply; a frozen pet gets the frozen line; a text with a key-like string or a name is not echoed to any endpoint (Tier 1 stub, offline).
2. ranch.html Talk card + per-pet storage; photograph it in a real browser (open the PNG), three pets, two threads kept apart.
3. Only after the owner has seen Tier 0: the Tier 1 endpoint field.

## 5. Open questions for the owner
- Should a thread ever be shared (the player showing a friend)? That would be a chain row and public.
- Does the pet speak in first person with a personality per species, or plainly as a status voice?
- Is the in-game (rpg-edit) pet chat the same thing? It would use `ai_chat.+x` on the LAN Mac and is a separate path (not designed here).

## 6. Owner addition 2026-12-08: the chat TEACHES the pet; weights are a property of the pet (DESIGN ONLY)
Owner: "weights will be part of the pet, like its property, which may make it more valuable. certain stats that are visually meaningful are public. they have personalities. use the hai-chat type chat the webpage uses to teach pet words."
This changes section 2 decision 1 and 2:
1. **Two things, two homes.** The TRANSCRIPT stays private and local (a preference). The FACT "pet X knows word W" is value, so it is a signed ledger row on the chain: `TEACH | pet | word | owner | ts`. Weights are never stored: they are DERIVED by replaying the rows (same rule as tutorial concept weights: append-only rows, Laplace-style formula, hand-known numbers in a harness case). A pet's total weight is a property read by anyone from the chain, so it can be priced, traded and shown in the market.
2. **Public vs private (proposal).** PUBLIC: the visually meaningful stats (species, colour/genome `g`, size, rank beaten, wins, number of words known, top weights, personality NAME). PRIVATE: the transcript, the owner's exact wording, anything typed that is not a taught word. The public list is a RULE row, so it is one decision, not scattered.
3. **Personality** is derived, not typed: from the pet's seed (and later from what it was taught), a fixed set of voices (data rows); it chooses the reply template set in Tier 0. It never changes a number.
4. **How teaching works.** The player types in the chat ("this is a ball"); the page proposes `TEACH ball`; the owner confirms (button), which appends the row through the SAME `TA.act` path as every other verb. The model, if any, only helps phrase; a rule decides whether the exchange counts (a reply that uses the word correctly, checked by a script judge like `cline_judge_op`, the weight only grows when the check passes).
5. **The cheat to design out BEFORE building:** if teaching raises value, an owner can spam rows to inflate a pet. Needed, with a negative-control case each: a per-day cap per pet, distinct words only, a coin cost per teach (a RULE row, so it is an economy sink, not a free boost), a decay or "use it" term so an unused word fades, and the arena/ranch rule that a weight cannot change an outcome until the owner has chosen that (D-log question below).
6. **Parity:** `chain.js` and `tear_chain_op.c` must both learn the `TEACH` verb and the weight formula (parity case `tear_offline_signed` pattern); that is the real cost of this feature, bigger than the chat page.

### Open questions (new)
- Does a weight ever affect battles, or is it only value and display? (Recommend: value and display only at first.)
- Can a taught word be transferred with the pet when it is sold? (Recommend yes: the rows follow the pet id.)
- What is the exact public list? Which stat is "visually meaningful" enough to show on the portrait?

## 7. BUILT 2026-12-08 (Tier 0 only)
`tearit-web/docs/petchat.js` (pure `reply(state, pet, text)`, three voices chosen from the seed, same state and text give the same reply, no model) and the Talk card in `ranch.html`: the thread lives in this browser (`tearit_petchat_<pet>`), `teach <word>` or `this is a <word>` proposes a word, the Teach button appends the signed `TEACH` row through `TA.act`; the public line shows species, voice, words known, best words, word Elo and record. Seen in a real browser (see the word-duel doc section 8). NOT built: Tier 1 (a player-supplied model endpoint), Tier 2, decay, a per-day cap (the controls that exist are: a coin cost, distinct words only, at most 40 words), exporting a thread.
