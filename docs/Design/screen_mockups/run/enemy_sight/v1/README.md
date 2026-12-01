# Appraise tag v1: build note (approved by Crown 2026-12-01)

Crown: the big enemy card (`../../drops/v1/2_enemy_kit_card.png`) takes too much space for something seen while
roaming a trial. `1_enemy_tag.png` is a small tag over **the enemy you target** (one enemy, no
"next enemy"): name, class, its **Mind / Body / Spirit levels** (Crown), then one row of tiles, **one per thing you can get** (each weapon, off hand, crystal and skill is its own
entry; a weapon's line never lists its skills, Crown 2026-12-01). The player keeps
moving with the stick; **D-pad left / right** moves the lit tile, whose name and line (kind and tier only, no stats; Crown) show underneath with "n / m".
B goes back (Crown, 2026-12-01). Today the card shows the encounter's first enemy
only (`TrialKitSight.cpp:197`); `// TODO:` check the list matches what the enemy can really drop (D-225).

**Player-facing words** (Crown, 2026-12-01): it's a **field skill** of the **utility** type; never "kit" on screen
(code names `TrialKitSight`, `FEnemyKitCard` stay). Its on-screen name is **Appraise** (Crown). Code today: `FIELD_EP_COST` 10, `FIELD_RANGE` 1500, `ALWAYS_ON_RANGE` 800
(`TrialKitSight.h:19-21`); `UseOnNearestEnemy` opens `UEnemyKitCardWidget` (`TrialKitSight.cpp:207`); card data
`MakeCard` (`TrialKitSight.h:30`, D-187). With always-on sight the same tag could show by itself within 800.

**Note for the brain (Crown, 2026-12-01; discuss later):** field skills (out of fight) have types; this one is
**utility**. The other types aren't designed yet.
