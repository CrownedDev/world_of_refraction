# Enemy tag v1 (draft, 2026-12-01)

Crown: the big enemy card (`../../drops/v1/2_enemy_kit_card.png`) takes too much space for something seen while
roaming a trial. `1_enemy_tag.png` is a small tag over the enemy instead: name, class, gear as small tiles (tier badge),
skills as small icons with one line of names. "+1 with it" = other enemies in the same encounter (RB steps to the
next; today only the first is shown and the rest go to the log, `TrialKitSight.cpp:197`). B closes.

**Player-facing words** (Crown, 2026-12-01): it's a **field skill** of the **utility** type; never "kit" on screen
(code names `TrialKitSight`, `FEnemyKitCard` stay). The skill's on-screen name is Crown's (`// TODO:`). Code today: `FIELD_EP_COST` 10, `FIELD_RANGE` 1500, `ALWAYS_ON_RANGE` 800
(`TrialKitSight.h:19-21`); `UseOnNearestEnemy` opens `UEnemyKitCardWidget` (`TrialKitSight.cpp:207`); card data
`MakeCard` (`TrialKitSight.h:30`, D-187). With always-on sight the same tag could show by itself within 800.

**Note for the brain (Crown, 2026-12-01; discuss later):** field skills (out of fight) have types; this one is
**utility**. The other types aren't designed yet.
