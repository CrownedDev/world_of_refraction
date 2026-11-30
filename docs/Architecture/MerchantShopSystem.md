# Merchant & Shop System

## Overview

The hub merchant pipeline: authored merchant data assets → a placeholder in-level
interactable → a modal shop window that prices and buys through the economy. The
player walks up to a merchant cube in the hub, presses E (`IA_Interact`), and a
three-column shop window opens — stock list, hover detail panel, cart with
per-currency totals. Confirm hands the cart to
`UEconomyService::Purchase(Owner, Items)` as one atomic transaction (see
[`EconomySystem.md`](./EconomySystem.md)).

Design reference: `docs/Design/Resources_Design.md` ("Hub/Trial Merchants —
LOCKED DESIGN"). v1 = **fixed authored stock lists**; the §12 rolled/reroll stock
and the registry tag-QUERY are v2 layers. Currency is **context-driven** (hub =
Prisms, trial = Gold), so the same merchant asset serves both contexts — currency
is deliberately NOT a field on the merchant.

## Architecture

### `EMerchantType` (5 archetypes)

Blacksmith (weapons, augment stones) · Jeweler (rings; item slots, Q-239) · CombatMaster
(abilities) · SpellShop (spells) · Spiritualist (evolutions, crystals, repairs).
**D-173 (Crown, 2026-11-12):** the Stone Smith (`EMerchantType::StoneSmith`, B-195) merges into the
Blacksmith; B-409 retires it in code and data.
Item-type → merchant is automatic from the item's class (the merchant map);
vendor tags only override. Selling a type outside the map is a **validation
warning**, not an error — deliberate overrides are allowed.

### `FMerchantStockEntry` (`MerchantData.h`)

One shop-shelf line, and also the **cart element** handed to
`UEconomyService::Purchase`. EXACTLY ONE of:
- `Asset` (`UPrimaryDataAsset*`) — asset-backed goods: `UWeaponData`,
  `URingData`, `USpellData`, `UAbilityData`, `UEvolutionItemData`.
- `Crystal` (`FCrystalId`) — count-based goods with no data asset: gem crystals
  and augment stones (Type + Tier).

Plus `Count` (ClampMin 1). `IsAssetEntry()` / `IsCrystalEntry()` discriminate.
Prices are NOT authored — pricing is tier-keyed via `EconomyYield` at purchase.

### `UMerchantData` (`UPrimaryDataAsset`)

- `MerchantType` (`EMerchantType`).
- `AvailabilityTags` (`FGameplayTagContainer`) — locked availability rules
  (option a): **empty = hub-only** (the default); `Trial.X` = trial-only,
  hierarchical (`Trial.Garnet` matches any Garnet floor, `Trial.Garnet.Floor1`
  that floor); `Hub` + `Trial.X` = both contexts. Queried via `AppearsInHub()` /
  `AppearsInTrial(ContextTag)`. The tags (`Hub`, `Trial`, `Trial.Garnet`,
  `Trial.Garnet.Floor1`) live in `Config/DefaultGameplayTags.ini` — the
  project's first gameplay tags.
- `Stock` (`TArray<FMerchantStockEntry>`) — v1 fixed authored list.
- Debug: `GetMerchantString()` (formatted snapshot), `PrintMerchant()` and
  `ValidateStock()` CallInEditor buttons, `IsDataValid` — all share
  `CollectStockIssues` (structural problems → errors; wrong-type-for-merchant →
  warnings).

### The five authored merchants (`Content/Data/Pool/Merchant/`)

All stock is Count=1 per line; every merchant also stocks all 12 crystals
(9 gems + DamageStone + AbilityStone + Quartz) at E-tier. **B-437 (D-175): the Ability Stone
is removed from the code; its stock line on each merchant now loads as an empty line (the
`AbilityStone` → `None` redirect) until the editor step deletes it, leaving 11 crystals:**

| Asset | Enum type | Stock |
|---|---|---|
| `DA_Merchant_Blacksmith` | Blacksmith | 32 = 18 weapons + 12 crystals + 2 potions |
| `DA_Merchant_Jewler` *(sic)* | Jeweler | 53 = 51 lines (rings per `Resources_Design.md` §5.1c, and the 12 crystal lines) + 2 potions |
| `DA_Merchant_CombatMaster` | CombatMaster | 5 = Quick Strike + Force Strike + Over Under + Heavy Attack + WhirlWind (B-601: only the refined sword skills; B-595b/c/d add the last three) |
| `DA_Merchant_Refractor` | SpellShop | 29 = 15 spells + 12 crystals + 2 potions |
| `DA_Merchant_Evolutionist` | Spiritualist | 41 = 27 evolutions + 12 crystals + 2 potions |

Each ends with a Health Potion and an Energy Potion line (B-579, tier F). A home shop shows both; a trial vendor rolls them like any other line of its own list, so it may show neither.

(`DA_Merchant_Test` under `Content/Data/Merchant/` is the wiring-test asset.)

### The pool asset library (`Content/Data/Pool/`) — the stock source

Authored on this branch as the persistent item library the merchants sell from
(and the future Pool-arc persistence layer draws on). ~274 assets, organized
`Pool/<Generic|Element>/<Weapons|Rings|Evolutions|Spells>/…`:

- **27 weapon templates** — 18 single (Sword ×6, Greatsword ×4, Axe ×4,
  SwordAndShield ×4) + 9 dual (DualDagger ×3, DualSword ×3, DualAxe ×2,
  Gauntlets ×1).
- **~204 attacks + abilities** — 12 clusters of 17 (5 attacks + 12 abilities)
  per weapon-family × physical type: {Sword, Greatsword, Axe, SwordAndShield} ×
  {Slash, Pierce, Impact}. Each asset carries its authored
  `PhysicalDamageType` (see [`WeaponSystem.md`](./WeaponSystem.md) — the
  weapon no longer has one). The 18 single weapon templates are wired to these
  attacks/abilities.
- **10 rings** — Generic + 9 element rings (one per element gem).
- **27 evolution crystals** — 3 per element × 9 elements.
- **15 Generic spells + 4 effect defs** — Conjuration (Bolt/Lance/Missile/
  Storm/Wave), Enhancement (Might/Grace/Warding/Aura/EnhancementAura),
  Restoration (Mend/Restore/Renewal/Cleanse/Rally) + Might/Grace/Warding/
  Renewal effect definitions.

### `AMerchantInteractable` (`AActor`)

Placeholder hub merchant: an engine-cube mesh (root) + a pawn-only
`USphereComponent` trigger whose radius IS the interaction range. Overlap
begin/end tracks `PawnInRange` (weak; single-player hub — latest wins) and shows
an on-screen "Press E" hint. No registration, no traces:
`FindNearestInRange(Pawn)` (static) scans trigger overlap state — the hub
controller's `IA_Interact` event calls it and `Interact()`s the result
(wired in `BP_HubPlayerController`).

`Interact()`: null-`Merchant` → on-screen warning; otherwise resolves
`UMerchantShopSubsystem` and calls `OpenForMerchant(Merchant, PawnInRange)`.

### `UMerchantShopSubsystem` (`UGameInstanceSubsystem`, `Config=Game`)

Owns the shop-window **lifecycle**, no purchase logic:

- `OpenForMerchant(Merchant, Instigator)` — closes any open shop, stamps
  `ActiveMerchant`/`ActivePawn` **before** creating/adding the widget (the
  widget self-resolves them in `NativeConstruct` — the subsystem never knows
  the concrete widget type), then brackets the modal state: **UIOnly input +
  cursor + pause** (the hub is real-time).
- `Close()` — tears down the widget and restores input/cursor/unpause; safe
  no-op when nothing is open. The widget's Close button routes here so the
  bracket always unwinds.
- `ShopWindowClass` (`Config`) — authored in `DefaultGame.ini`
  (`[/Script/world_of_refraction.MerchantShopSubsystem]` →
  `/Game/UI/Shop/WBP_ShopWindow`). Null class = **NO_UI_YET fallback**: Open
  logs and skips widget + modal bracket, so PIE can never soft-lock without a
  Close path.
- All state refs are weak — the viewport owns the widget lifetime.

### `UShopWindowWidget` (C++ base of `WBP_ShopWindow`)

ALL logic in C++; the WBP supplies layout only, wired by `BindWidgetOptional`
name. Buttons bind in C++ (`AddUniqueDynamic` in `NativeConstruct`) — no WBP
OnClicked graphs. Three columns:

1. **Stock** — `StockList` (`UListView` of `UShopEntryObject`, the UObject
   carrier for `FMerchantStockEntry` + a weak `ParentWindow` back-ref stamped
   before `SetListItems`).
2. **Detail panel** (3e) — `DetailName/Tier/Description/Stats/Cost` + a single
   `DetailAddButton` (replaces per-row Add). Populated by `SetHoveredEntry`
   (rows call it on hover; defaults to the first stock entry). `DetailStats`
   shows per-type stat lines — attack/spell lists, damage numbers, scaling
   grades, and for crystals the `CrystalDescription::GetItemEffectText`
   mechanical sentence (3j; see [`ItemSystem.md`](./ItemSystem.md)).
   `DetailCost` shows the line cost via a one-entry `PreviewCartCost`.
3. **Cart** — `CartList` + `CartTotalsPanel` + Confirm/Close. `AddToCart`
   coalesces same-item lines (3c); `RemoveFromCart` decrements the first
   matching line, 0 removes. `Cart` (`TArray<FMerchantStockEntry>`) is the
   exact array handed to `Purchase`.

Totals (3h): `RefreshTotals` prices the cart with ONE
`UEconomyService::PreviewCartCost` — the same builder `Purchase` charges with,
so display and charge can never drift — and fills a pooled
`| Currency | Cost | Wallet |` table (header + one row per currency: Prisms,
Skill, each `EEssenceType`). Rows are built **once** into `CartTotalsPanel`
(`EnsureTotalsPool` — the TransBuffer gotcha: never recreate widgets inside a
designer-placed widget); refresh only updates texts/colors/visibility, red on
shortfall, and gates the Confirm enable.

Other mechanics: purchase toast auto-hides via `FTSTicker` (NOT a world timer —
the hub is paused under the shop, `FTimerManager` never fires);
`UCurrencyComponent::OnCurrencyChanged` re-runs totals/enable on any wallet
movement; `GetShopString()` is the debug snapshot (merchant, purchaser, cart,
totals, affordability).

### `UShopRowWidget` (abstract C++ base of `WBP_StockRow` / `WBP_CartRow`)

`IUserObjectListEntry` row for both lists. Texts refresh in
`NativeOnListItemObjectSet` (fires per pooled re-bind); buttons bind once in
`NativeConstruct`. Stock rows: `RowName/RowTier/RowCost`, hover →
`NativeOnMouseEnter` → `ParentWindow->SetHoveredEntry`. Cart rows:
`RowName/RowCount/RowCost/RemoveButton` → `RemoveFromCart`. The static
`NameFor/TierFor/DescriptionFor` builders are the ONE display ladder shared
with the window's detail panel. Line cost = one-entry `PreviewCartCost`.
`OnEntrySet` is the BP hook for extra visuals per re-bind.

## Integration Points

- `UEconomyService::PreviewCartCost` (display) / `Purchase` (charge) — the
  single shared cost builder; see [`EconomySystem.md`](./EconomySystem.md).
- `UCurrencyComponent::OnCurrencyChanged` → `HandleCurrencyChanged` → totals
  refresh.
- `BP_HubPlayerController` `IA_Interact` → `FindNearestInRange` → `Interact()`
  → `UMerchantShopSubsystem::OpenForMerchant`.
- Display helpers: `UShopRowWidget::NameFor/TierFor/DescriptionFor`,
  `ItemIdentity::GetTypeName` / `GetDisplayName`,
  `CrystalDescription::GetItemEffectText` / `GetCrystalText`,
  `EconomyYield` scaling-grade letters.
- Config: `DefaultGame.ini` (ShopWindowClass), `DefaultGameplayTags.ini`
  (availability tags).

## Known Limitations / TODOs

- **v1 fixed stock.** The §12 rolled/reroll stock generator and the C0 registry
  tag-QUERY replace/augment the authored `Stock` lists later; tags are authored
  from day one so that migration is "swap list for query".
  B-179 adds the first rolled layer: in a trial the shop shows `MerchantStockRoll::Roll` of the
  authored list (seeded per run); no trial/zone pool exists yet, so the pool is the merchant's own
  `Stock` (Q-179).
- **Hub context only.** Prisms is the only wired currency; the trial context
  (Gold) exists in design + availability tags but no trial flow consumes it. Trial vendors
  roll their stock (B-179) but still charge Prisms (Gold shops: B-073).
- **Quality is a C placeholder** in equipment pricing until the shop-roll
  generator lands (see EconomySystem cost table).
- **Spiritualist "repairs"** are named in the archetype but unimplemented.
- **Placeholder visuals** — engine cube + on-screen hint text; 3D models /
  shop-door interaction come later per the locked design.
- **Asset-name mismatches** — `DA_Merchant_Jewler` (typo), and
  `Refractor`/`Evolutionist` asset names vs `SpellShop`/`Spiritualist` enum
  display names.
- Stock rows keep an unused `AddButton` bind (3e moved Add to the detail
  panel) — harmless if a WBP omits it (`BindWidgetOptional`).

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-07-11 | Initial system doc — covers the full arc: `UMerchantData` + tags (Cluster 1), `AMerchantInteractable` + `IA_Interact` loop (Cluster 2), `UMerchantShopSubsystem` (3a), `UShopWindowWidget` (3b), rows + coalescing cart (3c), row polish (3d), three-column + hover detail (3e), UI polish (3f–3i), stone effect text via `GetItemEffectText` (3j); 5 merchants stocked from the ~274-asset pool library. | feature/hub-merchants |
| 2026-07-11 | Jeweler restocked with the 27 themed rings (Stock 22 → 49; 3 per element, gem + 1–2 bundled Generic `DefaultSpells` — `Resources_Design.md` §5.1c taxonomy). Their bundled spells price into the shop cost via the 3l rule (`EconomySystem.md`): 126 P (1 spell) / 152 P (2 spells) at E. | feature/hub-merchants |
| 2026-10-26 | B-179 — trial vendors roll their stock per run. New `Merchant/MerchantStockRoll.h` (`Roll`: seeded partial shuffle, `TRIAL_VENDOR_STOCK_SIZE` lines in authored order; `SeedFor`: run seed mixed with a CRC of the merchant's asset path, stable across launches; `StockFor`: full list outside a trial). `UTrialRunSubsystem` rolls `RunSeed` in `EnterTrial` (`wor.Trial.Seed` forces it), clears it in `ExitTrial`, and serves `GetMerchantStock` (in a run when `RunSeed != 0`) plus debug `GetMerchantStockString` / `wor.Trial.PrintMerchantStock`; `UShopWindowWidget::RefreshStockList` reads it. Home shops unchanged. Spec `WoR.Merchant.StockRoll`. Q-179. | feature/B-179-trial-vendor-stock |
| 2026-10-26 | B-075: the modal bracket (pause, UI-only input, cursor) is tracked by `bModalActive` + `ModalController`, not the weak widget pointer; `IsOpen()` reads it. A window removed some other way no longer soft-locks the game: `UShopWindowWidget::NativeDestruct` closes the shop when it is the open window (`IsShowing`). `AMerchantInteractable::EndPlay` clears its interact hint. | fix/B-075-small-fixes |
| 2026-10-26 | B-195 (Q-195): hub services as V. `EMerchantType` appends `StoneSmith` and `LoadoutVendor`; `UMerchantData::VOutfitMesh` (V's mesh for that service, else the cube); `AMerchantInteractable::GetMissingServices` / `GetServicesString`, `wor.Hub.Services`; spec `WoR.Hub.Services`. The NPCs only sell until the upgrade / repair / merge / purchase-loadout screens exist. | feature/B-195-hub-services |
| 2026-11-03 | B-269: the shop's cost lines (detail, row) and wallet-totals labels read essence names from `WoRGameNames::GetEssenceName` (Generic = Quartz Essence, D-105; Reality = Unknown Essence, D-095) instead of the raw enum identifiers. The row cost line is still a built FString (TODO B-127). | fix/B-269-essence-names |
| 2026-11-04 | B-366c (D-002 notes, ER-21): a purchase pays its money line in the currency of the place. `PurchaseCostBalances::PaidFrom(Listed, Place)` (`Currency/EconomyService.h`) maps the listed Prisms line to `UEconomyService::GetPlaceCurrency`; `PurchaseImpl` checks, spends and refunds through it (buy-for too); `UShopWindowWidget::GetCostLineText(Cost, Place)`, the totals labels / wallet cells, Confirm and `GetShopString` follow it. Spec `WoR.Economy.RoundTrip`. | feature/B-366c-shop-place-currency |
| 2026-11-12 | D-173 (Crown): the Stone Smith merges into the Blacksmith (docs; code and data in B-409). Q-239 (Crown): the Jeweler sells item slots (B-239's placeholder `wor.UI.ItemSlots`; the Jeweler's merchant name lists them) | feature/B-239-item-slot-upgrades |
| 2026-11-14 | B-437 (D-175): the Ability Stone is removed from the code. Each authored merchant's Ability Stone stock line loads as an empty line (enum redirect to `None`; an empty line prices at 0 and a purchase of it is refused) until the editor step deletes it. | feature/B-437-remove-ability-stone |
| 2026-11-14 | B-445 (D-177, D-193, Q-445): Sell and Dismantle are vendor services. `WoRVendorServices` (`Shop/VendorServices.h`): `Offers` (Blacksmith: Sell, Dismantle of gear and crystals; Jeweler: Sell; Spiritualist: Sell, Dismantle of evolutions), `GatherRows`, `GetRefusal` (a loadout's primary, an evolution in use, dismantling in a run, selling a piece from home in a run), `GetPayText`, `GetConfirmText`, `Run`, `IsInRun`; debug `wor.Vendor.PrintServices`. The inventory's verbs are Give, Store, Take (`WoRInventoryVerbs` refuses Dismantle and Convert; the old code is kept, OBSOLETE, until PIE). Placeholder `UVendorServiceWidget` (`wor.UI.Vendor [Blacksmith|Jeweler|Spiritualist]`) until the vendor screen (B-456); the old `wor.UI.Dismantle` and the duplicates screen's Dismantle follow the hub-only rule. Spec: `WoR.Shop.VendorServices`. | feature/B-445-vendor-dismantle-sell |
| 2026-11-14 | B-456b (D-193, Q-456b): talking to a vendor opens the vendor screen (`UVendorScreenWidget`, on the root layout's menu layer: no pause, no modal bracket) on its Buy tab, for every merchant type. `OpenForMerchant` falls back to the old `UShopWindowWidget` only when the screen can't open (no root layout). The old window, its rows, `ShopWindowClass` and the modal bracket are OBSOLETE and go after the PIE pass (`PIE/Sweep.md`). The stock, the trial roll and the pricing are unchanged | feature/B-456b-vendor-buy |
| 2026-11-16 | B-527 (D-226 (1)): a stock entry may name a `UPrebuiltFindData` (B-522b): a piece with its gem or evolution. `UEconomyService` splits it into its parts (`SplitPrebuilt`) for the price (piece plus socket), the room and the buy-for-another checks, and grants it whole through `TrialLoot::GrantTo`, so it arrives socketed. The vendor row shows the piece named with its socket (`TrialLoot::GetItemName`); stock validation checks it by its piece. Q-527. Spec `WoR.Trial.PrebuiltFind`. | `feature/B-527-adapter-slots-names-shop` |
| 2026-11-18 | B-571 (D-225, trial pool stage 7): `MerchantStockRoll::RollWithPool`, `TRIAL_POOL_SHARE`, `TRIAL_POOL_SEED_SALT`, `IsSameLine`; `UTrialRunSubsystem::GetMerchantStock` rolls a trial vendor's shelf half from its own list, half from the trial's pool (`TrialVendorPool`, gathered once when the trial becomes active). The shelf follows from the run seed, the trial and the authored assets alone, so a co-op client rolls the same once it has the seed and the trial. `StockFor` is OBSOLETE in a trial. | `feature/B-571-trial-merchant` |
| 2026-11-22 | B-579 (D-253, Q-579): a potion stock row (`FMerchantStockEntry::Crystal` = Health Potion or Energy Potion) is priced by `EconomyYield::GetPotionPrisms`: half the tier F Prisms price, no essence. A potion can't be sold or dismantled (`WoRVendorServices::GetRefusal`) or merged. **No asset was changed, so no merchant stocks potions yet:** the five merchant assets in the table above each need the two rows, added in the editor. | `feature/B-579-potions` |
| 2026-11-22 | B-579 (assets): the five merchants got their two potion stock lines, at the end of each list; the table above corrected to the counts read in the editor (the Jeweler had 51, not 49). | `feature/B-579-merchant-stock` |
| 2026-11-24 | B-595e: the Combat Master stocks Quick Strike and Force Strike (after Wrath Cut; 158 to 160 lines). Both are tier F, so 25 Gold + 10 Dormant Essence (Q-595, Q-595e); each later B-595 sword skill joins the same way. | `feature/B-595e-force-strike` |
| 2026-11-24 | B-601 (Crown): the Combat Master sells only the refined skills, Quick Strike and Force Strike (160 to 2 lines). The other abilities, its crystals, its potions and the empty slot are out of its stock; no asset was deleted. Each later B-595 sword skill joins it. Its empty-slot line left `Scripts/ue/validation_baseline.txt`. | `chore/B-601-combat-master-refined-only` |
| 2026-11-24 | B-595b: Over Under joins the Combat Master's stock after Quick Strike and Force Strike (2 to 3 lines); tier F, 25 Gold + 10 Dormant Essence (Q-595b). | `feature/B-595b-sword-over-under` |
| 2026-11-24 | B-595c: Heavy Attack joins the Combat Master's stock after Quick Strike and Force Strike (2 to 3 lines; tier F, 25 Gold + 10 Dormant Essence, Q-595c). | `feature/B-595c-sword-heavy-attack` |
| 2026-11-24 | B-595d: WhirlWind joins the Combat Master's stock after Quick Strike and Force Strike (2 to 3 lines; priced by its tier, Q-595d). | `feature/B-595d-sword-whirlwind` |
| 2026-11-25 | B-595h: Rally joins the Combat Master's stock after WhirlWind (5 to 6 lines; tier F, 25 Gold + 10 Dormant Essence, Q-595h). | `feature/B-595h-rally` |
| 2026-11-25 | B-634 (Q-634): a home vendor (a saved merchant asset) stocks its slice of the current test set (`WoRTestSet::GetStock`, `Debug/Inventory/TestSetDebug.h`) when it has one; an empty slice keeps its own list; trial vendors still roll; dev builds only. `wor.Debug.TestSet` makes the played character exactly the set; `wor.Debug.PrintTestSet` lists it | `feature/B-634-test-set` |
| 2026-11-25 | B-634 (Q-634, Crown): `wor.Debug.TestSet` puts the set's weapons, adapters and evolutions at S (crystals and stones at S in the list; evolution loadout copies refreshed), learns the skills at F, puts a Damage stone in Garrick's sword and fills every open skill slot | `feature/B-634-test-set` |
| 2026-11-29 | B-639 (Q-639): the test set applies itself once per changed list: `WoRTestSet::GetFingerprint` (MD5 of every config value) is kept in the save (`FWoRSaveData::AppliedTestSet`, no version bump); `WoRTestSet::ApplyIfChanged` runs `Apply` from `AWoRHubController::OnPossess` a tick later, hub only, never in a run; `Apply` records the fingerprint before it saves | `feature/B-639-test-set-auto` |
| 2026-11-29 | B-642 (Crown, Q-634 changed): `WoRTestSet::Apply` gives every piece loose: `ReuseOrGive` reuses an owned copy only when `IsLoose` (both sockets empty), `GetLooseSocketCrystals` puts the Generic's socket crystals and stone in the pouch, `TakeOffAll` takes a Generic's worn gear off (the first entry takes the class kit weapon, D-116), no skill slot is filled (`FindSetMember` / `FillSkillSlots` OBSOLETE). `WearGenericKit` stays for TestSetSpec | `feature/B-642-loose-test-set` |
| 2026-11-30 | B-656 (D-285, Q-656): the Spiritualist's Release tab: a row per member with a bonded evolution, `EVOLUTION_RELEASE_PRICE` (200, `// TODO: tune`) in the place's currency, paid only when `WoRLoadoutScreen::ReleaseEvolution` succeeds. | `feature/B-656-bonded-evolution` |
| 2026-11-30 | B-656b (Q-656, Crown): Release is priced by the bonded evolution's tier (`WoRVendorScreen::GetReleasePrice` = `EconomyYield::GetPrismsBaseForTier`), read from the evolution bonded at pay time; `EVOLUTION_RELEASE_PRICE` removed. The vendor screen builds as many service tabs as the vendor with the most (`GetMaxServiceTabs`, was a fixed 6 that hid the Spiritualist's Release). | `fix/B-656b-release-price-by-tier` |
