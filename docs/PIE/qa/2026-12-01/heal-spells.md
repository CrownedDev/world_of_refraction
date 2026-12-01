# Heal spells fixed (job 10), 2026-12-01

`slice/trial` after S-6f (build OK, 2812 tests passed, 0 failed). PIE floating 1280x720.

## Why Mend healed nothing
1. Its BaseDamage was 20, so the spell took the hit path, not the no-damage path for friendly spells (`SupportSkillRules.h:50`, `ActionExecutor.cpp:1505`).
2. It had no ReferencedEffects, so there was nothing to apply.
3. A RestoreHPPercent payload heals by **Magnitude × 100**, not by Value (`ActionExecutor.cpp:6228-6234`). With Value 25 and Magnitude 0 it logged "restored 0 HP". The new effects use Magnitude 0.25 / 0.15.

## New effects (`Pool/Generic/Spells/Restoration/Effects/`), RestoreHPPercent, Immediate
| Effect | Magnitude | Payload target |
|---|---|---|
| DA_Effect_Heal_Single | 0.25 (25% max HP) | Ally, Single |
| DA_Effect_Heal_Self | 0.25 | Self, Single |
| DA_Effect_Heal_Group | 0.15 each | Ally, All |

## Restoration spells
| Spell | Target | BaseDamage (was → now) | ReferencedEffects now | Done |
|---|---|---|---|---|
| Mend (Generic) | Ally, Single | 20 → 0 | Heal_Single | fixed, PIE checked |
| Restore (Generic) | Ally, Single | 40 → 0 | Heal_Single | fixed (same 25% as Mend: "stronger" is not shown) |
| Rally (Generic) | Ally, Single → **All** | 15 → 0 | Heal_Group | fixed; its text says "the whole line", so it now targets all allies |
| Renewal (Generic) | Ally, Single | 8 → 0 | DA_Effect_Renewal (kept) | damage removed; **its heal over time is Value 8, Magnitude 0, so it likely heals 0 per tick (same rule).** Not changed |
| Cleanse (Generic) | Ally, Single | 0 | none | left: removes debuffs, has no effect asset |
| Life Spark (Fire) | Ally, Single | 0 | Heal_Single | fixed |
| Cauterize (Fire) | Self | 0 | Heal_Self | fixed |
| Resilient Flame (Fire) | Self | 0 | Heal_Self | fixed (heal only; its "protect" part is missing) |
| Warmth (Fire) | Self | 0 | none | left: heal over time, no effect |
| Phoenix Rebirth (Fire) | Self | 0 | none | left: revive |
| Overheat (Fire) | Enemy | 0 | none | left: drains enemy energy, not a heal |
| Refresh (Water) | Self | 0 | Heal_Self | fixed |
| Tidal Restoration (Water) | Ally, Single | 0 | Heal_Single | fixed (HP only; its energy part is missing; its Name field reads "Healing Spring") |
| Healing Spring (Water) | Ally, All | 0 | Heal_Group | fixed as an instant 15%; its text says "each turn" |
| Hydration (Water) | Self | 0 | none | left: heal over time, no effect |
| Cleanse (Water) | Self | 0 | none | left: cleanse |
| Aquatic Rebirth (Water) | Self | 0 | none | left: revive |

## PIE check
Water Lord (starter Bolt / Mend / Storm) casts Mend on the hero at 43/119:
- Log: "Mend is a no-damage Ally spell: no hit, its effects go to 1 target(s)", then "restored 30 HP (25.0% of MaxHP) from Mend Effect".
- On screen: a green **+30** over the hero; its card goes 43 → 73/119 (`heal2/cast/shot_step02_07000ms.png`).

## Seen in passing
- On loading the saved run: "Innate spell 'Healing Spring' not learned" (InnateSpell slots 13 and 16), twice.
- The Water Lord's Skills now shows two kinds (Conjuration, Restoration), so S then S wraps back to Conjuration.
