# Loadout v6: build note

Approved by Crown 2026-12-01 (`1_overview.png`, `2_gear.png`, `3_skills.png`; `make.py` redraws them). Changes the
approved Loadout v2 (`../v2`, built as `ULoadoutV2ScreenWidget`, `Private/UI/Menus/LoadoutV2ScreenWidget.cpp`) to the
Gate Starting kit's pattern (`run/gate/kit/v5/BUILD.md`): **choices in the middle, details on the right**, one way
in and out. The equipment picker look (`../v5`) is kept for the grid tiles.

## What changes from v2
- **Page tabs:** `Equipment · Apparel · Cosmetics (later)`. "Weapons" is renamed **Equipment**; the **Skills tab is
  removed** (skills now live inside each entry).
- **Items join the Equipment page** under the gear: "Items · n of 10" (the pouch's fight-item slots,
  `InventoryConstants::ITEM_SLOTS_START`, `InventoryConstants.h:33`), item rows (name, count) and "+ Add item".
- **Cells** sit on the Gear line (diamonds), not as a "Cells used" heading; "+ Add gear" carries no count.
- No pop-up windows for picking: the middle grid does it.

## Screens
### 1. Overview (`1_overview.png`), where the page opens and where B returns
- **Left:** "Gear" + Cells; entries (the evolution line, then weapon / adapter entries: icon, name,
  "kind · element · active", a **"Skills n/m"** chip), "+ Add gear"; then Items as above.
- **Middle, "In this set":** the lit entry's pieces (Main hand, Off hand, Augment ×2, empty ones dim), then
  "Skills n / m": numbered rows (name, source, EP), the empty slots as one dim line ("Skill slots 5 – 9 empty").
- **Right:** the entry's name, kind line and numbers (Power, Scaling, Speed, Element, Cells, Skills).
- **Keys:** LT / RT member, LB / RB page, Up / Down entry, **A Select**, L3 Set active (as v2), Y Options (as v2).

### 2. Gear view (`2_gear.png`): A on an entry
- **Middle:** tabs **Main hand · Off hand · Augment · Augment** (LB / RB; empty ones dim) and the owned pieces as a
  grid: worn ticked, what can't go in this slot locked (the reason on the right, as v5).
- **Right:** the piece under the cursor: name, tier, slot · type, picture, stats with **what it would change**
  ("Attack power 52 → 47"; ups green, downs red as v5), blurb.
- **Keys:** LB / RB slot, arrows piece, A equip, **Y skills view**, B back to the overview. Inside an entry LB / RB
  cycle slots, not pages.

### 3. Skills view (`3_skills.png`): Y inside an entry
- **Middle:** tabs **1 · 2 · … · n** (the entry's skill slots; LB / RB; empty dim); a grid of every skill the whole
  entry gives (each piece's plus the crystal's element), each placed one badged with its slot number.
- **Right:** the skill under the cursor (name, tier, "X skill · from <piece>", EP, power, targets, buildup, blurb,
  "A: put in as Skill n").
- **Keys:** LB / RB skill slot, arrows skill, A put in (on a numbered one: swaps), **Y gear view**, B back.

### 3b. Skills view by class (Crown, 2026-12-02; replaces the slot tabs above)
Every class uses this same grid (skills in the middle, details right, A puts in; placed ones badged with their
number). The **LB / RB tab row** changes by class:
- **Generic:** no tab row. The slot numbers on the badges already show where each skill sits.
- **Refractor:** the spell schools (Destruction · Enhancement · Impairment …), each tab with its space used,
  e.g. "Destruction 3/6".
- **Reality Refractor:** the same school tabs; its grid holds spells of any element.
- **Broken Darkness:** its element pools instead of schools (it has none): "Darkness 3/6 · Fire 0/6 · …", up to 6
  spells of any type each (`SpellPoolConstants.h:9`). A Generic spell put in one pool is copied free into every
  pool (D-301), marked as a copy; copies can't be dismantled or traded.
- Skill rows don't repeat the element (the tab or class says it); a status line uses the element's name
  ("Builds Darkness").

Selecting an item (A on an item row) follows the same pattern: the owned items in the middle grid, details right.
Not drawn; build it the same way.

## Data (today's code)
- Screen: `ULoadoutV2ScreenWidget::Open` (`LoadoutV2ScreenWidget.cpp:366`), `RebuildWidget` (`:414`), `RefreshData`
  (`:642`), `GetFocusedEntry` (`:790`), skills section `ToggleSkillSection` (`:846`).
- Loadout: `ULoadoutComponent` (`Public/Loadout/LoadoutComponent.h`): `SetActiveLoadoutIndex` (`:107`),
  `ValidateLoadout` (`:169`), skills `TryAssignWeaponAbility` (`:199`), `TryAssignWeaponSpell` (`:202`),
  `TryAssignRingSpell` (`:206`), `TryAssignInnateSpell` (`:209`) (each returns a refusal text: show it on the right).
- Costs: `LoadoutConstants.h` (budget `LOADOUT_TOTAL_BUDGET` = 5, `:19`).
- Items: the fight-item pick on `UPoolSubsystem` (`PoolSubsystem.h:43`, D-117 / D-250).
