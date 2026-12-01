# S-6b checks and spell shots after the Writer's fix, 2026-12-01

Crown's checkout, `slice/trial` 382d891f5 (slice 168da1eb8 merged): build OK, 2808 tests passed, 0 failed, validation 12 errors (0 new). PIE floating 1280x720.
Party: You (Generic), Water Lord and Broken Darkness Lord (both joined with `wor.Debug.QAKit caster`). Shots are under `fix/`.

## S-6b checks

| # | Result | Evidence |
|---|---|---|
| 5 | Pass (with a set kit; earlier run) | `gatekit/worn/f/shot_step01_01200ms.png`: Skills > Abilities, Quick Strike and Force Strike usable |
| 6 | **Pass** | Water Lord on its Gate kit: Conjuration lists Water Bolt and Water Storm, Restoration lists Water Mend, all usable (`fix/wl/shot_step06_06600ms.png`, `fix/wl2/shot_step05_02700ms.png`) |
| 9a | **Half**: Refractors pass, the hero fails | `wor.UI.GateKit.Clear` logged "1 starting kit(s) cleared". BDL logged "has no Gate kit: it starts on the starter list's first picks" and got Bolt / Mend / Storm. **The hero got no such line**: "WoRPlayer wears its class kit (D-221): 2 piece(s)", worn: primary `DA_Weapon_Sword` (F) + secondary `DA_Weapon_Axe_Hand`, "starts the run with 1 spell(s), 0 ability(ies)", so Skills is greyed in the fight (`fix/fight/shot_step01_08000ms.png`). Likely cause: the played character's new-game picks make a picked kit (`TrialRunSubsystem.cpp` PickedKits), which wins over the starter-list fallback. |
| 9b | **Pass** | No "Innate spell … not learned" warning at fight spawn; the 3 picks are listed and cast (below) |

## Spell shots (Water Lord, Gate kit)

| Spell | Shot | What it looks like | First-cast worst frame |
|---|---|---|---|
| Water Bolt | `fix/bolt/shot_step05_05000ms.png` | Cast pose, then a violet/magenta energy burst on the enemy, 58 damage. Not water-coloured. | 54 ms |
| Water Mend | `fix/mend3/shot_step06_05000ms.png` | Green aura, then a green cross on the hero (shield icon above). **The hero's HP stayed 43/119; no heal number was seen.** | 57 ms |
| Water Storm | `fix/storm/shot_step04_04200ms.png` | A magenta-white ring orb flies to the enemy, small blue splash on impact | 37 ms |
| Water Warding | `fix/ward/cast/shot_step06_05500ms.png` | Gold rune ribbon from the caster onto the hero (2nd run, kit Bolt / Mend / Warding) | 63 ms |

Spell effects are warmed at fight start: "23 of 23 effect(s) loaded and warmed in 2356 ms", with 8 still compiling (the Energybolt, Storm and HealCross systems among them). That is the 2.2 s stall when the fight opens; the casts after it stay under 64 ms.

## Other things seen
- BDL still has 0 EP (F-2): its Darkness Bolt / Storm / Mend all say "Not enough EP". The Water Lord could cast; its card shows no EP bar.
- Mend's target picker: no visible highlight on the chosen ally; Right moved it to the hero, and clicking a body or card did nothing.
- A row of figures with colourful effects stands on the far horizon of the encounter level (behind the fight camera on heal shots).
- A fallen hero (HP 0) still stands in the scene.
- Mend, Storm and Bolt look generic (violet/gold), not water-tinted.
