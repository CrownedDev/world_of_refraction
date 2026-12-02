# Gate Starting equipment v5: build note

**Player-facing word: "equipment", never "kit"** (Crown, 2026-12-01). Code names (`GateKit`, `Kit Sight`) stay; only
on-screen text changes.

Approved by Crown 2026-12-01 (the Generic screens `0_overview.png`, `1_gear.png`, `2_skills.png`). `make.py` redraws
them. Replaces the plain row page `UGateKitWidget` (`Public/UI/Trial/GateKitWidget.h`, C++ placeholder, D-024). Same
look as the loadout, vendor and inventory screens. Earlier tries: `../v1`–`../v4`, `../v6` (not chosen).

**Rule changes this design needs (Crown, 2026-12-01; record as D-xxx before building):**
1. **Cells buy starting gear.** The Void Market upgrade gives extra **cells** for the starting kit (not extra weapon
   entries). "+ Add gear" is open while cells are left; any gear (weapon, adapter, off hand, crystal) costs its cells
   (D-287 costs, budget `LoadoutConstants::LOADOUT_TOTAL_BUDGET` = 5, `LoadoutConstants.h:19`).
2. **Starting items: a small limit, raised at the Void Market** (approved by the reference-backed default, Crown
   may change). Items are taken from what the player owns (found in runs and brought home). Start: **2 item slots**;
   each slot has a stack cap by tier (F tier 3, higher tiers fewer, **minimum 1**). The Void Market sells more slots
   and higher caps; fully bought, the player brings whatever they own. (The 10 → 20 are **inventory** slots, not a fight limit; D-296.4,
   D-297.)
   Reference: Expedition 33's Tints start with few uses, raised by Tint Shards found in the world and upgraded at
   camp; widely liked as simple, earned growth. Today: the starter list, `STARTER_ITEM_KINDS` / `STARTER_ITEM_COUNT`
   (`ClassDefaultLoadoutData.h:39-41`, Q-S6d). `// TODO:` caps per tier above F, slot and cap prices.
