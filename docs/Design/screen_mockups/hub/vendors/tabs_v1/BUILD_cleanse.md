# Spiritualist > Cleanse: build note

Approved by Crown 2026-12-01 (`1_cleanse.png`, redrawn by `make.py`). Replaces `UCurseClearWidget`
(`Public/UI/Hub/CurseClearWidget.h`, console page `wor.UI.ClearCurse`, D-024). The page is one tab of the vendor screen,
in the vendor v2 look (`../v2`).

**Rule changes this design needs (Crown, 2026-12-01; record as D-xxx before building):**
1. **Curses are "Brands" on screen.** Every player-facing word: tab, titles, empty note, refusals, the character
   sheet group (`CharacterSheetModel.cpp:381`). Code names (`UCurseData`, `UCurseSubsystem`, `CurseId`) stay.
2. **A brand can give and take.** Today `StatPenalty` / `ResistancePenalty` (`CurseData.h:40-44`) are added as-is,
   so a positive value already works as a gain (`CurseSubsystem.cpp:296-297`). The field names and comments say
   "penalty"; `// TODO:` rename them (or add a note) when the first brand with a gain is authored.
3. **Brands have a duration** (Crown, 2026-12-01): a number of battles, a number of runs, or until a condition
   (e.g. the next boss beaten); some may last until cleansed. Shown as a "Lasts" line ("3 more battles", "2 more
   runs", "until the next boss", "until cleansed"). Today a curse is held until cleared (`UCurseSubsystem`), no
   duration. `// TODO:` the duration kinds and which brands get which.
4. **The tab is "Cleanse"** (today `TabCurses` "Curses", `VendorScreenModel.cpp:280`).

## Layout
- **Top:** "Spiritualist", sub "Cleanse a brand · hub only", tabs (Q / E), the wallet (Gold, the essences).
- **Left, "Your brands" (n held):** a grid of tiles, one per held brand, with the tier badge. A brand that can't be
  cleansed has a lock. Empty: "You hold no brands."
- **Middle:** the lit brand: name, tier, "Brand · on every character you own", picture. Then **one line per non-zero
  field** of `StatPenalty` and `ResistancePenalty`: a gain in green with "+", a loss in red with "−"
  (resistances in %). Then "Lasts: <duration>", "Cleanse price: N <essence>" and the description.
- **Right, "Details":** "If you cleanse <brand> (<member>)": Brands held n → n−1, then each stat the brand touches
  for the lit member, now → after (green = better, red = worse), then the essence now → after. A refusal (not in the
  hub, not enough essence) shows here in amber.

## Keys
- Arrows: brand. **A: Cleanse** (asks in the Yes / No box, No lit, as the vendor screen does). **LB / RB: member**
  (whose numbers the right side shows). Q / E: tab. B: back.

## Data today
- Rows: `WoRVendorScreen::BuildCursesPage` (`VendorScreenModel.cpp:656`): name, tier, price, refusal. It shows only
  `Description` today (`:675`); add the stat lines from `UCurseData::StatPenalty` / `ResistancePenalty`.
- Held: `UCurseSubsystem::GetHeldCurses` (`CurseSubsystem.h:35`), asset `FindCurseAsset` (`:33`).
- Cleanse: `PayToClearCurse` (`:31`), refusal `GetClearRefusal` (`:32`); hub only, `UCurseClearWidget::CanClearHere`.
- Price: `UCurseData::GetClearPrice` / `GetClearCurrency` (`CurseData.cpp:11-23`), from the brand's tier (D-169).
- After numbers: the member's stats with and without the brand (`LoadoutComponent.cpp:3977/4012` add the total).
