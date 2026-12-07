# Save system (persistence keystone)

## Overview

One save slot per local player (`WoR_Main`) keeps what lives between play sessions: the party, the player's banked currencies and the shared pool's owned items. It is built the standard Unreal way (a `ULocalPlayerSaveGame` subclass with a version stamp), with explicit save structs rather than `SaveGame` property tags (D-059). Until the first public build, a save below the minimum version is wiped with a warning (D-060). **One save version while in dev (D-138):** `MIN_SUPPORTED` equals `LATEST`, every format change bumps both, and no old-shape reader or migration is kept; no class property carries a `SaveGame` tag (B-348).

## Architecture

- `Save/WoRSaveTypes.h`: the save structs, plain data with no pointers.
  - `FSavedAssetRef`: an asset as `FPrimaryAssetId` plus its path. `Resolve` tries the id through the Asset Manager first (it survives an asset move), then the path.
  - `FSavedParty` / `FSavedPartyMember`: character, pawn class, formation cell, Player/AI control, carried HP/EP; during a run also crystal wear and absorption (B-208).
  - `FSavedWallet` / `FSavedBalance`: every banked currency (Prisms, Diamond, Gear/Skill Essence, the 14 typed essences). Gold is never banked.
  - `FSavedPool` / `FSavedOwnedItem` / `FSavedCrystalStack`: the pool's weapons, rings, evolutions, spells, abilities (asset, instance id, tier, quality; evolution durability) and crystal stacks.
  - `FWoRSaveData`: all three.
