# Slice baseline — 2026-11-30 (QA mode)

**Who / how:** the editor worker, PIE in QA mode (`-saveddirsuffix=QA`), floating 1280x720, driven by `WoRAgentPlayToolset.PlaySequence`. Branch `slice/trial` at `c51d0fd28` (S-1 + S-3b data). Shots: `slice-baseline/<step>/` (not committed; local only).

## Steps

| # | Step | Reached? | Notes |
|---|---|---|---|
| 1 | Title | Yes | Both save tiles read "Spirit of Generic / Body of Male Nobody". |
| 2 | New game | Yes | "Who wakes" heading is placeholder; body previews empty; "Broken Darkness" and "Lightning" chips overlap. Chose Generic, Sword + Shield. Starts **solo**. |
| 3 | Hub | Yes | Purple hub weather OK. |
| 4 | Loadout (Tab → Equipment) | Yes | Slotted Quick Strike + Over Under. All skill-grid icons identical. Third add's focus wraps to the header. QA save shows S-tier gear + gems x6. |
| 5 | Gate | Yes | Lists "[Placeholder] Fire Lord"; the row's name and description text overlap. |
| 6 | Trial | Yes | Trial weather (volcanic ash) from the first frame. 3 rest spots, all service `None` (`wor.Trial.PrintRestSpots`). |
| 7 | Fights | Partly | Run 1: fight 1 **won** (4 turns), fight 2 **lost** (4 turns, solo). Run 2 (BDL added as a seat via QAKit): fight 1 **won** (7 turns), fight 2 **lost** twice (8 turns each, second from full HP after resting). Rest spot works ("The party is restored"). |
| 8 | Boss | Starts, not won | `BossArenaTrigger_0` → "challenging Fire Lord (2 in the party)"; spawns `DA_Character_FireLord`, rank Boss, HP x8, "2 phase(s) from DA_Boss_FireLord". The Fire Lord acts (Immolation, Flame Wave). Party wiped in 11 turns; 20 run Prisms lost for good; main-boss losses 1 of 3. |
| 9 | Back to the hub with loot | **No** | Not reachable by play: the boss can't be beaten (below). Quitting the run (`10_quit_to_hub`) does return to the hub. |

## What blocks a win

1. **The hero has no skills in battle.** Skills are slotted in the Loadout screen, but the battle pawn initialises from `WoRPlayerInventory_1` with "0 weapons, 0 rings, … 0 abilities", then "loadout 'Innate' had no primary - filled with DA_Weapon_Sword (D-116)"; `FCombatCapabilities` logs `Abilities=0`. In battle "Skills" is greyed. The hero can only basic-attack.
2. **BDL can't act (F-2 confirmed).** Attack: "No weapon to attack with". Conjuration / Restoration do nothing. Barrier 0/72. BDL's 15 spells are all from `Pool/Generic/Spells` (see looks below).
3. **Enemies out-class the hero.** The Generic Lord enemy wears a rolled kit (`DA_Sword_Abilities_QuickStrike`, `DA_Sword_Ability_ForceStrike`, `Trial/EnemyKitRoll.h`) and hits ~76 against the hero's 119 HP. The boss has HP x8.
4. **No co-op seat at the start.** New game is solo; the rest spot's "Invite" is co-op only. Run 2 only had BDL via QAKit.

Also seen: drop text doubles its prefix ("Dropped: Dropped: Hand Axe (E), empty").

## Hitches over 100 ms

| When | Hitches (ms) |
|---|---|
| New game → hub | 3036, 117 |
| Gate Enter → trial | 316 (run 2: 254) |
| Run 1, fight 1 entry | 2473, 153, 106 |
| Run 1, fight 2 entry | 435 |
| Run 2 fight entries | 339, 266, 259 |
| Mid-fight | 153, 147, 170, 197 |
| Boss interact | 237, 103 |
| Boss fight (attack loop) | 241 |
| Earlier session, first trial / first fight entry | 1478 / 4145 |

Boss fight average 20.9 ms (47.8 fps), 2240 of 2916 frames over 16.7 ms.

## Skills and spells with no look

Fields: `SkillMontage` (`Skills/Definitions/SkillDataBase.h:342`), `VFXArray[].VFX` (`SkillDataBase.h:380`, `SkillVFXEntry.h:51`), `CastArray[].Trail` (`SkillDataBase.h:333`, `SkillCastEntry.h:46`). A cast with no skill VFX falls back to the weapon's `CastVFX` or the adapter default (`Combat/Presentation/CastVisuals.cpp:34-54`, `ImpactVisualDefaults`).

**Used in this slice:**

| Asset | SkillMontage | VFXArray | CastArray Trail | Who uses it |
|---|---|---|---|---|
| `DA_Sword_Abilities_QuickStrike` | AM_Sword_QuickStrike | empty | empty | hero, enemy kit |
| `DA_Sword_Abilities_OverUnder` | AM_Sword_OverUnder | empty | empty | hero |
| `DA_Sword_Ability_ForceStrike` | AM_Sword_ForceStrike | 1/1 | 1/1 | enemy kit |
| `DA_Sword_Attack_Slash` | AN_KwangAttack_C | empty | empty | basic attack |
| `DA_Spells_Fire_Immolation` | **none** | empty | empty | the boss |
| `DA_Spells_Fire_FlameWave` | AN_Cast_PrepareAndFire | 2/2 | 1/1 | the boss |
| All 15 `Pool/Generic/Spells/*/DA_Spell_*` (Bolt, Lance, Missile, Storm, Wave, Aura, EnhancementAura, Grace, Might, Warding, Cleanse, Mend, Rally, Renewal, Restore) | **none** | empty | empty | BDL; `Might` also drops |

**Whole library:**
- Weapon abilities under `Skills/Weapons`: every one has a montage; only ForceStrike, Rally, RitualStrike have VFX; SAS attacks have a trail only.
- `Pool/` abilities: 144 assets, 132 with no montage, **none** with any VFX or trail.
- Fire spells with a full look (montage + VFX + trail): BurningRage, FireBall, FlameWave, Orb. CometStrike has VFX but no montage; Inferno has an empty trail entry. The other 12 Fire spells have **nothing**.
- Water spells with a full look: TidalWave, ChillingTouch. The other 15 have **nothing**.
