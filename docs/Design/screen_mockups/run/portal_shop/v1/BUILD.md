# Portal shop v1: build note

Approved by Crown 2026-12-01 (`1_buy.png`; `make.py` redraws it). Replaces the plain row page `UPortalShopWidget`
(`Public/UI/Hub/PortalShopWidget.h`, C++ placeholder, D-024). Look: the vendor screens (`hub/vendors/v2/BUILD`
pattern: stock grid left, the focused piece middle, Details right).

**Rule changes this design needs (Crown, 2026-12-01; record as a D-xxx changing D-289 before building):**
1. **Where:** the shop is **inside the trial**, a vendor at the **entrance rest spot** (a row on the rest menu, like
   the Blacksmith: `WoRRestSpot::GetServiceVendor`, `TrialRestSpot.h:41`), not a hub merchant by the portal
   (today: `MerchantInteractable.cpp:159-161` opens it from a hub merchant, `EMerchantType::PortalShop`,
   `MerchantData.h:28`).
2. **Money:** the trial's money, **Prisms** (`ECurrencyType::Gold`, D-159). Today `PortalShopRules::PRICE_CURRENCY`
   is the hub Gold (`ECurrencyType::Prisms`, `PortalShop.h:17`). `// TODO:` a run has no Prisms at the entrance:
   either a starting amount or the shop is used on a return visit; set the number.
3. **No points here:** pillar points are the entrance rest spot's Level up (`run/rest_spot/v2/BUILD.md` §2,
   `RUN_START_SPOT_POINT_PRICE`, `TrialRestSpot.h:103`). Drop the Points rows and `TryBuyPoint` from this page
   (`PortalShop.h:30`, `PortalShop.cpp:57`).
4. **Stock:** weapons, adapters, items and apparel (today only the starter list's weapons and rings,
   `GetGearForSale`, `PortalShop.h:34`). `// TODO:` the stock list and prices (`GEAR_PRICE` = 100, `PortalShop.h:19`).
5. **No "buying for":** a buy goes into the **party inventory**; the player hands it out from the inventory screen.
   Today `TryBuyGear` takes a member (`PortalShop.h:31`, `PortalShop.cpp:81`) and `GivePortalGear` hands pieces to
   members at the run start (`TrialRunSubsystem.cpp:352`); the member argument goes.
6. Bought things **last this run** (as today).

## Screen (`1_buy.png`)
- **Top left:** "Portal Shop", under it "Entrance rest spot · for this run · goes to the inventory". No tabs.
- **Top right:** one wallet chip, **Prisms** (named by `WoRGameNames::GetCurrencyName`; never type the word).
- **Left, Stock:** filter chips **All · Weapons · Adapters · Items · Apparel** (icons), "n for sale"; the grid of
  stock tiles (tier bottom-left); what can't be bought (not enough Prisms) locked, the reason on the right.
- **Middle:** the focused piece: name, tier, "kind · hands · this run", picture, stats (Power, Scaling, Speed,
  Cells; items show their effect), and "Goes to the party inventory; give it to anyone from there. Leaves when the
  run ends."
- **Right, Details:** "If you buy <piece>": "In the inventory 0 → 1", "Prisms 240 → 140" (after-price green when it
  can be afforded, as vendors v2; a refusal line in amber otherwise).
- **Keys:** A Buy (asks in the Yes / No box, No lit: `UWoRYesNoBox::Ask`, as `AskToBuy` does today), arrows move,
  LB / RB filter, Y Sort, B Back to the rest menu.
- **After a buy:** a short line at the bottom of Details: "Bought. It's in the inventory." (today's `Bought` text
  changes from "lasts the next run only").