- `Save/WoRSaveGame.h` (`UWoRSaveGame`): holds `FWoRSaveData`. `WoRSaveVersion::LATEST` / `MIN_SUPPORTED`; `HandlePostLoad` wipes an old save (`WasWiped`).
- `Save/SaveSubsystem.h` (`USaveSubsystem`, GameInstance subsystem):
  - **Load:** when the first local player is added (PIE and standalone both add it before the first level's BeginPlay), so the saved party exists before anything calls `EnsureLocalParty`.
  - **Save points:** async at a trial's exit and a fight's exit (`UTrialRunSubsystem`); sync when the local player is removed at shutdown (before any subsystem deinitialises).
  - **Wallet carry:** `AWoRPlayerState` banks the local wallet at EndPlay and takes it back at BeginPlay, so banked balances also survive every OpenLevel.
  - Pure `Capture*` / `Restore*` / `ApplyWallet` functions, used by the flow and the spec.
- `UPartySessionSubsystem::RestoreLocalParty`: rebuilds the local party with no leader; the first `CreateSoloParty` / `EnsureLocalParty` rebinds it.
- `UPoolSubsystem::MarkPopulated`: a restored pool counts as populated, so the authored seed can't add a second copy.
- `Config/DefaultGame.ini`: the saved data-asset types are registered with the Asset Manager (scan `/Game`); the Map scan points at `/Game/Level`.

## Integration points

- Reads and writes `UPartySessionSubsystem`, `UPoolSubsystem` and the local `AWoRPlayerState` wallet.
- Called by `UTrialRunSubsystem` (save points) and `AWoRPlayerState` (wallet carry).

## Debug

- `wor.Save.Print`: what the slot holds (party, wallet, pool counts) and whether it is on disk.
- `wor.Save.Now`: capture and write now.
- `wor.Save.Delete`: delete the slot and stop automatic saves for the session, so the next start is fresh.
- `wor.Wallet.Add <currency> <amount>`: a test grant to the player's wallet.
- `USaveDebug::GetSaveString`. Spec: `WoR.Save`.

## Known limitations / TODOs

- **Gear:** the party's armoury lives in the pool since B-091 and is saved whole since B-124 (`FSavedGearDetail`: attached crystal, evolution or fusion with its wear, spell slots, rolls). Only what was pushed to the pool is saved, so a crystal's wear keeps its last pushed value. The party's carried items and storage are saved since B-203.
- **Run save (B-208, Q-208):** `FSavedRun` holds the trial, seed, variation, difficulty, beaten encounters, found features, run memories and run Gold. **B-408a (D-172, Q-408): a run in the player's own save is never resumed:** the game closed mid-run, so `USaveSubsystem::SettleClosedRun` restores it and `UTrialRunSubsystem::SettleRunAsQuit` ends it as a quit (home pieces back, found items taken back, nothing paid, run recruits leave), with no hub reload when already in the hub; a run that can't be restored has its saved store layer put back and ended the same way. Only a handed-over copy (co-op, B-234b) resumes, from the hub, at the trial's start. `wor.Save.ResumeRun` is gone. The journal is not saved. If the start map is ever a menu instead of the hub, resuming needs revisiting.
- Gold is never banked. Since B-178 it rides `USaveSubsystem::CarriedGold` in memory across level changes, and `ClearRunGold` zeroes it when a run starts and ends.
- One slot, shared by every PIE instance and the standalone game. No split screen.
- The backlog row named the print command `wor.PrintSave`; it is `wor.Save.Print`, next to `wor.Save.Now` / `Delete`.

## Changelog

| Date | Change | Branch |
|---|---|---|
| 2026-10-27 | Created (B-090): `UWoRSaveGame`, `USaveSubsystem`, save points, wallet carry, Asset Manager types, `WoR.Save`. | feature/B-090-save-keystone |
| 2026-10-27 | B-178: the run's Gold carries across OpenLevel (`CarriedGold`, not written to the slot); `ClearRunGold` at trial entry and hub return. Case added to `WoR.Save`. | feature/B-178-run-repair |
| 2026-10-27 | B-208: the trial run is saved (`FSavedRun`, `FSavedCarriedGear`, version 2) and resumed from the hub; `wor.Save.Print` shows it; spec `WoR.Save.Run`. | feature/B-208-save-trial-run |
| 2026-10-27 | B-124 (D-059 = B): `FSavedOwnedItem::Gear` (`FSavedGearDetail`) saves a weapon's or ring's attachment (evolution item as a ref), spell slots (an empty slot as an unset ref), stat and resistance rolls and roll pools; save version 3 (older saves load with the asset defaults). The entries' partial `SaveGame` tags are gone. `wor.Save.Print` lists each item's detail. Spec `WoR.Save.GearDetail`. | fix/B-124-save-gear-detail |
| 2026-11-03 | B-308 (D-110 step 8, Q-308): save v5. `FSavedPool::Gear` holds owned weapons and adapters in one list (kind from the asset); `CapturePool` writes only it; `RestorePool` also reads the v3 / v4 `Weapons` / `Rings` lists (no wipe). `wor.Save.Print` prints the gear list. Spec case in `WoR.Save.GearDetail`. | refactor/B-308-gear-save-v5 |
| 2026-11-03 | B-311 (D-111): save v6. `FSavedPool::CustomLoadouts` (per character key, explicit `FSavedCustomLoadout`: pieces by owned GUID + asset ref, abilities / spells / Broken Darkness pools by asset ref; an adapter's spells ride on its gear detail). `CaptureInto` pushes every live inventory's custom loadouts to the pool first. Older saves load with none. | feature/B-311-custom-loadouts-saved |
| 2026-11-03 | B-321 (D-117): save v7. `FSavedPool::Owners` (`FSavedWearer` list: GearID -> character) keeps who owns each piece; an older save has none and each piece goes to its wearer, else the party leader, at the next draw |
| 2026-11-03 | B-279b: save v8. `FSavedForms::WornForm` (form asset name) and `BaseForm` (Manny / Quinn byte); older saves load with no skin and Manny; a saved skin that's unknown or locked loads as none |
| 2026-11-03 | B-322 (D-117): save v9 (v8 went to B-279b). `FSavedPool::Pouches` (`FSavedPouch`: character, stacks, slot count) keeps each character's pouch; `CarriedItems` / `ItemSlotCount` (v7, the party pouch) are read on load into the pool's legacy pouch, given to the party leader at the next draw, and written again only while no member has drawn it (so a save between load and draw loses nothing); bought slots alone also count. Built on the desktop. | feature/B-322-per-character-pouch |
| 2026-11-03 | B-279c: save v10. `FSavedForms::CurrentOutfit` (six soft paths, one per `EOutfitSlot`) keeps the player's current outfit; restored after the worn skin; an older save loads with none. Unbuilt (cloud). | feature/B-279c-outfits |
| 2026-11-04 | B-348 (D-138, Q-348): one save version. `LATEST` 12 (B-333 took 11 on dev), `MIN_SUPPORTED = LATEST` (any older save is wiped with the D-060 warning). Deleted: `FSavedPool::Weapons` / `Rings` (v3 / v4), `CarriedItems` / `ItemSlotCount` (pre-v9 party pouch) with the pool's `RestoreLegacyCarriedItems` / `AdoptLegacyCarriedItems` / `LegacyCarriedItems`, `FSavedGearDetail::bSaved` (pre-B-124). The `SaveGame` tags on `UPoolSubsystem` (12), `UCurrencyComponent` (5), `UCharacterDataComponent` (4), `UCrystalInventoryComponent` (2) and `UEvolutionInventoryComponent` (1) are gone; the pool's lists and the wallet's balances travel in `FSavedPool` / `FSavedWallet`; the pool's own currency fields (`PoolGold` .. `PoolEssence`) are dead scaffolding with no writers, flagged OBSOLETE; the head-starts and `bIsBrokenDarkness` were never saved (B-348b). Specs in `WoR.Save`. Written unbuilt in a cloud session. | chore/B-348-one-save-version |
| 2026-11-04 | B-348 built and tested on the desktop; merged into dev. | chore/B-348-one-save-version |
| 2026-11-07 | B-348b (Q-348, Q-348b): save v21. `FSavedPartyMember::HeadStartMind / Body / Spirit` from `FPartyMember` (their new home); `UPartySessionSubsystem::SetMemberHeadStart`; `UCharacterDataComponent` seeds from and writes back to the member. A runtime Broken Darkness transformation stays unsaved (fight-only). Unbuilt (cloud pre-write). | feature/B-348b-save-head-starts-cloud |
| 2026-11-09 | B-398 (Q-398): save v34 (32 / 33 are the open B-392 / B-393 branches). `FWoRSaveData::Settings` (`FSavedSettings`): the player's own settings, for now `TurnViewStyle` (an `ETurnViewStyle` byte; unknown reads as Centred Wide). `USaveSubsystem::GetTurnViewStyle` / `SetTurnViewStyle` (in memory at once, on disk with the next save); `AdoptCheckpoint` keeps this player's settings. | feature/B-398-turn-view-setting-cloud (UNBUILT) |
| 2026-11-14 | B-434: `FCoopCheckpointAssembler::Add` refuses a chunk count over `WoRCheckpoint::MAX_CHUNKS` before it sizes anything. Written by the cloud; built and tested on the desktop, merged into dev. | fix/B-434-checkpoint-chunk-limit |
| 2026-11-14 | B-428 (Q-428): on a hand-over `AdoptCheckpointFrom` re-keys the run's found features (`RekeyRunForNewHost`: the old host's plain keys to `@oldhost`, the new host's `@newhost` to plain); a friend who logs out mid-run has their dropped Prisms split among the rest, remainder to the host (`WoRDefeat::SplitLeaverDrop`, from `URunStateComponent::HandlePlayerLeft`). Follow-up: the old host's own drop at a hand-over. Written by the cloud; built and tested on the desktop 2026-11-14, merged into dev. | fix/B-428-handover-rekey |
| 2026-11-14 | B-408a (D-172, D-176, Q-408): a game closed mid-run counts as a quit. `TryResumeRun` from the own slot calls `SettleClosedRun` (restore, then `UTrialRunSubsystem::SettleRunAsQuit` next tick; `ExitTrial`'s run end is now `FinishRun`, which settles without travel); a run that can't be restored has its layer put back (`RestoreSavedRunLayer`, split from `RestoreRun`) and ended. A hand-over copy resumes as before. `wor.Save.ResumeRun` deleted. The title's Continue says the hub and that the last run was lost (`WasClosedRunSettled`). Spec `WoR.Save.ClosedRun` | `feature/B-408a-closed-run-quits-cloud-2` (UNBUILT) |
| 2026-11-16 | CS-5 (audit clash 5): the run's levels are saved. `FSavedRunLevels` (`CharacterKey`, `Mind` / `Body` / `Spirit`, `Purchases`, `OverMind` / `OverBody` / `OverSpirit`, `Unspent`) in `FSavedRun::RunLevels`; `CaptureRun` writes one per key in `GetRunLevelKeys` or `GetAllUnspentLevels`, `RestoreRun` adds them back through `AddRunEarnedLevels` / `AddRunLevelPurchase` / `AddRunOverCap` / `AddUnspentLevels` after `UTrialRunSubsystem::RestoreRun`. No version bump (an old save resumes with none) | fix/CS-5-save-run-levels |
| 2026-11-17 | B-554 (D-228, D-229): one save file per character. `USaveSubsystem` keeps an active slot: `GetSlotName` (`WoR_Main`, then `WoR_Main_<n>`), `HasSaveInSlot`, `ReadSlot` (another slot read from disk with the version check), `FindFreeSlot`, `SwitchToSlot` (resets the game in memory and loads that slot), `DeleteSlot`, `StopWrites`; the last played slot in GameUserSettings `[WoR.Save] LastSlot`, read at start. `StartFreshGame` takes the slot to write. `FSavedPartyMember::Picks`; `RestoreParty` builds a member with picks again (`WoRPlayerBuild`). Save version 44 (older wiped, D-060). | `feature/B-554-player-from-picks` |
| 2026-11-17 | B-555 (D-237): `FSavedPartyMember::KeptMind` / `KeptBody` / `KeptSpirit` / `bHasKeptLevels`, captured and restored with the party (save version 44, shared with B-554). | `feature/B-555-kept-run-levels` |
| 2026-11-22 | **B-575 (D-250 part 1, Q-250 answered B by Crown): save version 45.** `FSavedPouch::FightItemStacks` keeps each pouch's fight-item pick, in pick order, as indexes into its `Stacks`; `CapturePool` writes it, `RestorePool` reads it and `UPoolSubsystem::RestorePouches` drops a pick the pouch can't back (not carried, no use in a fight, past its slots). `LATEST` 45 with `MIN_SUPPORTED = LATEST` (D-138): a version 44 save is wiped with the D-060 warning. No converter, no old-shape reader, no chest-to-leader step. Spec `WoR.Pool.OneInventory` (round trip, a damaged pick, the wipe; in memory only). | `feature/D-250-one-inventory` |
| 2026-12-07 | S-93: `RestoreParty` collapses a save's doubled bench entries (same non-empty, non-default name, no copy mark) into one, the one with more kept levels in the first entry's place (a tie keeps the first), one Warning per drop; pre-public data, no version bump (D-060); spec `WoR.Party.EmptiesInHub` | `fix/S-93-dedup-guard-outfit` |
| 2026-12-07 | S-93b: `CollapseBenchDoubles` merges same-name entries only when they hold the same data object or one is built data; two assets sharing a name keep their own entries and pool keys. | `feature/S-97-notify-time-tool` |
| 2026-12-07 | S-101: `FSavedParty::DisplayNameExport` holds the party name as `FTextStringHelper`'s export string (its localized format kept); the binary `DisplayName` FText failed to load in the packaged game ("Failed loading tagged TextProperty SavedParty:DisplayName") and is now only read from older saves (OBSOLETE). No version bump. | `fix/S-101-package-bugs` |
| 2026-12-07 | S-120: `FSavedAssetRef::Resolve` returns nothing quietly for an empty ref (nothing saved there); it warned `Can't find saved asset  ()`. A restored party saved before its leader joined logs `(no name yet: ...)`; `SetLeader` names it as before. | `fix/S-120-package-blockers` |
