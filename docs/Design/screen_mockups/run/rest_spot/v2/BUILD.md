# Rest spot v2: build note

Approved by Crown 2026-12-01. Images in this folder; `make.py` redraws them. Replaces the plain button pages
`URestSpotWidget` and `ULevelDropWidget` (C++ placeholders, D-024). Same look as the vendor and inventory screens:
cut-corner panels, violet focus, key hints bottom right. Behaviour stays as the code has it unless a line here says
"new".

## 1. Rest menu (`1_rest_menu.png`, `1b_rest_menu_vendor.png`)

Today: `URestSpotWidget` (`Public/UI/Hub/RestSpotWidget.h:15`), rows built in `RebuildWidget`
(`Private/UI/Hub/RestSpotWidget.cpp:94`), shown / hidden in `Refresh` (`:179`). Row model: `WoRRestMenu::BuildRows`
(`Public/UI/Hub/RestSpotMenuModel.h`).

- **Top left:** "Rest spot", under it the spot kind and the trial name.
- **Top right:** the run wallet, one chip: **Prisms** (`ECurrencyType::Gold`, named by `WoRGameNames::GetCurrencyName`,
  `WoRGameNames.cpp:544`, D-159). Never type the word.
- **Left column, rows in this order** (a row is hidden when its rule says so, as `Refresh` does today):
  1. **Level up**, badge "+N" when the lit member's party has points to place (`URunStateComponent::GetUnspentLevels`).
  2. **Inventory**: **opens `UInventoryScreenWidget::Open(PC)`** (the approved inventory screen, B-441, which has Give).
     Today it opens the obsolete `UInventoryWidget` (`RestSpotWidget.cpp:405`): that grey "Next character / Next item /
     Next receiver / Give / Whole stack" page is the one Crown flagged. One-line change; no new give screen.
  3. **Vendor row** (Blacksmith at an anvil, Spiritualist at a ritual tree): label `GetMerchantTypeName(Vendor)`,
     shown when `WoRRestSpot::GetServiceVendor` (`TrialRestSpot.h:41`) is true (`HandleServiceClicked`, `:408`).
  4. **Revive the {foe}**, badge "n of 3": `MakeReviveRowText` (`TrialRestSpot.h:89`), shown when `CanReviveHere`
     (`:82`) and no vote is open. While a vote is open the row reads **"Revive: vote open"** with no badge.
  5. **Invite** (host only), 6. **Hand over host** (`CanHandOverFrom`), 7. **Extract** (`CanExtractHere`, `:70`; a
     client's row reads "Leave").
- **Middle panel:** "The party is restored." and one line per member: name (cut with "…" if long), HP bar and EP bar
  with the value inside (white on the darker bar).
- **Right panel:** describes the lit row. Level up: one line per member with "+N" or "—". The spot's points line
  (today's `ServiceText`, `RestSpotWidget.cpp:197-201`) sits at the bottom of this panel. Vendor: one plain line.
- **Keys:** Up / Down move, A Select, B Close (`WoRMenuStyle::HandleButtonListKey` today).

## 2. Level up (`2_level_up.png`, `2a_level_up_buy.png`, `2d_level_up_rest_point.png`, `2b_level_up_cant_afford.png`, `2c_level_up_mini_boss.png`)

Today: `ULevelDropWidget` (`Private/UI/Hub/LevelDropWidget.cpp`: `Refresh` `:178`, `HandleBuyClicked` `:222`,
`Place` via `HandleMindClicked` `:268`). Placement rules: `Public/Trial/LevelDropPlacement.h` (`WoRLevelDrops`).

- **Top left:** member tabs, names only (no counts on the tabs), LT / RT switch member (replaces "Next member").
  Title: the member's name.
- **Top right:** **Points** chip (that member's points to place, `GetUnspentLevels`) beside the **Prisms** chip.
- **Left, three pillar rows:** Mind, Body, Spirit. Each: name, "Scales …" sub-line, "live / 7"
  (`GetLiveLevel`; over the cap shows as "+N extra", `GetOverCap`). The lit row shows "→ n+1" when A would act.
- **Fourth row, "Rest point"** (new name, Crown): points for sale here.
  - Sub-line: **"N available"** at the start area (`RUN_START_SPOT_POINTS_FOR_SALE` minus `GetRunStartSpotBuys`,
    `TrialRestSpot.h:100`, `TrialRunSubsystem.h:269`). At a found spot (no limit): **"Available"** without a number
    (default; Crown can change it). Where `SellsPointsHere` (`TrialRestSpot.h:51`) is false, e.g. a mini-boss spot:
    **"None"**, row greyed, no price.
  - Right side: the price, `GetPointPriceHere` (`:53`; start area 20, found spots 2x), in Prisms. Red when the
    wallet is short.
- **Right panel:** the lit row. On a pillar: "Body 5 → 6" and, with 0 points but some available, **"Buy and place:
  N Prisms"**. On Rest point: "Buy a point to place: N Prisms". Short: "Not enough Prisms" in red. Footer line:
  "Points are for this run only. 7 is the cap; a point past it banks as +1 extra."
- **Keys:**
  - On a pillar with points: **A Place**.
  - On a pillar with 0 points and some available and affordable: **A Buy and place** (new: buy via
    `WoRRestSpot::TryBuyPointHere`, then place on that pillar in one press).
  - On Rest point, available and affordable: **A Buy** (adds 1 to Points).
  - Can't act: no A hint. **B Done.** LT / RT member.
- **Mini-boss spots:** the free point is already added to Points on arrival (`GiveFreePoints`, `TrialRestSpot.h:58`);
  nothing extra on this screen.
- **Client in co-op:** buying is host-only today (`TryBuyPointHere` refuses on a client): show the refusal text
  in the right panel in place of the price line.

## 3. Revive vote (`3_revive_vote.png`)

Today: `VoteText` / `VoteYesButton` / `VoteNoButton` in `URestSpotWidget` (`Refresh`, vote block near `:262`),
data `AWoRGameState::GetReviveVote`, redraw on `OnReviveVoteChanged`.

- Panel beside the menu: "Revive the {foe}?", one line on what it means, "Everyone must agree", one line per voter
  (Yes in green, "…" waiting), "n of m said yes".
- **Keys:** A Yes, X No (shown only while this player still has to answer: `ReviveVote::IsWaitingFor`), B Back.

## 4. Extract confirm (`4_extract_confirm.png`)

Today: `HandleLeaveClicked` (`RestSpotWidget.cpp:432`), `ConfirmText` / `PayoutText` in `Refresh`.

- Use the shared Yes / No box (`UWoRYesNoBox::Ask`, `Public/UI/Menus/YesNoBox.h:20`, D-286), opening on **No**.
- Body: `GetLeaveConfirmText` (`TrialRestSpot.h:77`), then a two-column table **Earned / You get** for
  **Gold** and **Dormant Essence** (the take-home pay: `GetRunEndPayout`, `TrialRunSubsystem.h:318`; "You get" =
  × `LEAVE_EARLY_SHARE`, `RunRewards.h:47`).
- A client sees the "Leave your friends' run?" text with no table.
- **Keys:** Left / Right, A answer, B Stay.

## Not in this set

- Give / trade: the inventory screen (see row 2 above).
- Hand over host and Invite open their existing screens (`UHandOverConfirmWidget`, `UInviteScreenWidget`).
