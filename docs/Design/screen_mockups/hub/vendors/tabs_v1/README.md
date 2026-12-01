# Vendor tabs v1 (draft, 2026-12-01)

Waiting for Crown's review. BUILD notes follow approval.

- `1_curses.png`: Spiritualist > **Curses**. Replaces `UCurseClearWidget` (console only, `wor.UI.ClearCurse`). The page
  already exists in the vendor screen's model: `WoRVendorScreen::BuildCursesPage` (`VendorScreenModel.cpp:656`); tabs
  `GetTabs` (`:247`). Price is `UCurseData::GetClearPrice`, in the curse's essence (`CurseData.cpp:11-23`).
- `2_item_slots.png`: Jeweler > **Item slots**. Replaces `UItemSlotUpgradeWidget` (console only, `wor.UI.ItemSlots`).
  Model: `BuildItemSlotsPage` (`VendorScreenModel.cpp:432`); price 200 + 100 per slot bought, paid in the hub money
  (`ItemSlotUpgrade.h:16-19`, `ItemSlotUpgrade.cpp:19-22`); 10 to start, 20 at most (`InventoryConstants.h:33/37`).
  Left is the party (not a grid); middle the pouch's 20 slots, the next one lit "+1".
