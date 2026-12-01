# Curse System

## Overview
Curses (MemoryCatalogue §3.8; Shangri-La Frontier's curses, D-100) are rewards that are also penalties and keys. A memory gives one; it lasts across runs until its own quest or memory lifts it; while held it opens other secrets (the CurseHeld condition).

## Architecture
- `UCurseSubsystem` (`Memory/CurseSubsystem.h`, game instance subsystem: the player's save state): `HeldCurses` (ids). `AddCurse`, `RemoveCurse`, `HasCurse`, `ApplyRewards`, `Capture` / `Restore`, `GetCursesString`.
- Data: `EMemoryRewardKind::Curse` / `RemoveCurse` with `FMemoryReward::RewardId`; condition `EMemoryConditionKind::CurseHeld` / `EWoRConditionSubject::CurseHeld` with `CurseId`.
- Save: `FSavedCurses` in `FWoRSaveData` (v26, D-059).

## Integration Points
- B-378b: `UCurseData` (per CurseId: Title, Description, StatPenalty, ResistancePenalty); `GetStatPenalty` / `GetResistancePenalty` / `IsCursedHere` read by `ULoadoutComponent::GetActiveStatBonus` / `GetActiveResistanceBonus` for the holder's own party characters.
- `UMemoryJournalSubsystem::OnMemoryRecorded` → `ApplyRewards` (on whichever machine's journal records it: the player's own).
- `WoRConditions::MakeContext` fills `FWoRConditionContext::HeldCurses` from the journal's game instance.
- `USaveSubsystem` captures and restores it.

## Known Limitations / TODOs
- Journal display of curses; max pools re-synced the moment a curse changes mid-run (they re-read at the next loadout change).
- On the host, a co-op friend's part never reads the host's curses (`AreMet(..., bReadsThisPlayersState = false)`): their CurseHeld fails there until their own curses reach the host (B-377b).
- A lifted curse is never given again (`LiftedCurses`, saved): the journal is not saved yet, so its memory could be recorded again after a restart.
- CurseHeld reads memory contexts only; fight contexts (bosses, skills, reactions) do not set `HeldCurses` yet (B-378b).
- Which curses exist is Crown's.
- The party check matches by character asset: an enemy built from a party member's asset would also be weakened.
- No spec drives a party member's stats through `ULoadoutComponent` with a curse held (the subsystem sums are tested; PIE B-378b covers the rest).
- **A co-op client can't clear a curse yet (B-390, Q-390).** The clear's essence is spent on the server, so on a client `PayToClearCurse` is refused ("The payment didn't go through."); it needs a server request with the co-op plumbing. A curse with no asset clears at the defaults (F, Pillar).
- **Co-op regain gaps (merge review, 2026-11-09).** On the host, `CheckRegain` reads the whole event, so a friend's find can regain the host's cleared curse (`HiddenQuestSubsystem::CheckEvent` uses `FilterParty` for this; do the same). A client's cleared quest-step curse is never regained: `RegainCurses` runs only in the host's own `CheckEvent`. TODO(co-op).

## Changelog
| Date | Change | Branch |
|---|---|---|
| 2026-11-08 | Created (B-378): held curses, Curse / RemoveCurse rewards, the CurseHeld condition, save v26, `wor.Curse.Print`, CurseSpec. | `feature/B-378-curses-cloud` (in dev) |
| 2026-11-08 | Review: a friend's part never reads the host's curses; a lifted curse stays lifted (`FSavedCurses::Lifted`). | `feature/B-378-curses-cloud` (in dev) |
| 2026-11-08 | B-378b: a curse's penalty (`UCurseData`) weakens the holder's own party characters through the gear stat and resistance sums. | `feature/B-378b-curse-penalty-cloud` (in dev) |
| 2026-11-08 | Q-378 changed by Crown: a hidden quest gives curses (`FHiddenQuestStep::Rewards`); the player clears one (`UCurseSubsystem::ClearCurse`, `wor.Curse.Clear`; hub button B-378b); a lifted or cleared curse comes back when its giver is met again (`CheckRegain` for memories, `UHiddenQuestSubsystem::RegainCurses` for steps); `AddCurse` no longer refuses a lifted one. | `feature/B-378-curses-cloud` (in dev) |
| 2026-11-08 | Q-378 changed by Crown: placeholder hub service `UCurseClearWidget` (`wor.UI.ClearCurse`; refused during a run) clears a held curse by the player's choice; its penalty stops until it is regained. | `feature/B-378b-curse-penalty-cloud` (UNBUILT) |
| 2026-11-09 | B-390 (D-169): `UCurseData` gets `Tier` (F-S, default F) and `ClearEssence` (Pillar / Elemental, default Pillar); the clear price is the item essence ladder's step for the tier (`GetClearPrice`, `EconomyYield::GetTypedEssencePurchaseCostForTier`). The hub clear pays it from the player's wallet (`UCurseSubsystem::PayToClearCurse`), refused with a message when short; the placeholder panel shows the tier and price. | `feature/B-390-curse-tiers-clear-price` (in dev) |
| 2026-11-14 | B-456d: `UCurseSubsystem::GetClearRefusal(CurseId, Wallet)` says why a paid clear would be refused; `PayToClearCurse` runs it. New: a guest's wallet is refused up front ("Only the host can buy for now."; it was refused at the spend before). The Spiritualist's Curses tab on the vendor screen uses it. Debug `wor.Curse.Add <id>`. | feature/B-456d-spiritualist-services |
| 2026-12-01 | S-47 (D-296.1): Brands. `EBrandDuration` (UntilCleansed default, Battles, Runs, UntilNextBoss) + `DurationCount` on `UCurseData`, `GetLastsText`; `UCurseSubsystem::OnBattleWon(bBoss)` (from `UTrialRunSubsystem::RecordFightReward`) and `OnRunEnded` (from `FinishRun`, while a run is active) count down via `CountDown`, a brand that runs out is lifted (regainable, Q-378); `CountsLeft` saved in `FSavedCurses` (an older save: none passed). Player-facing words: Brand / Cleanse (vendor tab, page, refusals, character sheet group, journal reward). The Cleanse page (`BuildCursesPage`) lists the brand's non-zero stat and resistance lines, Lasts, description, and Brands held / essence now → after. `UCurseClearWidget` flagged OBSOLETE. Not built: the per-member stat now → after with LB / RB (BUILD_cleanse.md right panel), green / red line colours | feature/S-47-brands-cleanse |
