# Slice roadmap (draft for Crown, 2026-12-06)

## Target (Crown, 2026-12-06)
A **20-minute run from the hub to the boss**. Feel judged against our own `docs/Design/DesignPillars.md`; Expedition 33 is an example of smoothness, not a copy target.
- **5 basic enemies, 3 mini-bosses, 1 boss: all V** (D-069), varied by outfit, tint, weapon, attack set and size (at most 1.5x our characters).
- **A sensible amount of gear:** weapons and apparel you find, swap and upgrade.

Gaps are tracked in `docs/Slice/Gaps.md`. Crown is needed only at the checkpoints marked **Crown plays**.

## Milestones

| # | Milestone | Done when | Crown |
|---|---|---|---|
| 1 | **The loop works** | Gate cells (S-33h), starter apparel and upgrades (S-33i), and the queued fixes are in. Keys work after a fight (B-578). An agent plays hub → 3 fights → boss → hub with no console and a clean log | nothing |
| 2 | **One fight that feels right** | One basic V against the party: pacing (S-2), hit timing, camera, defence timing and effects. Smoothness measured (B-576): 60 fps, no hitch over 50 ms in frames the player sees moving (a load the battle transition covers is outside it, Q-S103), keys answer within 100 ms | **plays 10 min: is this the right fight?** |
| 3 | **The V roster** | Size field (S-74). 5 basic Vs, each with its own outfit, tint, weapon and attack set from the wired packs. 3 mini-boss Vs (1.2-1.4x, more moves, their rest-spot revives). 1 boss V (1.5x, working phases, warning-sign attacks, an arena entrance, a first-win drop). Each passes agent QA | **plays 5 min: the boss** |
| 4 | **The 20-minute run** | One trial map: 8 fights plus the boss in about 20 min, rest spots placed, weapons and apparel dropping. About one find per fight plus the boss drop, with apparel drops turned on. Hub dressed, and loot spent on the way back | nothing |
| 5 | **Polish and lock** | Full agent playthrough, smoothness measured outside the editor at 1080p, defaults listed | **plays 20 min: approve or give notes** (two rounds of notes at most, then lock) |

## Needs Crown (from Gaps.md)
- **C1:** the mini-boss names (Cosmica, Zandark, Maximus) and the main-boss list in `FirstPlayable.md`. With every enemy V, are these V's forms, or do they go? This is lore.
- **C2:** when sound comes in.
- **C3:** the base for V's looks (the BusinessSuit pack today).
- **C4:** which owned packs give apparel pieces.

Milestones 1 and 2 don't wait on any of these.

## Order of work
Writer queue now: S-33i, S-73, S-74 (size), S-75 (polish). Then milestone 1's B-578, then milestone 2. The editor does data, V variants and the map, one piece at a time, with screenshots checked by an agent.
