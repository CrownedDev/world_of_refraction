# Economy System

## Overview

The Economy System is the **orchestration layer** for the dismantle / merge / purchase /
leveling economy. It sits above the per-owner wallet (`UCurrencyComponent`, see
[`CurrencySystem.md`](./CurrencySystem.md)) and the per-instance item data
(see [`TierOnInstance.md`](./TierOnInstance.md)), and drives them without coupling them
to each other.

Two pieces:
- **`UEconomyService`** (`UGameInstanceSubsystem`) — the operations: dismantle, merge,
  purchase, level-up, downgrade. Resolves an owner's inventory **and** wallet off the
  owner actor (`FindComponentByClass`) and coordinates them. Authority-gated.
- **`EconomyYield`** (stateless namespace of inline functions) — all the curves + the
  essence-type resolution. No state, no reflection; callers decide what to do with the result.

Design reference: `docs/Design/Resources_Design.md` (§3 leveling essence, §4 typed essence,
§4.5 merge, §5 prices, §5.3 leveling cost).

## Architecture

### `UEconomyService` (`UGameInstanceSubsystem`)

Reached via `GetGameInstance()->GetSubsystem<UEconomyService>()`. It owns no state — every
operation takes the `Owner` actor and resolves the components it needs:
`UInventoryComponent` (weapons/rings + the `FSpellCollection`/`FAbilityCollection`),
`UEvolutionInventoryComponent` (evolutions), `UCrystalInventoryComponent` (crystals/stones),
`UCurrencyComponent` (the wallet), and `ULoadoutComponent` (for primary-evolution resolution).

**Canonical operation shape:** authority-gate (`Owner->HasAuthority()`) → resolve components
→ guard (availability / affordability / cap / floor) → **mutate** → grant/refund. Spend-side
ops check affordability **before** spending (spend-nothing-on-shortfall); grant-side ops
**remove-then-grant** (a failed removal never grants phantom essence); the two-component spends
(leveling) refund on failure.

#### Dismantle (scrap → essence)
| Method | Identity | Yield type | Yield amount | Notes |
|---|---|---|---|---|
| `DismantleCrystal(Owner, FCrystalId Id, Count=1, bRefined=false)` | `{Type,Tier}` + pool | **typed** essence via `ResolveEssenceType(Id)` | `GetTypedEssenceYieldForTier(Id.Tier) × Removed` (§4.2 crystal curve) | remove-then-grant; sized to what actually removed |
| `DismantleWeapon(Owner, FGuid PersistentID)` | weapon `PersistentID` | **Gear** essence | `GetLevelingEssenceYieldForTier(Entry.Tier)` (§3) | reads the **instance** `Entry.Tier` (leveled) |
| `DismantleRing(Owner, FGuid PersistentID)` | ring `PersistentID` | **Gear** essence | as weapon | reads instance `Entry.Tier` |
| `DismantleEvolution(Owner, FGuid InstanceID)` | evo `InstanceID` | **HYBRID**: element-essence *type* | gear *amount* `GetLevelingEssenceYieldForTier(Entry.Tier)` | type = `Item->GetAssociatedElement()` → `ElementToEssenceType`. Also the destroy path reused by primary-removal + break. |
| `DismantleSpell(Owner, USpellData*)` | known spell | **Skill** essence | `GetLevelingEssenceYieldForTier(resolved tier)` | reads the owned instance tier via `UInventoryComponent::ResolveSpellTier` |
| `DismantleAbility(Owner, UAbilityData*)` | known ability | **Skill** essence | as spell | via `ResolveAbilityTier` |

Category routing (§3): weapons/rings/evolution → **Gear**; spells/abilities → **Skill**;
crystals/stones → **typed** (element/pillar/ability). Evolution is the one hybrid (element
*type*, gear *amount*).

#### Merge (crystals/stones up a tier — `MergeCrystals(Owner, ECrystalType, EItemTier TargetTier, bRefined)`)
Value-based (§4.5): sum same-`Type` crystals **lowest-first** until their F-unit value
(`GetCrystalValue`) meets-or-exceeds the target's value, consume that set, produce 1 of
`{Type, TargetTier}` in the same pool. Costs **Prisms** = `GetMergeCostForTier(TargetTier)`
(half the §5 buy price). Item-crystals + stones only (evolution is unrepresentable as
`FCrystalId`). Any overshoot comes back as change (`EconomyYield::GetMergeChange`: the fewest
same-`Type` crystals below the target, ER-28), added with the output in one call. Spend Prisms +
remove-first, full refund if the produce (or the change) fails. Debug: `wor.Economy.Merge <Type> <Tier>`.

#### Purchase (spend-side) — `Purchase(Owner, TArray<FMerchantStockEntry>)`

The **single spend-side entry point** for every sellable type — one atomic, all-or-nothing
CART transaction (the old per-type `PurchaseWeapon`/`PurchaseSpell` are deleted). The cart
element is `FMerchantStockEntry` (`MerchantData.h` — exactly one of `Asset`/`Crystal` + `Count`;
see [`MerchantShopSystem.md`](./MerchantShopSystem.md)).

