---
name: ai-entity-product-vision
description: Use BEFORE prioritising, scoring, designing or documenting anything in this house, and before pitching it. The product is drop-in, trainable AI entities (like the pink ghost you reuse across games) that users train, modify and sell on a gamified platform; every game, the arena, the phones and the chain are the gym that raises them. Gives the owner's words, the entity-pack contract, what exists, the roadmap S1 to S8 and the honest unknowns.
---

# The product is the entity, everything else is the gym (owner, 2026-12-25)

**Owner's words:** the product is "almost an AI engine drop-in for games and businesses": different AI behaviours (the pink ghost) you drop into a game like RPG Maker or Mario Maker drop-in enemies. Sell them; let users create and sell their own on our platform. Everything else is a demo, environment or gym. They are like digipets (food, real estate, farmed from simulations). Promise: **"AI you can train, modify and use for whatever you want without a PhD, using our gamified platform."**

**Read first:** book `17.ai/AI-ENTITIES-DROP-IN-PRODUCT-VISION-AND-ROADMAP-2026-12-25.md` (the pack contract v0, what exists, S1 to S8, risks, open questions). Copy in XO `32.Dec/dec-25/`.

**Rules for any agent working here:**
1. Score and describe work by what it does for the **entity**: the drop-in contract (host gives observation, legal verbs and a seed; the pack returns ONE verb), learning from verdicts (Laplace weights), rating, needs, the creator path. A feature that only makes a demo prettier is a gym item.
2. The unit of sale is **data plus a fixed engine, never creator code** (safe marketplace, deterministic replay, cheap CPU). `rival_pick_op` is the one-line instance (case `rival_pick`).
3. Do NOT value code in human person-months (retracted); do not say the economy (food, real estate, trading value) works: it is design only. Say what exists with a case name.
4. The two missing proofs: **learning from verdicts** (S3) and **one pack in a second game** (S2, "the pink-ghost test"). Do these before polish.
5. Free workers build packs, adapters and environments under a judge (skill `cline-free-worker`); every attempt is a `JOBROW`. Read every line; the judge cannot see holes.
6. Promotion of a trained pack stays human-reviewed. **Scope (owner, 2026-12-25): in-house value first, agents are the audience; the marketplace, terms and outside customers are LATER and outward, do not spend effort or words on them now. The "no PhD" claim is first tested by the owner and Claude on themselves.**

**Update 2026-12-25 (later, owner):** entities are general AGENTS (Asa, Ava, terumon, clones: mined or traded) that either fight in a PvP army (chimochio and the AOW family) or do WORK (level building, game-dev homework, chat, marketing, content). Work mode is the same pipeline as our free workers: a task file, a judge, a ledger row per attempt. See section 1b of the book doc and step S8b.

## The platform vision, in the owner's own words (2026-12-28)
A voice-controlled game platform where players learn to manage AI agents by commanding monster armies: read `01-orientation/VISION-VOICE-CONTROLLED-GAME-PLATFORM-MONSTER-ARMIES-2026-12-28.md` in the HQ-IQ-BOOK.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
