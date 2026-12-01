# Void Market v1: build note

Approved by Crown 2026-12-01 (`1_passive.png`, `2_unlock.png`, `2b_unlock_tier.png`; `make.py` redraws them).
Replaces the plain row page `UVoidMarketWidget` (`Private/UI/Hub/VoidMarketWidget.cpp`, C++ placeholder, D-024).
What it sells, with ranks and references: **`docs/Design/VoidMarketUpgrades.md`** (the list; keep it current).
System: `docs/Architecture/VoidMarket.md`.

**Changes from today's code (record as a D-xxx before building):**
1. **Ranks.** Every upgrade is one row with ranks (Hades' Mirror of Night). Replace `Requires` chains (`Spoils1` →
   `Spoils2`) with `MaxRank`; save `Id → rank` (`FSavedVoidMarket`). An old save with `Spoils2` reads as rank 2.
2. **Unlocks are ranked and for everyone:** rank 1 unlocks the piece (usable at **F**), ranks 2–5 raise its
   starting tier E → D → C → B; its skills / spells rise with it. Any character can pick it at the Gate if their
   slots and cells allow (`AddUnlocks`, `VoidMarketSubsystem.cpp:129`, already one shared list).
3. **New passives** (list doc): cells, item slots, item caps (from the Gate kit rules), loot chance (adds to Spirit's
   Luck), better finds, second wind, starting Prisms, reroll, safe leaving, inventory slots (`1b_pouch.png`: your own inventory item slots, `ITEM_SLOTS_START` / `_MAX`, moved from the Jeweler; Crown
   2026-12-01). Each needs a kind in `EVoidUpgradeKind`
   (`VoidMarketData.h:10`) and its hook.

## Screen
- **Top left:** "Void Market", under it "Bought once, kept for good". **Top right:** the Gold chip
  (`ECurrencyType::Prisms`, named by `WoRGameNames::GetCurrencyName`).
- **Left, Upgrades:** "n of m ranks"; group chips **All · Passives · Unlocks** (LB / RB); a grid, one tile per
  upgrade (passives first, then unlocks). Each tile shows **rank pips** under its icon (filled = bought). Fully
  bought: the tick corner. An unlock not bought yet: **locked** (not usable). Legend: rank bought · all bought ·
  not unlocked.
- **Middle:** the focused upgrade: name (an unlock shows its current tier badge), pips top right, "Passive · rank
  n of m" / "Unlock · rank n of 5" / "Unlock · for everyone"; picture; an unlock shows the piece's own stats
  (Power, Scaling, Speed, Cells / its spells); a passive one plain line. Short.
- **Right, Details:** two lines only: **"Rank up F → E"** (a passive: "+10% → +20%"; a locked unlock: "Unlock
  Locked → F") and **"Gold 1,240 → 990"**. When it can't be bought: one amber line ("Not enough Gold.").
  All ranks bought: "Maxed".
- **Keys:** A **Buy rank** (a locked unlock: **Unlock**), asking in the Yes / No box with No lit
  (`UWoRYesNoBox::Ask`, as `AskToBuy` does today, `VoidMarketWidget.cpp:88`); arrows move; LB / RB group;
  B Back.

## Data (today's code)
- Page: `UVoidMarketWidget::Open` (`:44`), `GetRowLines` (`:58`), `AskToBuy` (`:88`), `Buy` (`:120`), `Refresh`
  (`:195`).
- Market: `UVoidMarketSubsystem` (`Private/Hub/VoidMarketSubsystem.cpp`): `CanBuy` (`:50`), `Buy` (`:75`),
  `GetRefusalText` (`:93`), `AddUnlocks` (`:129`), `GetStarterTierBonus` (`:157`).
- Rows: `UVoidMarketData` / `FVoidMarketUpgrade` (`Public/Hub/VoidMarketData.h`), `DA_VoidMarket`.