3. **Skills belong to the whole set** (main hand + off hand + augments), picked into numbered skill slots, not two
   per weapon. Today: `GENERIC_SKILLS` = 2 (`ClassDefaultLoadoutData.h:35`), choices from `WoRGateKit::GetSkillChoices`
   (`GateKitModel.cpp:243`, the weapon's skills only). The slot count shown (4) is a stand-in: `// TODO:` the real
   number per set. **Built (S-33f step 3, Q-S33 point 11):** the set's count is the hub loadout's and the fight's
   (`FWeaponLoadoutEntry::GetSkillSlotCount`: tier places plus the gem's; an F weapon alone 1, with an F gem 2).
4. **A Generic kit set has an off hand and augment sockets** (D-288's table has one weapon only).

## Screens

### 0. Overview (`0_overview.png`), where the page opens and where B returns
- **Top:** member tabs (Q / E), "Starting equipment", the class; top right the saved line (green "Saved: every trial starts
  with this." / amber "Not set: trials start on the class equipment.").
- **Left:** "Gear" with **Cells** diamonds on the same line (used of budget). Entries, one line each: icon, set name,
  "kind · element", and a **"Skills n/m"** chip. Under them "+ Add gear" (no count). Then "Items · n of m slots":
  item rows (name, "xN of max M · from your inventory") and "+ Add item" (hidden when the slots are full).
- **Middle, "In this set":** the lit entry's pieces (Main hand, Off hand, Augment ×2; an empty one dim), then
  "Skills n / m" with numbered rows (name, source, EP) and dim "Empty skill slot" rows.
- **Right:** the set's name, "kind · element", its numbers (Power, Guard, Scaling, Element, Cells, Skills).
- **Keys:** Q / E member, Up / Down entry, **A Select**.

### 1. Gear view (`1_gear.png`): A on a set
- Left stays (the set lit). **Middle:** the set's name; tabs **Main hand · Off hand · Augment · Augment**, cycled by
  **LB / RB** (an empty slot's tab dim); a grid of that slot's choices (the starter list for the class), the one in
  the set ticked. **Right:** the piece under the cursor (name, tier, slot · type, picture, Power, Scaling, Speed,
  Cells, blurb).
- **Keys:** LB / RB slot, arrows piece, A put in, **Y skills view**, B back to the overview.

### 2. Skills view (`2_skills.png`): Y inside the set
- **Middle:** tabs **Skill 1 · Skill 2 · …** (LB / RB; empty slots dim); a grid of every skill the whole set gives
  (each piece's skills plus the crystal's element), each picked one badged with its slot number. **Right:** the
  skill under the cursor (name, tier, "X skill · from <piece>", EP, effect, targets, blurb, and "A: put in as Skill
  n" in violet).
- **Keys:** LB / RB skill slot, arrows skill, A put in (on a numbered skill: swaps it in), **Y gear view**, B back.

### Resonator / Caster (`4_resonator.png`, `5_refractor.png`)
**Redrawn to this pattern 2026-12-01.** Same three views and keys as the Generic.
- **Adapter sets (`4_resonator.png`, approved by Crown 2026-12-01; Crown: it's the adapter screen, not a
  Resonator screen, so it shows for whoever carries an adapter):** each **ring is a set** (an entry with "Spells n/m"). In this set: the ring, its crystal; the
  spells are the numbered slots (Y in the set flips to them, as `2_skills`). Items as the Generic.
- **Caster (Refractor):** the **Innate** entry is always first ("Spells n/m"); In this set: its element; spells are
  the numbered slots. "+ Add gear" is a locked row saying why (no gear needed). **Items as the Generic** (D-297.6: every class can
  bring starting items).
- **Caster (`5_refractor.png`, approved by Crown 2026-12-01):** no "In this set" header; the middle is headed **Skills** with the numbered
  slots, and skill rows don't repeat the element.

### Broken Darkness (`6_broken_darkness.png`, approved by Crown 2026-12-01)
- **Left:** one entry **"Innate: Darkness"** (Crown: the Innate entry always reads "Innate: <element>", the Caster's
  too), "Skills n" across all pools; **Budget n / 48** (`BD_SPELL_BUDGET`) where the cells sit. Gear locked as the Caster;
  items as the Generic (D-297.6).
- **Middle, "Skills": a list of element pools that open in place** (Crown). A fixed order, **Darkness first** (no
  "base" label, Crown), then the elements it can absorb (Fire, Water, Earth, Wind, Light, Lightning,
  Void; never Reality). The open one is lit (chevron up, "n / 6", `MAX_EQUIPPED_SLOT_POOL`) with its 6
  numbered skill slots under it, in place; the rest stay closed.
- **Right:** the pool, "Castable while <element> is absorbed", budget used, and how absorbing works.
- **Keys:** ↑↓ move through elements and skill slots; A on an element opens it (in place, closing the other), A on a
  slot picks its skill; B back.
- Data: `FCombatLoadout::InnateSpells` (Darkness) and `BDSpellPools`; rules `docs/Architecture/BrokenDarkness.md`
  (BD Spell Pools); validation `FCombatLoadout::ValidateBDSpellLoadout`.

## Data today (what the build reads)
- Page: `UGateKitWidget::Open` (`GateKitWidget.h:22`), `Load` (`GateKitWidget.cpp:55`), `LoadMemberPick` (`:62`),
  `MoveMember` (`:84`), `MoveRow` (`:93`), `ChangeRow` (`:104`, saves at once), `Refresh` (`:180`), keys
  `NativeOnKeyDown` (`:204`).
- Model `WoRGateKit` (`Public/UI/Trial/GateKitModel.h`): `GatherMembers` (`GateKitModel.cpp:173`),
  `FindStarterList` (`:190`), `GetRowLines` (`:213`), `GetSkillChoices` (`:243`), `MakeDefaultPick` (`:253`),
  `StepRow` (`:308`), `Save` (`:344`).
- Pick / lists: `FClassStarterList` (`ClassDefaultLoadoutData.h:50`), `FStartKitPick` (`:77`).
- Saving stays immediate (no confirm), as today.
