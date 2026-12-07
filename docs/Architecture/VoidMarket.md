# Void Market

## Overview
The hub's lasting-upgrades service (D-288): V as a shady dealer sells upgrades that are bought **once** with **Gold** (the currency the player brings home from a run; `ECurrencyType::Prisms` in code, D-159) and kept for good. It is the "starting-gear track" and "trial skills" track of D-221 / D-224, kept apart from the Gate's starting-kit pick (Hades: Mirror and Chthonic Keys apart from the weapon pick; Dead Cells' Collector; Rogue Legacy's manor).

## Architecture
- **`UVoidMarketData`** (`Public/Hub/VoidMarketData.h`, `UPrimaryDataAsset`, `DA_VoidMarket`): `TArray<FVoidMarketUpgrade> Upgrades`. A row has `Id` (the save key, never renamed), `Name`, `Description`, `Kind`, `Cost` (Gold), `Target` (asset), `Amount`, optional `Requires` (another row bought first).
- **`EVoidUpgradeKind`**: `UnlockStarter` (Target joins the Gate's starter list), `StarterTier` (Target, or every starter weapon when empty, starts Amount tiers up), `RunPayoutPercent`, `FightGoldPercent`, `StarterItemSupply`.
- **`UVoidMarketSubsystem`** (`UGameInstanceSubsystem`, account-wide, not per-fight): `TSet<FName> Bought`. `CanBuy` / `Buy` (all or nothing, hub only, after `Requires`), `GetRefusalText`, `AddUnlocks`, `GetStarterTierBonus`, `ApplyFightGold`, `ApplyRunPayout` (under ER-09's x2.0 cap), `GetExtraItemSupply`, `Capture` / `Restore`. The asset path is `MarketData` in `DefaultGame.ini`; a missing asset reads as "no market" with one log line.
- **Save** (D-059): `FSavedVoidMarket { TArray<FName> Bought }` in `FWoRSaveData::VoidMarket`. No version bump: an older save loads none bought. An Id the asset no longer has is kept.
- **Placeholder page** `UVoidMarketWidget` (`UI/Hub/VoidMarketWidget.cpp`, C++ only, D-024): Gold at the top, a row per upgrade (cost, Bought, or the reason it can't be bought), Up / Down, Confirm asks in the Yes / No box (No lit), Back closes.

## Integration Points
- `WoRGateKit::FindStarterList` (`GateKitModel.cpp`) returns the class table's starter list with `AddUnlocks` applied (by value, `TOptional`).
- `MakeKitWeapon` / `MakeKitRing` (`PoolClassDefaults.cpp`) raise the kit piece's tier on every mint and run-start reset; `WearClassDefaultKit` adds the extra item supply.
- `UTrialRunSubsystem::RecordFightReward` raises each won fight's tally Gold; `GetRunEndPayout` applies the payout upgrades before the extract / out-of-wipes share.
- `AMerchantInteractable::Interact` opens the page for a merchant of `EMerchantType::VoidMarket` (appended; its merchant asset needs no stock). Also `wor.VoidMarket.Open`.
- Debug: `UVoidMarketDebug::GetVoidMarketString` / `PrintVoidMarket`; `wor.VoidMarket.Print`, `wor.VoidMarket.Grant <Id>`, `wor.VoidMarket.Reset`.

## Known Limitations / TODOs
- First rows (placeholder, Crown can change): `UnlockHandAxe` targets `DA_Weapon_Axe_Hand_Starter` (an E-tier copy), `UnlockStarterRing` targets `DA_Ring_Kings`, and `UnlockStarterSpells` unlocks one spell, `DA_Spell_Storm`. A row has one Target, so it can't unlock three. **Storm moved from `DA_Loadout_ClassDefaults`' starter list to this unlock**, so the unlock adds something.
- Costs are first guesses (TODO: tune). A Medium run that beats the boss brings home roughly 250-300 Gold.
- Co-op: the host's market applies to the shared tally and payout until co-op payouts split per player (D-103).
- `wor.Trial.PrintRewards` (`TrialRunSubsystem.cpp:1723`) prints the evolutions' multiplier without the market's %; the run-end payout it prints already includes it (`GetRunEndPayout`). Use `wor.VoidMarket.Print` for the market's share.
- The page is a placeholder; the CommonUI screen and V's lines come later (lore is Crown's).

## Changelog
| Date | Change | Branch |
|---|---|---|
| 2026-12-01 | Built: data asset, subsystem, save, debug, Gate / kit / tally / payout hooks, placeholder page, merchant routing (D-288). Priced in Gold after checking what the run end pays. | `feature/void-market` |
| 2026-12-01 | Editor step: `DA_VoidMarket` (8 placeholder rows), `DA_Merchant_VoidMarket`, `DA_Weapon_Axe_Hand_Starter`, and V (`Hub_V_VoidMarket`) with the market's trigger in `L_HubRealm` at (150, -850), with its cube hidden in game. Storm taken off the starter list for the spell unlock. | `slice/trial` |
| 2026-12-02 | S-32 (Q-S32): `EVoidUpgradeKind::StartingRunPrisms` and `GetStartingRunPrisms` (the bought rows' Amount). `UTrialRunSubsystem::StartRunGearAndGold` pays it right after `ClearRunGold` through `RunRewards::PayRunStartToPlayers` (run Prisms, `ECurrencyType::Gold`, to each player's wallet); the wallet carries it into the trial like any run Gold (`BankWallet`, `ApplyWalletTo`). A restored run doesn't pay again. The `DA_VoidMarket` rows (`StartPrisms1`-`3`) are an editor step. | `feature/S-32-starting-prisms` |
| 2026-12-02 | S-33f (D-293.1, Q-S33 point 12): `EVoidUpgradeKind::StartingCells` and `GetExtraStartCells` (the bought rows' Amount). The Gate reads it through `WoRGateKit::GetExtraCells` into the pick's transient `FStartKitPick::ExtraCells`, which `MakeStartKit` adds to the class budget; `wor.VoidMarket.Print` shows starting cells. The `DA_VoidMarket` rows (`StartCells1`-`3`) and costs are an editor step. | `feature/S-33f4-gate-void-cells` |
| 2026-12-01 | S-15 (editor shot at 720p: the last row ran over the key hints): the rows sit in a `UScrollBox` filling the panel's leftover height; `Refresh` scrolls the lit row into view (Forms screen pattern). | `fix/S-15-void-market-scroll` |
| 2026-12-07 | S-100 (Q-S99): `EVoidUpgradeKind::BrokenDarknessStartEP` and `GetBrokenDarknessStartEPShare` (the bought rows' Amount as a share of Max EP, capped at 1). A Broken Darkness member's first seed of a run (`UCharacterDataComponent::BeginPlay`, no carried EP, run active) starts it there instead of 0; `wor.VoidMarket.Print` shows it. The `DA_VoidMarket` row (`BDStartEP`, Amount 50, 300 Gold) is an editor step. | `feature/S-100-bd-ep-run` |