**Flow:** authority gate → resolve components (`UCrystalInventoryComponent` /
`UEvolutionInventoryComponent` required only when the cart carries their goods) → **validation
pass** (per-entry sellability + cumulative-per-type grant capacity: weapon/ring slot costs,
spell/ability collection capacity, evolution cap, per-`FCrystalId` `CanAddCount`; spells and
abilities already owned — or duplicated within the cart — fail the whole purchase) →
**CanAfford every currency once** → **Spend once** → grant loop. Capacity + affordability are
fully pre-validated so the grant loop cannot fail on valid stock; a defensive grant failure
rolls back every prior grant (`TFunction` undo-thunks) and refunds every currency.

**Cost is built by one shared builder** — private `BuildCartCost`, public as
`PreviewCartCost(Items) → FPurchaseCost` (`{Prisms, SkillEssence, TMap<EEssenceType,int32> Typed}`,
BlueprintPure, reads no owner state). The shop UI displays `PreviewCartCost` and `Purchase`
charges from the same builder, so display and charge can never drift. Empty/unknown entries
price at 0 (Purchase itself rejects them).

**Per-type cost:**

| Type | Prisms | Essence | Count |
|---|---|---|---|
| Weapon / Ring | (base by tier + attached-item surcharge **+ bundled-skill surcharge**) × Count | — | honoured |
| Spell (any element) | base + `50 × Σ scaling-grade` surcharge | **B-333:** Skill @ tier + Elemental @ tier (Generic counts; a None spell Skill only, Q-333); no pillar | clamped 1 |
| Ability | base | Skill @ tier (abilities carry no element) | clamped 1 |
| Evolution | **2× base** (premium item class; multiplier lives in `BuildCartCost`, not the shared tier-base helper, so a future merge-cost reuse can't double it) | **B-333:** Elemental @ tier + ½ that again | clamped 1 |
| Crystal / stone | base by `Crystal.Tier` × Count | **B-333 (Q-333):** its essence @ tier × Count — gem / Quartz Elemental, stone Pillar (`EconomyYield::GetCrystalEssence`; the ability stone is removed, B-437) | honoured |

**Attached-item surcharge** (anonymous-namespace `AttachmentPrisms`, keyed on
`FAttachedItem::Kind`): crystal/stone → its tier base; evolution → **2×** the evolution's tier
base (premium attachment; null-guarded — a mis-authored empty Evolution slot prices at 0);
fusion → **1.5×** the summed half-tier bases (rounded).

**Bundled-skill surcharge** (3l — anonymous-namespace template `BundledSkillsPrisms<TSkill>`,
`Tier` read via the shared `USkillDataBase`): each non-null bundled skill prices at
**`GetPrismsBaseForTier(Tier) / 3 + 10`** (integer floor; E skill = 26), Prisms-only — bundled
skills never charge essence. Gates: weapon `PresetAbilities` **always** (baked into the weapon);
weapon/ring `DefaultSpells` only when a gem crystal is attached (`Kind == Crystal` — not
stone/evolution/fusion); weapon `DefaultAbilities` are never priced (B-437, D-175: no stone
grants abilities; before that, a weapon with any stone attached priced them). `WeaponAttack` is
never priced — weapon identity, not added value. Drives the Themed-Ring price row
(`Resources_Design.md` §5.1c): themed rings at E = 126 (1 spell) / 152 (2 spells).

- **Purchase reads the ASSET tier** (you're buying, not owned yet — no instance exists). This
  is the deliberate asset/instance split vs dismantle (which reads the leveled instance tier).
- **Quality is a C placeholder** in equipment pricing until the shop-roll generator lands
  (the §5.1b tier-half + quality-half split is not implemented yet).

#### Leveling (`LevelUp*`) + Downgrade (`Downgrade*`)
The level up/down pair across all five instance types — see [`TierOnInstance.md`](./TierOnInstance.md)
and the player-facing [`../Mechanics/Economy/Upgrading.md`](../archive/Mechanics/Economy/Upgrading.md). Both route through
two shared, type-agnostic private cores:

- **`TryLevelUpEntry(Currency, EItemTier& InOutTier, ECurrencyType LevelingEssence = GearEssence, bool bHasElement = false)`**
  — S-cap; cost `GetTierUpCostForTier(CurrentTier)` in `LevelingEssence`, plus (B-333, Q-333) half that in
  **Elemental** when `bHasElement` (evolutions; spells with an element); CanAfford BOTH → Spend BOTH →
  write `InOutTier = next tier`.
- **`TryDowngradeEntry(Currency, EItemTier& InOutTier, EItemTier FloorTier, ECurrencyType LevelingEssence = GearEssence)`**
  — floor guard (can't revert below `FloorTier` = the authored base); lower one step; refund **half**
  `GetTierUpCostForTier(downTier)` in `LevelingEssence` **only** (the ½-Elemental co-cost is **not**
  refunded).

Public wrappers resolve the mutable instance tier + pass the right essence type:
`LevelUpWeapon`/`Ring`(PersistentID), `LevelUpEvolution`(InstanceID), `LevelUpSpell`/`Ability`(asset)
→ Gear for weapons/rings/evo, **Skill** for spells/abilities. `Downgrade*` mirror them and read the
authored base (`Entry->Weapon->Tier` / `Instance->Spell->Tier` / …) as the floor.

### `EconomyYield` (stateless namespace — `EconomyYield.h`)
All inline; named PIE-tunable constants in `EconomyYield::Constants`.

| Function | Returns |
|---|---|
| `GetTypedEssenceYieldForTier(EItemTier)` | crystal **dismantle** yield (§4.2 sell row: F5…S24) |
| `GetTypedEssencePurchaseCostForTier(EItemTier)` | typed-essence **buy** cost (§4.2 buy row: F10…S48) |
| `GetLevelingEssenceYieldForTier(EItemTier)` | gear/skill **dismantle** yield (§3: F5…S145) |
| `GetTierUpCostForTier(EItemTier)` | gear/skill **level-up** cost, that tier → next (§5.3: F→E 10 … A→S 70; S→0) |
| `GetPrismsBaseForTier(EItemTier)` | Prisms base price (§5 doubling: F25…S1600) |
| `GetMergeCostForTier(EItemTier)` | merge Prisms cost = `GetPrismsBaseForTier/2` |
| `GetCrystalValue(EItemTier)` | merge F-unit value (F1 E2 D4 C8 B16 A32 **S96**) |
| `RollQuality(float NormalizedLuck = 0)` | weighted drop quality (§11 curve F26…S4, Luck-tilted around C) |
| `ResolveEssenceType(const FCrystalId&)` | gem→element, stone→pillar (via the fold) |
| `ElementToEssenceType(ESpellElement)` | element → `EEssenceType` (1:1 by name; Generic/None→Generic) |
| `SubStatToPillarEssence(ESubStat)` | sub-stat → Mind/Body/Spirit essence (StatusMultiplier is Spirit) |
| `ScalingGradeToItemTier` / `GetScalingGradeNumber(EScalingTier)` | spell scaling-grade → tier / 1..7 number |

### The wallet (`UCurrencyComponent`) — summary
The owner's currencies, behind a unified `Add`/`Spend`/`CanAfford`/`GetBalance(ECurrencyType, SubKey)`
API: **Gold** (run-volatile), **Prisms**, **Diamond**, **GearEssence**, **SkillEssence** (scalars),
and the two essence scalars `ElementalEssence` / `PillarEssence` (B-333, D-125; the 14-key typed Essence is OBSOLETE until the sweep). Server-gated, replication-aware,
`SaveGame`-tagged (no save system yet). Full detail in [`CurrencySystem.md`](./CurrencySystem.md).

## Integration Points

- **Subsystem access:** `GetGameInstance()->GetSubsystem<UEconomyService>()` (the
  `GameInstanceSubsystem` pattern, like `DamageCalculator`/`ActionExecutor`).
- **Components resolved off `Owner`:** `UCurrencyComponent`, `UInventoryComponent`,
  `UEvolutionInventoryComponent`, `UCrystalInventoryComponent`, `ULoadoutComponent`. No
  hard references — pure `FindComponentByClass`.
- **Callers today:** combat reads consume `EconomyYield`/the resolvers indirectly (tier reads);
  `LevelUp*`/`Downgrade*`/`Dismantle*`/`Merge*` are authority-gated backend ops awaiting their
  hub/NPC UI. **`Purchase`/`PreviewCartCost` ARE wired:** `UShopWindowWidget` prices its cart and
  rows with `PreviewCartCost` and Confirm calls `Purchase` (see
  [`MerchantShopSystem.md`](./MerchantShopSystem.md)). The combat-end break sweep
  (`ACombatOrchestrator::ApplyBetweenCombatCrystalDestruction`) calls `DismantleEvolution` and grants
  crystal/fusion break essence directly via `UCurrencyComponent::AddEssenceType`.
- **`EconomyYield`** is included wherever a yield/cost/essence-type is needed (combat tier-gap,
  wear, the service).

## How to test

- **Wallet inspection:** `UCurrencyComponent::PrintWallet()` (CallInEditor button) →
  `FCurrencyComponentDebug::GetWalletString` one-line dump. Watch balances move across an op.
- **PIE path:** purchases run end-to-end in the hub (merchant cube → shop window → Confirm);
  the other ops still need a test harness / direct `UFUNCTION` call. Print Wallet to confirm
  the spend/grant + the instance-tier change. `UShopWindowWidget::GetShopString()` snapshots
  cart totals + affordability without clicking through the UI.
- **Dismantle/level parity:** at base tier the dismantle yield = asset-tier yield; after a
  `LevelUp*`, dismantle yields the leveled tier's value — confirms instance-tier reads.

## Known Limitations / TODOs

- **No reward/faucet sources.** Nothing awards currency in C++ yet (post-defeat reward hook is
  greenfield — `Resources_Design.md` BUILD-STATE NOTE). Faucets (`AddGearEssence`/`AddSkillEssence`)
  are public + ready but uncalled outside dismantle/break.
- **No save system.** `SaveGame` tags are latent (session-only).
- **No Pool layer.** Leveling/learning writes the **run-scoped** inventory; persistence across runs
  awaits the Pool arc (`Resources_Design.md`; see the EconomySystem discovery survey). The repointing
  pass (run → pool writes) is the bulk of that arc.
- **Account-vs-character currency routing** (Prisms/Diamond) not wired — all per-character today.
- **⚠️ Stale doc-comments in `EconomyService.h`:** the `DismantleWeapon`/`Ring`/`Spell`/`Ability`
  header comments still say *"Yield is from the item's ASSET tier (leveled-tier deferred)"* — but the
  code was repointed to the **instance** tier (weapon/ring in the dismantle-repoint commit, spell/ability
  in cluster iv). The behaviour is correct (instance tier); only the comments are stale. **TODO: refresh
  those comments.**

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-12-06 | S-71 (S-69 PIE check 6): `LevelUpOwnedGear` raises a member's own home piece in its pool record when it is not in the run inventory (`OwnedGearOps::FindInPool` / `UpdateInPool`, owner checked with `GetGearOwner`); `VendorScreenUpgrade::OwnedTier` reads that record too. `UPoolSubsystem::HoldHomeItems` tops a starting-item pick up from home storage, never from another member's run hold (D-297.1) | `fix/S-71-editor-pie-batch` |
| 2026-06-24 | Initial system doc — `UEconomyService` (dismantle/merge/purchase/level/downgrade) + `EconomyYield` curves, post-completion of the currency→tier-instance→evolution→spell-instance→level/downgrade arc. | feature/currency-component |
| 2026-07-11 | **Purchase unified into one atomic cart op.** `PurchaseWeapon`/`PurchaseSpell` deleted; `Purchase(Owner, TArray<FMerchantStockEntry>)` handles every sellable type with up-front capacity + affordability validation, rollback-thunk grant loop, and the shared `BuildCartCost` builder exposed as `PreviewCartCost → FPurchaseCost` (one cost source for UI display and charge). | feature/hub-merchants |
| 2026-07-11 | **Cost-table reprices:** Generic-element spells price like abilities (Prisms base + SkillEssence @ tier — no scaling surcharge, no typed essence); crystals/stones are **Prisms-only** (no typed-essence charge — essence stays dismantle-side); evolutions cost **2× Prisms base** (premium item class); weapons/rings gain the **attached-item surcharge** (crystal/stone = tier base, evolution = 2× its tier base, fusion = 1.5× summed half bases). | feature/hub-merchants |
| 2026-07-11 | **Bundled-skill pricing (3l):** equipment prices its bundled skills at `tier base / 3 + 10` each (floored, Prisms-only) via `BundledSkillsPrisms<TSkill>` — weapon `PresetAbilities` always; `DefaultSpells` gem-gated (`Kind == Crystal`); `DefaultAbilities` gated on `HasAbilityStoneAttachment` (stone, or fusion with an AbilityStone half); `WeaponAttack` excluded. PIE-verified: themed rings 126/152 P, 2-ability Blacksmith weapons 102 P, crystal/template rings unchanged. | feature/hub-merchants |
| 2026-10-26 | B-025 — every mutating `UEconomyService` entry point starts with two shared helpers in `EconomyService.cpp`: `EconomyHasAuthority(Owner, Op)` (null + authority gate, logs 'no authority') and the variadic `EconomyFindComponents(Owner, Op, Out...)` (finds the required components, logs the missing ones by class name). Entry-point guards (count, null skill, empty cart) stay in front. 20 hand-copied preambles removed; no behaviour change. Spec `WoR.Economy.Preamble`. | refactor/B-025-economy-preamble |
| 2026-10-26 | B-177 (ER-28) — `MergeCrystals` gives back its overshoot as the fewest same-Type crystals below the target (`EconomyYield::GetMergeChange`, greedy highest-first), added atomically with the output; change that does not fit refunds the whole merge (Q-177). New debug command `wor.Economy.Merge <Type> <Tier>`. Spec `WoR.Economy.CrystalMerge`. | feature/B-177-merge-overshoot |
| 2026-10-27 | B-084 (D-016, ER-32/33): `DismantleWeapon` / `DismantleRing` refuse during combat and first take the instance out of every saved loadout (`UInventoryComponent::RemoveFromSavedLoadouts` / `StripFromLoadout`; `OnLoadoutChanged` fires when the active loadout changed). `UEconomyService::GetDismantleWarning` builds the confirm text (loadouts, upgrades lost, can't fight when gearless). `UInventoryComponent::LoadoutHasGear`; `CanEnterCombat` counts a Resonator's active ring. Placeholder screen `UDismantleWidget` (`wor.UI.Dismantle`). Spec `WoR.Economy.DismantleEquipped`. TODO (B-085/B-090): dismantle does not remove the item from the account pool, so a pool draw can bring it back. | feature/B-084-dismantle-equipped |
| 2026-10-27 | B-137: `WoR.Economy.RoundTrip` pins today's numbers: 3 F gems plus a bare F weapon cost 100 Prisms; F to E costs 10 Gear plus 5 Reality and reverting refunds 5 Gear only; an E-levelled weapon dismantles for 15 Gear; 3 F Garnets for 15 Fire essence. Refusals spend nothing. | chore/B-137-economy-spec |
| 2026-11-02 | B-252 (A12, first cluster, Q-252): `UInventoryComponent::FindOwnedWeapon` / `FindOwnedRing` by `PersistentID`; the `EconomyService` preamble refuses every economy action while a fight is on. The remaining weapon / ring pairs are B-252b. | refactor/B-252-economy-pairs |
| 2026-11-02 | B-290: spec `WoR.Economy.Numbers` pins the world-stat vendor 50 / +25 and the refusal at the pillar cap of 7 (ER-24), merge Prisms E 25 .. S 800 (ER-29), spell essence by tier and the per-grade surcharge (ER-23), and seeded drop-quality weights with the Luck tilt (ER-38). No code change. | chore/B-290-economy-numbers-spec |
| 2026-11-02 | B-296 (D-105, ER-23): a Generic spell is priced like an elemental one; its essence is Quartz essence (`EEssenceType::Generic`), no Skill essence. `WoR.Economy.GenericSpellPrice`. | `fix/B-296-generic-spell-quartz-price` |
| 2026-11-03 | B-252b (A12 rest): `UEconomyService` dismantle / level up / revert of a weapon or ring share one private member template each (`DismantleOwnedGear` / `LevelUpOwnedGear` / `DowngradeOwnedGear<TEntry>`, `OwnedGearOps` traits); the six public verbs forward with their own names. `MemoryUnlock`'s owned-tier read and the party screen's run-gear names use `FindOwnedWeapon` / `FindOwnedRing` / `FindWeaponInPool` / `FindRingInPool`. Same results. | refactor/B-252b-owned-gear-verbs |
| 2026-11-03 | B-319 (D-115, Q-319): `UEconomyService::ResolveDuplicate(Owner, WeakerID, bConvertToGold)` converts the weaker copy of an owned weapon or adapter to Gold (`GetDuplicateGoldForTier` = half the Prisms buy price) or dismantles it; its loadout slots move to the kept copy first (`UInventoryComponent::MoveLoadoutSlots`, D-116). `FindDuplicateGear` / `FDuplicateGearPair` / `OnDuplicateGearReceived` (from `AddGearEntry`). Purchase undo removes by instance, not last index. Placeholder UI `wor.UI.Duplicates` (`UDuplicateGearWidget`). Q-319b (per character vs party armoury) open for Crown. | feature/B-319-duplicate-choice |
| 2026-11-03 | B-333 (D-125, Q-333): seven balances. `FPurchaseCost` gains `ElementalEssence` / `PillarEssence` (+ `Get` / `AddEssence`; `Typed` OBSOLETE, empty); `PurchaseCostBalances::CHARGED` drives Purchase's afford / spend / refund. Spells cost Skill + Elemental at tier (no pillar per grade); crystals add their essence (`EconomyYield::GetCrystalEssence`); evolutions Elemental ×1.5; dismantles pay Elemental / Pillar / Skill; the upgrade co-cost is ½ Elemental on items with an element only. Typed-essence mappers OBSOLETE. Specs: `WoR.Economy.SevenBalances`; RoundTrip / Numbers / GenericSpellPrice updated. | feature/B-333-seven-balances (UNBUILT) |
| 2026-11-03 | B-316 (D-111 buy-for, D-117, Q-316): `UEconomyService::PurchaseFor(Payer, ForKey, Items)`: the payer's wallet buys; new weapons / adapters become ForKey's through `WoRGive::TryGiveGear` (duplicate choice, D-115), bought crystals / stones move to ForKey's pouch as far as they fit; ForKey none or the payer = `Purchase`; refused before paying for a non-member, a spell / ability / evolution (B-316b) or gear for a run-only recruit. `UShopWindowWidget::HandleBuyForClicked` (optional `BuyForButton` / `BuyForText`, `wor.Shop.BuyFor`) picks the receiver; Confirm calls `PurchaseFor`. Spec `WoR.Economy.BuyFor`. Written in a cloud session; built and tested on the desktop 2026-11-04 (the spec's payer also holds Elemental essence, B-333). | feature/B-316-give-request-buyfor |
| 2026-11-04 | B-366d (Q-366 extended): `MergeCrystals` checks, spends and refunds its money cost (`GetMergeCostForTier`) in `UEconomyService::GetPlaceCurrency` (hub `Prisms` at home, run `Gold` in a run); logs name it. Spec `WoR.Economy.CrystalMerge`. | feature/B-366d-merge-place-currency |
| 2026-11-04 | B-366e (Q-366 extended): `GearRepair::RepairParty` spends `UEconomyService::GetPlaceCurrency` (was always `ECurrencyType::Gold`); `wor.Party.RepairQuote` and the party screen's repair label name it. ER-37. | fix/B-366e-repair-place-currency |
| 2026-11-08 | B-073 (D-006, D-048, D-094, D-159, Q-073): `Trial/RunRewards` (win run Prisms, fight / chest tally, the run-end scale by difficulty, boss bonus and multiplier; pays every player); `UTrialRunSubsystem::RunTally` / `RecordFightReward` / `RecordChestReward` / `GetRunEndPayout`, paid in `ExitTrial`; save v23 `FSavedRun::Tally*`; `wor.Trial.PrintRewards`; `RunRewardsSpec`. | `feature/B-073-run-rewards-cloud` (in dev) |
| 2026-11-08 | B-187 part 1 (Q-187): `Trial/TrialRestSpot` (`ATrialRestSpot`, `WoRRestSpot::Rest` / `LeaveRun`), `UTrialRunSubsystem::LeaveRunEarly` (`RunRewards::LEAVE_EARLY_SHARE` 0.5), placeholder `URestSpotWidget`, `wor.Trial.Rest`, `RestSpotSpec`. Mini-boss rest spots / revival: B-187b. | `feature/B-187-rest-spot-cloud` (in dev) |
| 2026-11-08 | B-187b part 1 (Q-187b): a beaten mini-boss leaves a rest spot (`UTrialRunSubsystem::MarkEncounterBeaten`, `ATrialRestSpot::SpawnForMiniBoss`); its menu revives it (`WoRRestSpot::ReviveMiniBoss`, 3 per run, free); the revived team gets one tier step per revival for HP (`TrialGate::ApplyEnemyRankHealth` TierSteps) and level drops (`StepTier`). Saving, the party's place and co-op: B-187c. | feature/B-187b-mini-boss-rest-spots-cloud (in dev) |
| 2026-11-08 | B-363 (D-156, Q-156): `UTrialRunSubsystem::IsAtRestSpot` (set by resting, cleared by a fight); `WoRLevelDrops::TryPlaceLevel` only at a rest spot; `GetPointPrice` / `TryBuyPoint` (run Prisms, ER-24's ladder per character); the level screen's Purchase point, the rest menu's Level up; `BuyWorldStat` OBSOLETE. | `feature/B-363-levelling-at-rest-spots-cloud` (in dev) |
| 2026-11-08 | B-187c: after a revive the local player comes back where it rested (`UTrialRunSubsystem::NoteRestStand` / `SetPendingReturnStand`, `ATrialGameMode::RestartPlayer`); the mini-boss marks and revivals are saved in `FSavedRun` (save v24, `RestoreMiniBossRevivals`). Co-op: B-187d. | feature/B-187c-revive-return-and-save-cloud (in dev) |
| 2026-11-08 | B-187d: a client's rest press reaches the host (`HubInteract`, `ServerInteractFeature`) and opens its own menu (`AWoRPlayerState::Client_OpenRestMenu`); after a revive every player returns beside the stand (`ATrialGameMode::RestartPlayer`, `TrialReturn::GetReturnStand`). B-235c merged in (merge-resolved without a compiler). | `feature/B-187d-co-op-rest-cloud` (in dev) |
| 2026-11-08 | B-187e: a client's rest menu shows the host's revive answer and asks it to revive (`ServerReviveMiniBoss`); a client's Leave leaves the session only. | `feature/B-187e-client-rest-menu-cloud` (in dev) |
| 2026-11-08 | B-187e (Q-187e changed by Crown): reviving a mini-boss is a unanimous vote of every player outside battle (`Trial/ReviveVote.h` rules; `AWoRGameState` runs a replicated `FReviveVote` with a timeout; `AWoRPlayerState::ServerReviveMiniBoss` / `ServerCastReviveVote`; rest-menu vote buttons and `wor.Trial.Vote` placeholder; `wor.Trial.ReviveVote` debug). Solo revives at once. B-187d (Q-187d changed): only the presser's characters rest (`WoRRestSpot::RestsMember`). | `feature/B-187e-client-rest-menu-cloud` |
| 2026-11-23 | B-589 (Q-450 = B, D-187): the revive row and vote lines name the opponent. `ATrialRestSpot::SpawnForMiniBoss` takes the opponent's name (`UEncounterComponent`: its team's first, the mini-boss form) and keeps it (`GetOpponentName`); `WoRRestSpot::GetReviveOpponentName` (the last used spot's, else "opponent") and `MakeReviveRowText` ("Revive the Ash Warden (1 of 3)"); `ReviveVote::MakeLine(ELine, Opponent, Starter)` builds every vote message (old keys kept); `Client_OpenRestMenu` / `URestSpotWidget::SetHostRevive` carry the name to a client; `GetReviveRowText`. Spec `WoR.Trial.MiniBossRevive` (2 new) | `feature/B-589-revive-name` |
| 2026-11-12 | B-096 (Q-096): payout passives. `UEvolutionItemData::RunPayoutBonusPercent`; `RunRewards::SumPayoutBonusPercent` (worn, not broken) and `PayoutMultiplierForBonus` (adds up, `MAX_PAYOUT_MULTIPLIER` 2.0); `UTrialRunSubsystem::RefreshPayoutMultiplier` from `ACombatOrchestrator::FinishCombat` (win or loss) feeds B-073's multiplier. Spec `WoR.Trial.RunPayoutPassives`. Limitation: the multiplier is not saved (a resumed run reads x1.0 until its next fight). | `feature/B-096-payout-passives` (built 2026-11-12) |
| 2026-11-14 | B-432: buying for another member skips the payer's weapon / ring room (`PurchaseImpl` pre-check, and `UInventoryComponent::bPassingGearThrough` in `CanAddWeapon` / `CanAddRing` while `PurchaseFor` passes the gear through); the receiver's room is still checked first. Written by the cloud; built and tested on the desktop 2026-11-14, merged into dev. | fix/B-432-buy-for-capacity |
| 2026-11-14 | B-437 (D-175): no ability stone. `GetCrystalEssence` and the obsolete `ResolveEssenceType` lose its line (a stone pays Pillar); `HasAbilityStoneAttachment` is deleted, so a weapon's `DefaultAbilities` are never priced (a weapon with a stone attached used to price them). Spec: `WoR.Currency.SevenBalances` (a stone pays Pillar, no Skill). | feature/B-437-remove-ability-stone |
| 2026-11-14 | B-445 (D-177, D-193, Q-445): vendors buy. `GetSellPriceForTier` (the duplicate's convert price: half the tier's buy price), `SellGear` and `SellCrystal` pay it in `GetPlaceCurrency`; `ConvertOwnedGearToGold` takes the caller's verb for its log. Who offers Sell and Dismantle is `WoRVendorServices` (`Shop/VendorServices.h`, see `MerchantShopSystem.md`). Spec: `WoR.Shop.VendorServices`. | feature/B-445-vendor-dismantle-sell |
| 2026-11-14 | B-456b: a purchase says why it is refused. `GetPurchaseRefusal(Payer, ForKey, Items)` runs `PurchaseFor`'s own checks without spending, granting or logging and returns the reason for the player (already known, already in the cart, no room, not enough of a currency, only the host can buy); `GetAffordRefusal(Owner, Cost)` is the wallet check the purchase and the shop screen share. Every refusal in `PurchaseForImpl` / `PurchaseImpl` goes through `WOR_REFUSE_PURCHASE` (a tried purchase logs as before). No rule or price changed. Spec: `WoR.Economy.BuyFor` (one new case) | feature/B-456b-vendor-buy |
| 2026-11-14 | B-456d: `UEconomyService::GetMergeRefusal(Owner, Type, TargetTier, OutPlan)` plans a crystal merge without doing it (`FCrystalMergePlan`: uses per tier, change, price, currency) and says why it would be refused (not mergeable, not here, not the host, not enough of the kind, not enough money, no room for the output). `MergeCrystals` takes its checks and its lowest-first selection from it; the change-doesn't-fit refund is unchanged. The vendor screen's Merge tab greys its rows with it. No price or rule changed. | feature/B-456d-spiritualist-services |
| 2026-11-14 | B-448 (D-186): extract only at a rest spot a beaten boss left: `WoRRestSpot::CanExtractHere` (the run's last rest spot is a beaten mini-boss's); `LeaveRun` refuses elsewhere; the rest menu's row reads Extract and hides in the wild; the game menu's lines updated. The payout stays `LEAVE_EARLY_SHARE`. Spec `WoR.Trial.ExtractRestSpot`. | `fix/B-448-extract-at-boss-rest-cloud` (UNBUILT) |
| 2026-11-14 | B-449 (D-186, Q-449): V, the trial NPC who extracts the party. `ATrialNPC` (`Trial/TrialNPC.h`, an `ATrialMapFeature`: `DisplayName` "V" and `bExtractsParty` by default; prompt "Talk · V"); `WoRTrialNPC::GetExtractRefusal` / `Extract` (through `UTrialRunSubsystem::LeaveRunEarly`, so the payout is `RunRewards::LEAVE_EARLY_SHARE` with no boss bonus and no charge; not tied to `WoRRestSpot::CanExtractHere`); placeholder panel `UTrialNPCWidget` (`UI/Trial/`; Extract asks with the rest spot's confirm text). Host only for now. Debug: `wor.Trial.PrintNPCs` (`GetTrialNPCsString`), `wor.Trial.SpawnV`. Spec `WoR.Trial.NPC`. Placing V in the trial maps is an editor step | `feature/B-449-v-extracts-the-party` |
| 2026-11-14 | B-447 (D-183, Q-447): pillar points are bought from a trial NPC. `WoRTrialNPC::PickSellerIndex(RunSeed, Count)` / `FindPointSeller(World)` (the placed `ATrialNPC`s in id order, one picked from the run's seed: no stored state, so it holds for the run and a reloaded level, and changes between runs; V is one of them) / `TryBuyPointAt` (only the seller; host only; then `WoRLevelDrops::TryBuyPoint`, which no longer checks `IsAtRestSpot`). `UTrialNPCWidget`: the seller's rows (member, Next member, "Buy a point (price)", a status line); another NPC says it has nothing to offer. `ULevelDropWidget`: the Buy button is gone (it only places). `ATrialNPC::SetIdentity`; `wor.Trial.SpawnNPC <name>`; `wor.Trial.PrintNPCs` names the seller. Specs `WoR.Trial.NPC`, `WoR.Trial.LevelDrops`. Placing the NPCs is an editor step | `feature/B-447-pillar-points-from-trial-npc` |
| 2026-11-14 | B-502 (D-214, Q-502): rest points are the services. `ERestService` on `ATrialRestSpot` (`Service`, `ServiceMerchant`; a mini-boss's spot always has none); the prompt names it (`WoRGameNames::GetRestServiceName`: Anvil, Ritual tree, Crystal pedestal, Shrine, V). `WoRRestSpot::FindRestingSpot` (the last rest spot while the host still rests and stands there) gates every service. Shrine: `PickShrineIndex` / `FindAwakeShrine` (the placed shrines in id order, one picked from the run's seed, B-447's roll) / `SellsPointsHere` / `TryBuyPointHere`; `ULevelDropWidget` has Buy again, only there. V: `CanExtractHere` is also true while resting at an Extract rest point. Anvil, ritual tree and crystal pedestal (`ERestService::Blacksmith`, `Spiritualist`, `Jeweler`; `WoRRestSpot::GetServiceVendor`): `URestSpotWidget`'s vendor row opens the shop (`UMerchantShopSubsystem::OpenForMerchant`, else the vendor screen). The seller left `ATrialNPC` / `UTrialNPCWidget` (`PickSellerIndex`, `FindPointSeller`, `TryBuyPointAt`, `wor.Trial.SpawnNPC` removed); the NPC and V's Extract stay, OBSOLETE until the maps are re-placed and PIE. `wor.Trial.PrintRestSpots`, `wor.Trial.SetRestService`. Spec `WoR.Trial.RestService`. Setting the services on the maps is an editor step | `feature/B-502-rest-points-are-services` |
| 2026-11-14 | B-451 (D-189, Q-451 reading A): what each ending pays. `RunRewards::WIPED_OUT_SHARE` 0.25; `UTrialRunSubsystem::IsRunWipedOut` (from the saved wipe counts); `GetRunEndPayout` pays a quarter with no boss bonus out of wipes; `ExitTrial` takes back the run's finds and calls `UPoolSubsystem::EndRunLayer(false)` (no run-only tier remembered) for a run out of wipes or quit. Spec `WoR.Trial.RunEndings`. | `feature/B-451-ending-payouts-cloud` (UNBUILT) |
| 2026-11-16 | B-518 (D-224): the bundled-skill price term went. `BuildCartCost` prices a weapon or ring at its tier base plus its attachment; `BundledSkillsPrisms` and its `PresetAbilities` / `DefaultSpells` reads are deleted. The vendor and shop rows list no gear skills. | feature/B-518-no-builtin-skills |
| 2026-11-16 | B-530 (D-223): the duplicate rule (D-115) covers weapons only. Every ring is an adapter, its own piece by its socket, so `AddGearEntry`, the pool mirror and `FindDuplicateGear` raise no notice or pair for rings (the Generic start's five spare `DA_Ring_Adapter`). | `fix/B-530-hub-adapter-pick` |
| 2026-11-30 | S-1 (D-189, first-playable slice): a Boss-rank win ends the run. `ABattleGameMode::ReturnToTrial` sends the party to the hub (`ExitTrialNextTick`) when the fight just won was the boss, as after the last wipe, so `GetRunEndPayout` pays in full with the boss bonus. Spec `WoR.Trial.RunEndings`. | `feature/S-1-gate-trial` |
| 2026-12-01 | S-16 (D-289): runs start at 1 / 1 / 1 (`RunStartRules`, `SeedWorldStats`). New hub **portal shop** (`WoRPortalShop`, `UPortalShopWidget`, `EMerchantType::PortalShop`, `wor.PortalShop.Open / Print`): 1 general point per hero and starter-list gear for Gold, for the next run only (`UTrialRunSubsystem::PortalBuys`, saved in `FSavedPool::PortalBuys`, gear given run-only at the run start, cleared at its end). Rest spots: `WoRLevelDrops::GetPointPriceAfter` is the one rising price; found spots charge 2x, a beaten mini-boss's spot and the starting rest area (`bRunStartSpot`) give a free point each on the first rest, the starting area sells 1 more at 1x; the awake shrine is OBSOLETE. | `feature/S-16-run-points` |
| 2026-12-01 | S-38: `RunRewards::ScalePayout` floors Dormant Essence once on its total (Skill floored, Gear takes the rest), so leaving early on 7 + 7 pays 7, not 3 + 3 = 6. Spec in `RunRewardsSpec` | fix/S-38-run-bugs |
| 2026-12-01 | S-46 (D-297.2, .5): in a run only the Gate's starting items travel; `UPoolSubsystem::HoldHomeItems` moves the rest of each pouch to home storage at the trial start (`RunHomeHold`, saved as `FSavedRun::RunHomeHold`, shown by the pool's state string) and `ReturnHomeHold` puts it back at every run end (`EndRunLayer`). `CloseRun` takes the finds back on a quit only: a wipe now keeps them (ER-15b). | `feature/S-46-start-items-from-inventory` |
| 2026-12-02 | S-35 (D-293.7, Q-S35): `EInventoryVerb::ConvertToEssence` turns a run's dropped copy (run-only, not class kit, the member owns another of it) into Dormant Essence through `DismantleWeapon` / `DismantleRing`; `WoRInventoryVerbs::GetConvertEssence` gives the amount. The duplicate prompt no longer queues. | `feature/S-35-drops-to-inventory` |
| 2026-12-06 | S-73 (Q-S73): `HoldHomeItems` records what it brings from home storage (`RunStoragePull`, saved as `FSavedHomeHold::FromStorage`); `ReturnHomeHold` sends the unused back to storage first; `GetFreeStoredCrystals` / `GetRunHeldCount` keep a pouch's held items out of the storage lists | `fix/S-73-editor-side-notes` |
| 2026-12-06 | S-77: `GetFreeStoredStones` (with `GetFreeStoredCrystals`, one `LessRunHeld` helper) keeps a pouch's held stones and potions out of the run's storage lists too (Storage screen, inventory storage rows) | `fix/S-77-storage-stones` |
| 2026-12-06 | S-33i (Q-S33i, Q-S69 point 1): `UEconomyService::LevelUpApparel` raises an owned apparel piece one tier for Gear Essence; owner checked on the pool record; the gear Upgrade page lists the member's apparel (`VendorScreenUpgrade::GatherUpgradeRows`) | `feature/S-33i-starting-apparel` |
| 2026-12-06 | S-81: `UTrialRunSubsystem::EnterEncounter` sets the pending return stand to the leader's transform (a won fight goes on where it began, D-002); `WoRDefeat::ApplyWipe` replaces it with the rest stand, or clears it for the trial's start (D-155); `FinishRun` clears it. Pause's run summary adds `GoldEarned` (`GetRunEndPayoutIf(false).HubGold`) and labels the wallet line Prisms; Void Market and vendor detail rows keep the price beside a refusal; `wor.Trial.Print` prints features and items found apart. Specs `WoR.Trial.Defeat`, `WoR.Hub.VoidMarket` | fix/S-81-run-economy |
