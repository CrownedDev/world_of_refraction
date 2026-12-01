# Vendor tabs v1 (draft, 2026-12-01)

Cleanse approved 2026-12-01 (BUILD_cleanse.md). Item slots waiting for review.

- `1_cleanse.png`: Spiritualist > **Cleanse** (Crown: the tab is "Cleanse", not "Curses"; today `TabCurses`,
  `VendorScreenModel.cpp:280`). Replaces `UCurseClearWidget` (console only, `wor.UI.ClearCurse`). Model:
  `WoRVendorScreen::BuildCursesPage` (`VendorScreenModel.cpp:656`); price `UCurseData::GetClearPrice`, in the curse's
  essence (`CurseData.cpp:11-23`).
  **Rule change (Crown, 2026-12-01; record as D-xxx):** curses are renamed **Brands** on screen, and a brand can
  **give and take** (gains in green, losses in red). Today a curse only takes: its fields are penalties only.
  Code names (`UCurseData`, `UCurseSubsystem`) can stay; on-screen text says brand.
  **The details show what the brand does** (Crown): one line per non-zero `StatPenalty` / `ResistancePenalty` field
  (`CurseData.h:40-44`). They are added to every character the player owns while held (`CurseSubsystem.cpp:296`,
  `LoadoutComponent.cpp:3977/4012`). Today the row shows only `Description` (`VendorScreenModel.cpp:675`). The right
  panel shows the lit member's numbers now and after the cleanse (LB / RB changes the member).
- `2_item_slots.png`: Jeweler > **Item slots**. Replaces `UItemSlotUpgradeWidget` (console only, `wor.UI.ItemSlots`).
  Model: `BuildItemSlotsPage` (`VendorScreenModel.cpp:432`); price 200 + 100 per slot bought, paid in the hub money
  (`ItemSlotUpgrade.h:16-19`, `ItemSlotUpgrade.cpp:19-22`); 10 to start, 20 at most (`InventoryConstants.h:33/37`).
  Left is the party (not a grid); middle the pouch's 20 slots, the next one lit "+1".
