# Combat Orchestrator

## Overview

`ACombatOrchestrator` is the top-level coordinator for a combat encounter. It is an
`AActor` placed in the level (the arena's `GetActorLocation()` doubles as the arena
center). It does not implement turn order, damage math, or status logic itself —
instead it wires together the dedicated combat subsystems and drives the encounter
through its lifecycle: setup, per-turn coordination, action submission, win-condition
checks, and post-combat cleanup.

Party convention: `LocalParty` is the local player's side (`TeamIndex 0`),
`OpposingParty` is whatever opposes them (`TeamIndex 1`). Perspective-based — under
PvP both sides are player parties, each client seeing itself as `LocalParty`.

## Architecture

### `ACombatOrchestrator` (AActor)

Responsibilities (per the header doc comment):
- Initialize/end combat via `TurnManager`.
- Listen to turn events and coordinate responses.
- Process status effects at turn boundaries (via `SkillEffectManager`).
- Accept and execute actions from UI/AI (via `ActionExecutor`).
- Check win conditions.

Key internal state fields:
- `ECombatState CombatState` — `Idle`, `Initializing`, `InProgress`, `Victory`,
  `Defeat`, `Draw`.
- `TArray<AActor*> LocalPartyCombatants`, `OpposingPartyCombatants` — stored party
  rosters. Perspective-based: `LocalParty` is the local player's side (`TeamIndex 0`),
  `OpposingParty` is whatever opposes them (`TeamIndex 1`).
- `AActor* CurrentActor` — actor whose turn is active (mirrors `TurnManager`).
- `int32 CurrentTurnNumber` — mirrors `TurnManager`'s `GlobalTurnCount`.
- `bool bWaitingForAsyncAction` — guards against double-submission while an async
  action (projectile spell, attack-with-movement) is in flight.
- Cached subsystem pointers: `TurnManagerRef`, `SkillEffectManagerRef`,
  `ActionExecutorRef`, `AIDecisionManagerRef`. Cached in `BeginPlay`.
- `FTimerHandle AutoAdvanceTimerHandle` — debug auto-advance timer.

### Supporting types (declared in `CombatOrchestrator.h`)

- `enum class ECombatState : uint8` — the combat lifecycle states.
- `struct FCombatResult` — outcome payload: `FinalState`, `TotalTurns`,
  `LocalPartySurvivors`, `OpposingPartySurvivors`, `LastActorStanding`. Built by
  `BuildCombatResult()`.

### Configuration fields (EditAnywhere)

- `bAutoAdvanceTurns` / `AutoAdvanceDelay` — debug fallback that auto-advances turns
  for player actors when no UI is wired.
- `bAutoStartCombat` — auto-starts combat on `BeginPlay` using level actors.
- `CombatDifficulty` (`EAIDifficulty`) — AI difficulty for the encounter.
- `DebugOverrideActor`, `DebugDamageAmount`, `DebugStatusBuildupAmount`,
  `DebugSelectedTargetIndex` — debug knobs.

## How It Works

### Startup (`StartCombat`)

1. Stores `CombatDifficulty`; registers `this` with `AIDecisionManager` and
   `UCombatCommandMenuSubsystem` so they can call back into the orchestrator.
2. If combat is already active, calls `ForceEndCombat()` first.
3. Validates parties are non-empty; stores `LocalPartyCombatants` / `OpposingPartyCombatants`;
   resets `CurrentTurnNumber`, `CurrentActor`, `bWaitingForAsyncAction`.
4. `SetCombatState(Initializing)`.
5. `PrepareAllLoadoutsForBattle()` — for each combatant, calls
   `ULoadoutComponent::PrepareForBattle()`, then applies evolution-crystal effects
   (`SkillEffectManager::ApplyEvolutionEffects`) and equipment effects
   (`ApplyEquipmentEffects`).
6. `UCombatGridSubsystem` — `AutoAssignTeam` for both teams, `PlaceAllActors`,
   `UpdateAllActorFacing`, all relative to the arena center.
7. `UWeatherStateManager::InitialiseLeaders()`.
8. `UActionExecutor::SetArenaCenter()`.
9. `BindTurnManagerEvents()` then `TurnManager->InitializeCombat(LocalParty, OpposingParty)` —
   which fires the first `OnTurnStarted`.
10. Calls the BlueprintImplementableEvent `OnCombatStartedUI()` (HUD creation) and
    `SetCombatState(InProgress)`.

### Per-turn flow

`TurnManager` broadcasts `OnTurnStarted` → `HandleTurnStarted(Actor, TurnNumber)`:
1. Updates `CurrentActor` / `CurrentTurnNumber`.
2. `ProcessStartOfTurnEffects(Actor)` — delegates to
   `SkillEffectManager::ProcessStartOfTurnEffects` and
   `UStatusBuildupManager::ProcessStatusBarDecay`.
3. `ProcessBrokenDarknessOverflow(Actor)` — if the actor's
   `UBrokenDarknessManager` is overloaded, deals aura/self/drain damage to
   combatants within `CalculateAuraRange()`.
4. If the actor died from those effects, calls `OnActionCompleted()` and returns
   (turn skipped).
5. Broadcasts `OnActorTurnStarted`.
6. `RequestActionFromActor(Actor)`:
   - AI-controlled actor (`CharacterData->ShouldUseAI()`): routes to
     `AIDecisionManager->RequestDecision(Actor)`.
   - Player actor: broadcasts `OnActionRequested`. If `bAutoAdvanceTurns` is set,
     starts the auto-advance timer as a debug fallback.

### Action submission

`SubmitActionAsync(FAction)` — the only way in (B-165 deleted the old sync `SubmitAction`): `ExecuteActionAsync`, with `HandleAsyncActionCompleted` as the completion callback.

`HandleAsyncActionCompleted(FActionResult)` — clears `bWaitingForAsyncAction`,
broadcasts `OnActionExecuted`, calls `OnActionCompleted()`.

### Infusion HP cost — lethal, paid at finalize

> Note (lives in `ActionExecutor`, surfaced here since it owns no doc): the Charge
> infusion **HP cost is now lethal** — both non-lethal clamps were removed
> (`InfusionCostHelper::CalculateHPCost` and the `SafeCost` re-clamp in
> `ActionExecutor::ApplyHPCostInternal`). The deduction is **relocated** from action
> commit (`ApplyCommitCosts`) to `ActionExecutor::FinalizeAsyncAction`, so the infused
> effect / damage / animation resolves **before** the cost can kill the caster
> (sacrifice play). EP and crystal-wear costs still pay at commit; **only the HP cost
> moved.** To keep the value identical to commit-time, the cost is computed at commit
> (from commit-time HP — immune to mid-action reflect damage) and stashed on the
> execution context (`PendingInfusionHPCost`), then applied at finalize. The deduction
> sits on the **always-run** finalize path (fires on hit / miss / fail-to-land /
> timeout / cancel), so **pay-on-miss is preserved**. A caster that dies to its own
> finalize cost is handled like a death-on-own-turn DoT — nothing after the deduction
> assumes the caster is alive (the now-dead actor is skipped at the next
> `TurnManager::AdvanceToNextTurn`).

### Cast delivery — abilities/attacks (`UCombatNotify` Family=Cast)

> Note (lives in `ActionExecutor`, surfaced here since it owns no doc): the Cast
> notify family was spell-only; it now drives **abilities and attacks** too. The
> handler (`ActionExecutor::OnCombatNotifyReceived`, Cast branch) no longer requires
> the `PendingSpellData`/`PendingSpellCaster` stash — it resolves skill/caster/element
> from `GetCurrentSkillData()` + `PendingExecutionActor` + `PartialResult.AttackElement`,
> so the same dispatch serves all three skill types. `DispatchSpellCast` /
> `SpawnProjectileActor` / `SpawnAOEEffect` / `ResolveInstantSpell` /
> `SpawnSupportSpellEffect` take `USkillDataBase*` + an `ESpellElement InElement`; the
> spell path is byte-identical (`InElement == Spell->Element`). The empty-`CastArray`
> loose fallback (`SpawnSpellVFX`) stays spell-gated via `Cast<USpellData>`.
>
> **Authoring Cast VFX on an ability/attack:** add an `FSkillCastEntry` to the skill's
> `CastArray` (on the shared `USkillDataBase`) and place a `UCombatNotify`
> (`Family=Cast`, `Index=N`) on the `SkillMontage` at the cast frame — entry `N` fires
> when notify `N` is hit (array position is identity).
>
> **Known gaps:** (1) projectile element tint is `Generic` for non-spell skills —
> `SkillProjectile::InitializeProjectile` derives element via `Cast<USpellData>` and
> needs an element param to honor `InElement`; (2) support-ability VFX is not wired —
> `SpawnSupportSpellEffect`'s loose `SpellVFX` is `USpellData`-only, so non-spell
> support skills reach the path but spawn nothing (wire off `VFXArray` next).

### EP cost — single source of truth + deferred lifecycle

> Note (lives in `ActionExecutor`, surfaced here since it owns no doc): the action's
> **EP cost has one authority — `CalculateActionEnergyCost`.** Both the spell spend
> (`ExecuteSpellAsync`) and, as of `fix/ability-cost-consolidation`, the **ability/attack
> spend** (`ExecuteSkillAsync`) call it. The ability path previously **re-inlined the same
> formula** (`BaseCost × charge × efficiency × tier-power`; crystal sources → 0; same
> rounding) — a value-equivalent duplicate, now removed. Preview, AI affordability,
> validation, and spend all read the one function, so they cannot drift.
>
> **Deferred (arm/ritual) cost lifecycle.** An action whose skill has `ActivationDelay > 0`
> **arms** instead of executing: `TryArmDeferredActivation` pays the **full** EP cost up front
> (via `CalculateActionEnergyCost`) and queues the action; at fire time it is resubmitted with
> `bIsDeferredFire = true`, for which `CalculateActionEnergyCost` returns **0** (top-of-function
> early-out) — so the fire is **free** (already paid at arm). `ApplyCommitCosts` (wear/HP)
> skips deferred fires the same way.
>
> **Fix — latent deferred-ability double-charge closed.** Because the ability spend was inlined
> and lacked the `bIsDeferredFire → 0` early-out, a deferred *ability* fire was charged **twice**
> (full at arm, full again at the inline fire-time spend); the spell path was always correct (it
> went through `CalculateActionEnergyCost`). Consolidating the ability spend onto the same call
> **inherits the early-out** — a deferred ability now charges **once at arm**, not again at fire.
> Normal (non-deferred) abilities are unchanged (the call returns the exact value the inline math
> did).
>
> **⚠️ Un-exercised by content.** The deferred path is implemented and now cost-correct, but
> **no shipping asset sets `ActivationDelay > 0`** — the deferred-ability flow (arm-once charge,
> free fire) is currently dormant. The first authored `ActivationDelay > 0` ability is its real
> debut; PIE-verify the arm/fire cost split when one is created.

### Turn completion (`OnActionCompleted`)

1. Bails if still waiting on an async action or combat not in progress.
2. `ProcessEndOfTurnEffects(CurrentActor)` — delegates to
   `SkillEffectManager::ProcessEndOfTurnEffects` (DOTs, duration ticking,
   expiry).
3. `CheckWinCondition()` — counts living members per team. If a terminal state is
   reached: unbinds turn events, clears all skill effects,
   `ApplyBetweenCombatCrystalDestruction()` then `ApplyBetweenCombatRepair()`,
   `TurnManager->EndCombat()`, sets the win state, builds and broadcasts
   `FCombatResult`, clears teams, returns to `Idle`.
4. Otherwise `TurnManager->AdvanceToNextTurn()`.

### Action pips (B-170c, behind `wor.Turns.ActionPips`)

`IsActionPipsFight()` is the TurnManager's latched rotation mode; at 0 none of this runs and a turn is one action, as built.
- **Fight start:** `StartCombat` calls `ResetActionsForFight` on every combatant before `InitializeCombat` dispatches turn 1.
- **Turn start:** after the start-of-turn effects and the death check, `BeginTurnActions` runs (1) the regain (`RegainActions`; not on a combatant's first turn, tracked in `ActorsPastFirstTurn`), (2) the waiting action changes (`ApplyWaitingActionChanges`, B-170d: Lose Action next turn, Wind's break, a delayed Emerald gain; gains before losses), (3) the check. 0 actions = the turn is skipped through `OnActionCompleted` (no prompt, no `OnActorTurnStarted`).
- **Each action:** `PayActionCost` (in `StartActionAsync`, after the executor's validation) refuses with `GetActionCostRefusedReason` (cost above Max: "Costs more actions than you can hold."; above the bank: "Needs N actions.") or spends `FAction::GetActionCost()` and sets `bTurnContinuesAfterAction` (not for Defend, Flee or a ritual's fire). `ValidateAction` adds the same refusal for the menu.
- **After it:** `OnActionCompleted` reads and clears the flag; when set and `CanContinueTurn` (alive, not an Execution turn, not Void-broken, not stunned, actions left; B-170f: an AI-played turn too, the AI banks by choosing End Turn) it runs the win check and asks again; the turn-start and turn-end steps are skipped, so they run once per turn. Every other way in ends the turn.
- **End Turn:** `EActionType::EndTurn` goes to `EndTurnByChoice` in either submit path (the rest stays banked).
- **Debug:** `GetTurnSpendsString` ("Hero's turn: Ability -1, End Turn (1 left)"), printed by `wor.Actions.Print`.

### Forced end (`ForceEndCombat`)

Ends combat outside the win-condition path (flee, cutscene interrupt). Ends the
camera, ends weather, clears the auto-advance timer, unbinds turn events, clears
all skill effects, resets every combatant's status bar via `UStatusBuildupManager`,
`ConsumeAllUsedItems()`, clears grid positions, `TurnManager->EndCombat()`, builds
and broadcasts `FCombatResult`, unregisters from `AIDecisionManager` and
`UCombatCommandMenuSubsystem`, and resets to `Idle`.

Note: `ForceEndCombat` deliberately does NOT call `ApplyBetweenCombatRepair()` —
aborted combats do not count as completed battles.

### Crystal durability at combat end

- `ApplyBetweenCombatCrystalDestruction()` (Phase B; since B-035 it sums `CrystalBreak::DestroyBrokenOn` from `Equipment/Durability/CrystalBreak.h` over both parties) — iterates each combatant's
  equipped crystal slots; for any broken crystal (`FRuntimeAttachedItem::IsBroken()`,
  queried via `LoadoutComp->GetCrystalEntryByHolder(Slot.Holder)`) it calls
  `LoadoutComp->ResetCrystalEntryByHolder(Slot.Holder)` to clear the runtime entry and
  dismantles it (gems and fusions). Since Q-159 a broken evolution, attached or in the
  primary slot, is kept, broken, not cleared. Counted in `CrystalsDestroyed`. The asset is never mutated at runtime. Silent
  (no UI delegate). Runs BEFORE repair so destroyed crystals are not repair candidates.
- `ApplyBetweenCombatRepair()` — sums `CrystalBreak::RepairOn` (since Q-159c) over both
  parties: adds `DurabilityConstants::REPAIR_PER_BATTLE` to every non-broken equipped gem and
  every evolution (attached or primary slot, broken included). Fusions are not repaired.

### Crystal-wear debug (`CallInEditor`)

Four parameterless buttons under category `Debug|CrystalWear` (Details panel
during PIE). All forward to `UCrystalManager` `WOR_*` methods — the subsystem
isn't in the `FExec` chain so the orchestrator hosts the entry points:

- `DebugCrystalState` → `WOR_CrystalState` — prints the active combatant's
  primary-weapon crystal: type (Refined / Evolution), tier, `bCanBreak`,
  current/max durability.
- `DebugWearTable` → `WOR_WearTable` — substat-modified wear prediction table
  (rows F→S) for the active combatant, worst-case envelope (S-tier, L2, Spell).
  No wear applied.
- `DebugSimCast_S_L2` → `WOR_SimCast(S, 2)` — runs the real `ProcessPostCastWear`
  path once on the active combatant's primary-weapon crystal at worst-case
  parameters. Logs PREDICT and AFTER.
- `DebugSimCast_Matched_L1` — resolves the equipped crystal's own tier from
  `Attachment->Refined.Id.Tier`, then `WOR_SimCast(<crystalTier>, 1)`.
  Isolates infusion-only wear.

Full formula, constants, and `WOR_*` semantics: `CrystalWear.md`.

## Integration Points

### Delegates broadcast

- `FOnCombatStateChanged OnCombatStateChanged` — fired by `SetCombatState` on every
  state transition.
- `FOnCombatResultReady OnCombatResultReady` — fired with an `FCombatResult` when
  combat ends (win path, forced end, or `HandleCombatEnded`).
- `FOnActorTurnStarted OnActorTurnStarted` — fired in `HandleTurnStarted`.
- `FOnActionRequested OnActionRequested` — fired for player actors needing input.
- `FOnActionExecuted OnActionExecuted` — fired after each action (sync and async).
- `OnCombatStartedUI` — a `BlueprintImplementableEvent` (not a delegate), fired
  after `TurnManager::InitializeCombat` so PreviewTurnOrder data is ready for the UI.

### Subsystems / systems it depends on

- `UTurnManager` (GameInstanceSubsystem) — turn order; the orchestrator binds to
  its `OnTurnStarted` / `OnTurnEnded` / `OnCombatEnded`.
- `USkillEffectManager` — start/end-of-turn effect processing, equipment/evolution
  effects, `ClearAllEffects`.
- `UActionExecutor` — action validation and (sync/async) execution; arena center.
- `UAIDecisionManager` — decision-making for AI actors.
- `UStatusBuildupManager` — status bar decay/reset.
- `UCombatGridSubsystem` — grid position assignment and actor placement.
- `UWeatherStateManager` — weather leader init / end.
- `UCombatCommandMenuSubsystem` — player action menu (registered with `this`).
- Per-actor components: `UCharacterDataComponent`, `ULoadoutComponent`,
  `UInventoryComponent`, `UBrokenDarknessManager`.

### What depends on it

- `UAIDecisionManager` and `UCombatCommandMenuSubsystem` hold back-references set
  via `SetCombatOrchestrator(this)` and cleared on `EndPlay` / combat end.
- UI/HUD Blueprints listen to the orchestrator's delegates and override
  `OnCombatStartedUI`.

## Known Limitations / TODOs

No `// TODO`, `// FIXME`, or `// HACK` markers were found in either file.

Observations from the code (not explicitly flagged as issues):
- `ForceEndCombat` contains a duplicated `CameraManager->EndCombat()` call and a
  duplicated `AIDecisionManager->ClearCombatOrchestrator()` block (called both
  mid-function and again at the end). Functionally harmless but redundant.
- The header doc comment lists `BattleUIManager` and `AIDecisionManager` under
  "Future integrations"; `AIDecisionManager` is now actually integrated, so that
  comment is partially stale.
- `StartCombat` logs an error if `TurnManager` is missing but continues far enough
  to position the grid before returning — combat is then positioned but turns
  never advance.
- `HandleTurnEnded` is bound but intentionally near-empty; end-of-turn logic lives
  in `OnActionCompleted`.

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-05-17 | Initial documentation | docs/architecture-documentation |
| 2026-10-26 | B-002: `dev` merged into the native-UI refactor. `ForceEndCombat` = `TeardownCombatHUD()` then Arc A's `ReleaseCombatResources()` (replaces the refactor's inline cleanup). Win paths keep the HUD for the results screen; `EndPlay` removes it. `BattleGameMode::HandleCombatEnd` banks party vitals *before* `ShowResults` (team arrays are emptied right after the result broadcast). Not in `dev` until B-003. | refactor/B-002-merge-dev |
| 2026-05-27 | Between-combat destruction sweep extended via `ULoadoutComponent::ClearBrokenPrimaryEvolution` to cover case-B primary-slot evolutions (BD). New `Debug\|CrystalWear` subsection — four `CallInEditor` buttons (`DebugCrystalState`, `DebugWearTable`, `DebugSimCast_S_L2`, `DebugSimCast_Matched_L1`) forwarding to `UCrystalManager` `WOR_*`. | feature/crystal-wear-substat-modifier |
| 2026-06-16 | Doc-sync §Action submission step 3 to the current `bRequiresAsync` logic (`CombatOrchestrator.cpp:373-412`): spell async is `Projectile`-only, evaluated per `CastArray` entry with the loose `DeliveryType` as fallback (`Homing`/`Beam` delivery types removed); attack/ability async is now montage-presence (`SkillMontage`/`RitualCastMontage`/`ReturnMontage`), replacing the deleted `ApproachData`/`RequiresApproach()` movement gate. | feature/realtime-defense |
| 2026-06-16 | Spell `bRequiresAsync` now also true for `AOE` and `Instant` (both per-impact-defended at the Cast-notify resolve), not `Projectile`-only — added in both the `CastArray`-entry loop and the loose-`DeliveryType` fallback (`9eb65756`). A pure-Instant spell no longer falls to the rejected sync path. | feature/realtime-defense |
| 2026-06-19 | Cast VFX generalization (Steps A+B+follow-up): the `UCombatNotify` Cast family now drives abilities/attacks via `CastArray` on `USkillDataBase`, not just spells. `SkillProjectile::InitializeProjectile` + the five `ActionExecutor` spawners (`DispatchSpellCast`/`SpawnProjectileActor`/`SpawnAOEEffect`/`ResolveInstantSpell`/`SpawnSupportSpellEffect`) retyped `USpellData*` → `USkillDataBase*` (+ `ESpellElement InElement`); the Cast handler drops the `PendingSpellData` guard and resolves from `GetCurrentSkillData()` + `PendingExecutionActor` + `PartialResult.AttackElement`. Empty-`CastArray` fallback stays spell-gated. Spell path byte-identical. New §Cast delivery note. Gaps: non-spell projectile tint (`Generic`), support-ability VFX off `VFXArray`. | feature/cast-vfx-generalization |
| 2026-07-20 | Camera system fully deleted (no rewrite). Removed the `CameraManager` member, `FindCameraManager()`, the `Combat/Camera/CombatCameraManager.h` include (public header + two `.cpp` copies), and all five callsites: `StartCombat`'s `InitializeForCombat`, `ForceEndCombat`'s `EndCombat`, and the `TransitionToSelection`/`TransitionToAction` calls in `DebugSelectTarget`/`DebugAttackSelectedTarget`. All five were already null-guarded and inert (no manager placed since T-C1), so removal is behaviour-neutral. `ACombatCameraManager`, `ECombatCameraState`, `EActionCameraPhase`, and `BP_CombatCameraManager` deleted outright. Replacement design (Sequencer-per-skill + per-character camera state selector) banked in `docs/Design/Resources_Design.md`. | feature/camera-removal |
| 2026-06-21 | New §EP cost — single source of truth + deferred lifecycle: the ability/attack EP spend (`ExecuteSkillAsync`) was a duplicated inline copy of `CalculateActionEnergyCost`'s formula; consolidated onto the single call (DRY). This **inherits the `bIsDeferredFire → 0` early-out**, closing a latent **double-charge on deferred abilities** (was charged full at arm AND again at the inline fire-time spend; now charged once at arm, free at fire — matching the spell path). Normal abilities unchanged. Flagged: deferred path implemented + cost-correct but un-exercised (no shipping asset sets `ActivationDelay > 0`). | fix/ability-cost-consolidation |
| 2026-07-20 | Roster rename: `Team0Combatants` / `Team1Combatants` → `LocalPartyCombatants` / `OpposingPartyCombatants`, and the BP-facing surface with them (`StartCombat`, `OnCombatStartedUI`, `GetLocalParty` / `GetOpposingParty`, `FCombatResult::LocalPartySurvivors` / `OpposingPartySurvivors`). Perspective-based naming for PvP, where both sides are player parties. Level actor tags renamed to match (`FName("LocalParty")` / `FName("OpposingParty")`) — debug path only. The `int32` team-index vocabulary (`TeamIndex`, `GetActorTeam`, ...) is deliberately unchanged. | feature/party-system |
| 2026-10-25 | **Arc A — "fight never hangs" (unverified: not compiled/PIE'd).** (1) `SubmitActionAsync` validation failure no longer strands the turn: AI → pass turn, player → re-request. (2) Stunned actors pass their turn at `ProceedWithTurnStart` (stun still blocks every action — Crown Q1 open). (3) `SetCombatState(InProgress)` moved before `TurnManager::InitializeCombat` (turn 1 is dispatched inside it). (4) New `ReleaseCombatResources()` is the shared cleanup for all three end paths (win / `HandleCombatEnded` / `ForceEndCombat`); the normal win now fires `OnWorldStatDraftReady`, unbinds `OnDied`, ends weather, resets status bars + loadout battle state, clears grid and AI/menu back-refs; ForceEnd now also empties `DeferredPayloads`. (5) `StartCombat` force-ends a previous combat before registering AI/menu. Related: AI validates + falls back (`AIDecisionManager::BuildFallbackAction`), `ActionExecutor::FinishArmTurn` callback guard, `SkillEffectManager::ProcessEffectsWithTiming` mutation-safe. | fix/combat-hang-arc-a |
| 2026-10-26 | **B-061 stun rule (D-001 = B).** The Arc A turn-start auto-pass for stunned actors (row above, item 2) is removed: a stunned actor is asked to act like anyone else. `UActionExecutor::IsActionAllowedWhileStunned` (static, pure) lets through Defend and the loadout's current basic attack only (spells, abilities, items, weapon switch and flee are refused). A stunned AI goes straight to `BuildFallbackAction`. The invalid-action fallback is still the safety net. Open: D-023 (infused attack / flee while stunned); B-092 (menu shows only Attack + Defend). | fix/B-061-stun-attack-defend |
| 2026-10-26 | **B-030 per-fight reset.** `ReleaseCombatResources` (all three end paths) now calls, in order: `UActionExecutor::ResetForCombat` (drops the completion callback, cancels an in-flight action with its defense windows and deferred infusion HP cost dropped — D-075 — and clears burst / pending-spell / grid-position state), `UDefenseSystem::ResetForCombat`, `UInfusionChargeManager::ResetForCombat`, then next to the existing clears `USkillEffectManager::ResetForNewCombat` and `UStatusBuildupManager::ResetForCombat`. `UTurnManager::EndCombat` empties `TurnBelt`; `UWeatherStateManager::EndCombat` resets `LastBroadcastBlendValue`; the command menu forgets a half-picked action. Resets don't broadcast close/cancel events. Spec `WoR.Combat.ResetBetweenFights`. | fix/B-030-reset-for-combat |
| 2026-10-26 | **B-031 async only.** `FireScheduledExecution` and `DebugExecuteTestAction` start actions through the new private `StartActionAsync` (combat-state, actor, executor and re-entrancy guards, validation, `ExecuteActionAsync`); `SubmitActionAsync` wraps it (AI invalid → pass, player invalid → re-ask). A refused ritual fire advances the turn. Fixes a montage-less ritual ability/spell being dropped by the sync branch (sync `ExecuteAction` refuses those types) and a double advance on a failed ritual Defend. `SubmitAction` is OBSOLETE (`DeprecatedFunction`), kept for `CombatOrchestratorTestActor` until B-165. Spec `WoR.Combat.RitualFire`. | refactor/B-031-async-only |
| 2026-10-26 | **B-166 montage-less skill start.** `UActionExecutor::BeginSkillExecution` returns early when the skill finalized inside its execute call (no valid targets, no energy, infusion refused), instead of reading the cleared context for the timeout (an assert); it also returns when that completion already started the next action (`AsyncActionSerial`), and unbinds the montage-end / notify hooks. `WoR.Combat.RitualFire` now fires a montage-less ritual ability headless, and one whose target is dead at fire time. Note: a montage-less ability waits on the defense window's 8s failsafe (`UDefenseSystem::MaxWindowDuration`), since no impacts land to close it. | fix/B-166-headless-skill-start |
| 2026-10-26 | **B-176 flee (D-091).** New `EEncounterRank` (Normal / MiniBoss / Boss), authored on `UEncounterComponent::Rank`, carried by `UTrialRunSubsystem::EnterEncounter` / `GetPendingRank` and set by `ABattleGameMode` through `SetEncounterRank` before `StartCombat`. `ECombatState::Fled` appended. `StartActionAsync` handles a Flee itself after validation: `GetFleeRefusedReason` (no fight / not the local party / not a Normal fight; stun refused by `ValidateAction`), then `BeginFlee` takes `FleeRules::GoldLost` from each local-party `UCurrencyComponent`, broadcasts `OnActionExecuted`, and ends the fight with `ForceEndCombat(Fled)` on the next tick (no between-fight crystal destruction or repair, like any forced end). Menu: `EPieMenuCategory::Flee`, greyed with the reason; results title FLED. Spec `WoR.Combat.Flee`. | feature/B-176-flee |
| 2026-10-26 | **B-180 row moves (D-096).** `GetRowMoveRefusedReason(Actor, bForward)` (no fight, not its turn, stunned, already moved, off the grid, last row) and `TryMoveRow`: one row in the same column through `UCombatGridSubsystem`, swapping with a living ally there (a fallen one blocks). `bRowMoveUsedThisTurn` lives on the orchestrator (D-064), is reset in `ProceedWithTurnStart` and shown by `DebugPrintCombatState`. Menu: `EPieMenuCategory::MoveRow` appended; placeholder Step Forward / Step Back buttons, greyed with the reason; a step keeps the turn and rebuilds the menu. Spec `WoR.Combat.RowMove`. Q-180. | feature/B-180-row-changes |
| 2026-10-26 | **B-168 Guard (D-084 / D-087).** New `Combat/Defense/GuardRules.h`. `UDefenseSystem` folds a Parry press into Guard (`EDefenseType::Block`) at `SubmitDefenseInput`; `CalculateDefenseResult(..., bPerfect)` gives a Guard `BlockReduction` or `PerfectGuardReduction` (0.75, Q-168) and never reflects (the old reflect paths are unreachable, to remove after PIE). `UActionExecutor::ResolveImpactDefense` passes the match's Perfect flag; status through a Guard is 50% / 30% by Perfect; interruptable hits stop on a Perfect Guard or a Dodge. AI normalizes its choice before aiming; Broken Darkness uses the block / parry rate for Guard / Perfect Guard. Spec `WoR.Defense.Guard`. | feature/B-168-guard |
| 2026-11-04 | **B-367 Interrupt points (D-161).** `GuardRules::StopsInterruptableHit`: Perfect Guard or Perfect Dodge only (a luck dodge never, `FPendingDefenseContext::bResolvedLuckDodge`); `UActionExecutor::InterruptAsyncAction` reports a Flawless Parry for each defender whose every judged hit was perfect (`FlawlessParry::FTally::EndAtInterrupt`, once per attack); `USkillCastDebug::GetInterruptPointsString`. | feature/B-367-interrupt-points |
| 2026-11-07 | **B-367b Perfect Guard only (D-161 / D-158 corrected by Crown, 2026-11-05).** `GuardRules::StopsInterruptableHit` is `bSuccess && IsPerfectGuard`; `FlawlessParry::IsPerfectHit` likewise, so a Perfect Dodge neither ends a skill at an interrupt point nor counts toward a Flawless Parry. Specs: `WoR.Defense.Guard`, `WoR.Defense.FlawlessParry`. Unbuilt (cloud pre-write). | feature/B-367b-perfect-guard-only-cloud |
| 2026-10-26 | **B-169 Luck dodge (D-085).** `UActionExecutor::ResolveImpactDefense`: when the matched press did not succeed, `TryLuckDodge` rolls `LuckDodge::Chance` (new `Combat/Defense/LuckDodge.h`: normalized Luck x `LUCK_DODGE_MAX`, now 15%, capped) on the battle random stream; a hit resolves the impact as a successful Dodge. Logs `[LuckDodge]` and shows a placeholder on-screen "Lucky dodge!". Spec `WoR.Defense.LuckDodge`. Q-169. | feature/B-169-luck-dodge |
| 2026-10-26 | **B-035 (move-only refactor).** `ApplyBetweenCombatCrystalDestruction` (one lambda nested 8 deep) now calls the new free function `CrystalBreak::DestroyBrokenOn(Actor)` (`Equipment/Durability/CrystalBreak.h/.cpp`), split into small helpers (slot, per-kind dismantle, primary evolution), nesting at most 3. Behaviour and log text unchanged. Spec `WoR.Durability.CrystalBreak`. | refactor/B-035-flatten-crystal-destruction |
| 2026-10-26 | Q-168: a Perfect Guard takes no damage (`UDefenseSystem::PerfectGuardReduction` 1.0); normal Guard 50%. Parry animation on Perfect: B-182. | fix/Q-168-perfect-guard-zero |
| 2026-10-26 | Q-180: `GetRowMoveRefusedReason` refuses a step into a taken cell ("That cell is taken."); `TryMoveRow` no longer swaps with an ally (in-battle swapping is out; formation swaps stay outside battle, D-042). | fix/Q-180-no-swap-in-battle |
| 2026-10-26 | Q-159c: `ApplyBetweenCombatRepair` now calls `CrystalBreak::RepairOn(Actor, REPAIR_PER_BATTLE)`; evolutions (attached and primary slot, broken included) are repaired too. Gems unchanged, fusions still not repaired. | fix/Q-159c-repair-evolutions |
| 2026-10-26 | B-182: a Perfect Guard plays the parry montage. The Guard press still plays the block montage (`UDefenseSystem::PlayDefenseAnimation` at input); `UActionExecutor`'s per-impact defense resolve then calls `PlayDefenseAnimation(Defender, Parry)` when `GuardRules::ImpactAnimationOverride` says the impact was a Perfect Guard. | fix/B-182-perfect-guard-parry-anim |
| 2026-10-26 | B-202 (Q-182 changed by Crown): every Guard plays the block montage (`UDefenseSystem::PlayDefenseAnimation` maps a legacy Parry press to it too); a successful Perfect Guard calls `UDefenseSystem::PlayPerfectGuardFeedback`, which plays the defender's `UCosmeticsData::PerfectGuardFlashVFX` and `PerfectGuardSound` (soft, D-057; engine stand-ins, TODO: art) at the defender. `GuardRules::ImpactAnimationOverride`, `ULoadoutComponent::GetParryMontage` and `UCosmeticsData::ParryMontage` are OBSOLETE. | fix/B-202-one-guard-anim-perfect-flash |
| 2026-10-26 | B-067: `BeginPlay` null-guards the GameInstance for the AIDecisionManager lookup. In `UActionExecutor`: a DoubleHit's second hit counts in `DamageDealt` (`DOUBLE_HIT_DAMAGE_FRACTION`); the montage-end wait binds only when `SkillMontage` plays (a Ritual/Return-only skill no longer hangs to the failsafe); a null-actor chain end still clears the wait; a dead caster skips the return walk and the facing reassert. | fix/B-067-small-fixes |
| 2026-10-26 | B-070: `UTrialRunSubsystem::ActiveTrial` is now `UPROPERTY(Transient) TObjectPtr<UTrialData>` (was weak), so a packaged build can't collect the trial asset mid-run; cleared on `ExitTrial`. Spec `WoR.Trial.ActiveTrialRef`. | fix/B-070-trial-strong-ref |
| 2026-10-26 | B-149 (D-042, Q-149): `StartCombat` places both sides with `UCombatGridSubsystem::AssignTeamWithPreferences` (new `FGridStartPreference`): each local member's party formation cell, each enemy's `GetPlaceholderEnemyStartRow` (Refractor Back, others Front). Unset or taken cells fall back centre-out in the preferred row, then any free cell; capped at 3 a side. Placeholder formation controls on `wor.UI.PartyControl` and `wor.Party.SetFormation`. Spec `WoR.Grid.FormationStart`. | feature/B-149-formation-cells |
| 2026-10-26 | B-198 (Q-198): after a Luck dodge, `ResolveImpactDefense` plays the dodge montage (`UDefenseSystem::PlayDefenseAnimation`, side `LuckDodge::Direction(ImpactIndex)`: right on even impacts, left on odd, no random draw), unless a Dodge press in the window's input buffer already played one. Starts at the impact, so it reads a little late. Spec `WoR.Defense.LuckDodge`. | fix/B-198-luck-dodge-animation |
| 2026-10-27 | B-118: the four debug commands (`DebugTestAbilityMovement`, `DebugTestSpellMovement`, `DebugExecuteAsyncSpell`, `DebugExecuteAsyncAbility`) no longer load a hard-coded `/Game/` test skill when the actor has none; they log one `LogWoRCombat` error. OBSOLETE: the old load stays behind `wor.Debug.AllowTestAssetFallback` (default off, `CombatDebugAssetFallback`); remove the cvar and the four paths after Crown's PIE pass. | chore/B-118-debug-asset-fallbacks |
| 2026-10-27 | B-032: `UActionExecutor::ResolveSpellArrival` is the one per-arrival resolve for AOE, Instant and projectile spells (was three copies; projectile form: ordinal, close after last arrival, choke when one impact; one log line per arrival). Lumped tail retire is B-032b. | refactor/B-032-one-hit-path |
| 2026-10-27 | B-033 (move-only): the debug buttons / commands live in `Private/Debug/Combat/CombatOrchestratorDebug.cpp`; `UActionExecutor` is split over `ActionExecutor.cpp`, `ActionExecutorMontage.cpp` (fused-montage runner), `ActionExecutorCosts.cpp` (energy cost, charge bands, commit-time costs) and the private `ActionExecutorInternal.h` (shared helpers). Declarations unchanged. TODO: put the `ActionExecutorInternal.h` helpers in a namespace; trim the copied include lists (and `EngineUtils.h` / `IConsoleManager.h` now unused in `CombatOrchestrator.cpp`); the moved Reconcile comment predates B-032. | refactor/B-033-god-file-splits |
| 2026-10-27 | B-225: an Execution turn runs the turn-start step (effects + Broken Darkness overflow, Q-044d); a caster it kills, and every refused / malformed fire, end the turn through `OnActionCompleted`. | feature/B-225-effect-timing |
| 2026-11-02 | B-246 (A7, Q-246): `ACombatOrchestrator::FinishCombat` is the one combat-finish tail for the natural end, `ForceEndCombat` and the `StartCombat` re-entry: crystal destruction and repair on Victory / Defeat, owned-gear sync, TurnManager end, result broadcast, resource release. A forced end keeps its effects until after the result. | refactor/B-246-combat-finish |
| 2026-11-02 | B-284: `WoR.Combat.TurnStartOrder` (`TurnStartOrderSpec.cpp`, `Tests/TurnStartOrderRecorder.h`) pins the ET-17 turn-start order and ritual order. | chore/B-284-turn-start-order |
| 2026-11-02 | B-291: montage-less resolve. With `wor.Combat.InstantImpacts 1` (default 0), a skill with no montage lands each impact through `ResolveImpactFrame` (factored out of the Impact-notify loop), defended, and a montage-less spell fires `SpellRelease` at once; with 0 it waits for the defense failsafe as before. `wor.AI.ThinkDelayScale` (default 1) scales the AI think delay (0 = instant). Spec `WoR.Balance.Sim.OneFight`. | feature/B-291-headless-seams |
| 2026-11-03 | B-224: `EEncounterRank` gains `Elite` (appended after Boss; x1.5 HP through `TrialGate::ApplyEnemyRankHealth`); `EncounterRankSeverity` / `HarderEncounterRank` order Normal < Elite < Mini-boss < Boss (the arena's hardest-rank rule uses it); `FleeRules::CanFleeRank` allows Elite (Q-224). Unbuilt (cloud). | feature/B-224-combat-numbers |
| 2026-11-03 | B-224b (Q-224c): enemy HP by each team's own rank: `UEncounterData::BuildCaughtRoster` reports each fielded enemy's team, `GetMemberRank` (a mini-boss form alone is a mini-boss), `UTrialRunSubsystem::SetPendingEnemyRanks` / `GetPendingEnemyRank` across the level change, `ABattleGameMode` applies it per enemy; the fight's rank (`SetEncounterRank`) still rules fleeing. Built on the desktop. | feature/B-224b-rank-hp-per-team |
| 2026-11-03 | B-223 (D-102, Q-223): level drops. `OnCombatantDied` notes each defeated enemy's tier and its own rank (`SetEnemyRank`, from `ABattleGameMode` at spawn; `PendingLevelDropSources`); on Victory inside an active run `FinishCombat` rolls them (`TrialGate::RollLevelDrops`: a chance by tier, elite x2; a mini-boss / boss its tier's guaranteed levels), adds them to the run's waiting levels and fires `OnLevelDropsReady`. The player places them with `WoRLevelDrops::TryPlaceLevel` (placeholder `wor.UI.LevelDrop`; `wor.WorldStat.Print`). The per-kill pool and draft (`PendingWorldStatPool`, `OnWorldStatDraftReady`) are flagged OBSOLETE until PIE. | feature/B-223-level-drops |
| 2026-11-03 | B-223b (Q-223 changed by Crown): `FinishCombat` rolls each local party member's level drops from every defeated enemy (guaranteed levels to each member) into that character's unspent levels (`UTrialRunSubsystem::AddUnspentLevels(Key, …)`); `WoRLevelDrops::TryPlaceLevel` takes the member's own. Unbuilt (cloud). | feature/B-223b-personal-level-drops |
| 2026-11-03 | B-327 (D-120): `ABattleGameMode` gives `TrialGate::ApplyEnemyStrength` only the door's shares: the zone scales no stat (was ×1.75 HP and damage at tier 4); enemy HP = own × rank × Combat Tier. `AEnemyZone::GetTierStrengthMultiplier` OBSOLETE. `WoR.Trial.ZoneHealthOnce`, `WoR.Trial.EnemyZone`. | fix/B-327-zone-health-once |
| 2026-11-03 | B-325 (D-118): a defeated enemy's level-drop tier is its Combat Tier (`WoRCombatTier::GetCombatTier`) at death; `EnemyTier` is only the fallback. Unbuilt (cloud). | feature/B-325-combat-tier |
| 2026-11-03 | B-229: player inputs reach the server. `ACombatPlayerController::RequestMenuPick` / `RequestDefenseInput` run `HandleMenuPick` / `HandleDefenseInput` on authority and send `Server_SubmitMenuPick` / `Server_SubmitDefenseInput` from a client. `HandleMenuPick` checks `ControlsActor` (own pawn, owned actor, or any player-driven combatant until B-232, Q-229b), `IsActorsTurn` and `IsWaitingForAsyncAction`, then calls `SubmitActionAsync(FCombatPickRequest::ToAction())`; the infusion commit rides in the pick (Q-229). `UCombatCommandMenuSubsystem::SubmitConfirmedAction` goes through the local combat controller (straight to the orchestrator when there is none). Debug `wor.Net.PrintInputs`, `wor.Net.SendDefendPick`; spec `WoR.Coop.InputRouting`. Unbuilt (cloud). | feature/B-229-input-rpcs |
| 2026-11-04 | B-343 (D-135): only Guard and Dodge are bound on `ACombatPlayerController` (`OnDodge`; `ParryAction` / `DodgeRightAction` OBSOLETE); the one Dodge plays the left dodge montage (Q-343). Built on the desktop. | chore/B-343-guard-dodge-only |
| 2026-11-03 | B-342 (D-134, Q-342): three rows, no columns. Party members start in their chosen row (`FGridStartPreference::RowOnly`); `GetRowMoveRefusedReason` drops Q-180's taken-cell refusal (only a full row refuses); `UCombatGridSubsystem::MoveActorToRow` takes any free slot in the row (`FindFreeSlotInRow`); row effects front ×1.20 dealt and taken, back ×0.80 (`CombatGridConstants`, `// TODO: tune`). The column, `POSITIONS_PER_TEAM`, `FGridStartPreference::Cell` and `FPartyMember::PreferredColumn` flagged OBSOLETE. Spec `WoR.Combat.RowEffect`. UNBUILT (cloud). | feature/B-342-three-rows |
| 2026-11-04 | B-342 built and tested on the desktop; merged into dev. | feature/B-342-three-rows |
| 2026-11-04 | B-362 (D-155, Q-155, Q-155b), UNBUILT: losing a fight. `ABattleGameMode::HandleCombatEnd` applies a wipe on Defeat (`WoRDefeat::ApplyWipe`: counts it on the run, takes run pillar points, revives the party); `ReturnToTrial` leaves for the hub when the run is over (3 main-boss losses or 5 wipes, `DefeatRules`); counters saved in `FSavedRun` (save v18). Replaces B-072. | feature/B-362-losing-a-fight |
| 2026-11-04 | B-362 built and tested on the desktop; a wipe saves at once; the run-ending exit runs once; merged into dev. | feature/B-362-losing-a-fight |
| 2026-11-04 | B-362b (D-160, Q-362b): a wipe drops the local wallet's run balance (`WoRDefeat::DropPrisms`) into one drop on `UTrialRunSubsystem` keyed to the fight's map teams, instead of taking pillar points; the victory branch calls `WoRDefeat::RecoverPrisms` (a fight from that team returns it); a second wipe loses the earlier drop; saved in `FSavedRun` (save v19). | feature/B-362b-wipe-drops-prisms |
| 2026-11-04 | B-362c (D-160 changed, Q-362c): the drop is a pickup, one path. `UTrialRunSubsystem::EnterEncounter` records the leader's trial-map spot; `DropPrisms` keeps it; on the trial level's load (`OnWorldInitializedActors`, server) `APrismDropPickup::PlaceForRun` places the one pickup (the first PlayerStart when the fight had no map spot); walking into it or interact calls `WoRDefeat::PickUpDrop` (saved at once). The victory branch no longer calls `RecoverPrisms` (OBSOLETE, with `TakeDropIfPendingFight`); save v20 keeps the spot. | feature/B-362c-prism-pickup |
| 2026-11-07 | **B-369 Impact visuals by outcome (Q-369, Q-369b).** `ImpactVisuals` (`Combat/Presentation/`): `OutcomeFor` and `Choose` (skill Impact entry → element → generic; Guard spark; Dodge whiff; Perfect Guard left to `UDefenseSystem`; a spell arrival adds nothing to its hit). `ApplyOneImpact` spawns it per impact (Dodge before its early return, the rest after `ApplyHit`, context read first). Defaults on the target's `UCosmeticsData`. Unbuilt (cloud pre-write). | feature/B-369-impact-vfx-outcome-cloud |
| 2026-11-08 | B-235 part 1 (D-160 co-op): per-player Prism drops. `UTrialRunSubsystem::OtherPlayerDrops` beside the saved local drop; `WoRDefeat::ApplyWipe` drops every player's wallet; `PickUpDropFor` gives the pawn's player their own; `APrismDropPickup` stays while any drop is left. The rest of B-235 is B-235b. Unbuilt (cloud pre-write). | feature/B-235-personal-prism-drops-cloud |
| 2026-11-08 | B-235b part 1: `AWoRPlayerState::Client_ShowFeatureMessage` (a pickup message on the picker's screen); `WoRDefeat::GetPresentDroppedPrisms` (only present players keep the Prism pickup up). Rewards: B-235c. | `feature/B-235b-personal-rewards-cloud` (in dev) |
| 2026-11-08 | B-235c part 1 (D-103): chests per player (`ATrialMapFeature::GetFeatureIdFor`, per-player seed and record), `ShowMessageTo`; a client's map-feature press goes to the host (`AWoRPlayerState::ServerInteractFeature`, `IsWithinReach`). Also fixed: `ATrialMapFeature::ShowMessage` public (B-235b called it). Rest: B-235d. | `feature/B-235c-instanced-chests-cloud` (in dev) |
| 2026-11-09 | B-170c (Q-170b, Q-170c, Q-170c2): several actions per turn behind `wor.Turns.ActionPips` ("Action pips" above): fight-start bank, per-turn regain, the 0-actions skip, `PayActionCost` / `GetActionCostRefusedReason`, `OnActionCompleted` asks again until 0 / End Turn (`EActionType::EndTurn`) / Defend, ritual arming keeps the turn, AI one action a turn until B-170f; `GetTurnSpendsString`. | `feature/B-170c-multi-action-turns-cloud` (UNBUILT) |
| 2026-11-09 | B-170c built and merged into dev (full suite green). A refused Flee is checked before the action cost is paid, so it spends and records nothing. | `feature/B-170c-multi-action-turns` |
| 2026-11-09 | B-170d: `BeginTurnActions` step (2) lands the holder's waiting action changes (`UCharacterDataComponent::ApplyWaitingActionChanges`) after the regain and before the 0-action check; Emerald (`UItemExecutor::ExecuteBonusTurnEffect`) in an action-pips fight skips an enemy's next turn (S: two) and gives yourself or an ally actions by tier (`EMERALD_ALLY_*`, may pass Max). Spec `WoR.Combat.ActionEffects` (turn-start order cases). | `feature/B-170d-action-effects-cloud` (UNBUILT) |
| 2026-11-09 | B-173 (D-089 changed): `ProcessStartOfTurnEffects` ends with `TurnStartEnergy::Apply` (a share of Max EP through `ServerGainEnergy`'s gates; `Combat/Mechanics/TurnStartEnergy`, debug `wor.Energy.Print`, spec `WoR.Energy.TurnStart`) | `feature/B-173-turn-start-energy` (in dev, built 2026-11-12) |
| 2026-11-09 | B-394 (D-170, Q-394): one cast visual resolver, `CastVisuals` (`Combat/Presentation/CastVisuals.h`): attacks, abilities and weapon-crystal spells play `UWeaponData::CastVFX`; adapter, innate and evolution spells the adapter type's default (`UImpactVisualDefaults::AdapterCastVFX`, Ring with no adapter); a Generic wearing both follows `GenericCastVFXPreference`; unauthored sources and spell items play the skill's own muzzle. `SpawnProjectileActor` (muzzle) and `SpawnVFXArrayEntry` (Muzzle role) ask it. Debug `wor.VFX.PrintCastSource`; spec `WoR.Presentation.CastVisuals` | `feature/B-394-cast-vfx-source` (in dev, built 2026-11-12) |
| 2026-11-09 | **B-393 Landing a parry (D-170 corrected, Q-393).** `ParryVisuals` (`Combat/Presentation/`): `Resolve` (the weapon guard's spark, none for unarmed or a Perfect Guard; the guard's parry-effect cosmetic, `UCosmeticsData::WeaponGuardParryEffectVFX` / `UnarmedGuardParryEffectVFX`, tinted `CoreColor` / `EdgeColor` by the weapon crystal (weapon guard only) or the character's magic, the member's `EParryElementPriority` picking; no element, no effect), `GatherInputs`, `SpawnForLandedParry` (sent to clients). `ImpactVisuals::SpawnForImpact` hands Guard / Perfect Guard to it; `Choose` unchanged. The unarmed guard no longer sparks. Spec `WoR.Presentation.ParryVisuals`. Unbuilt (cloud pre-write). | feature/B-393-parry-vfx (in dev, built 2026-11-12) |
| 2026-11-15 | **B-503s The parry follows the field pick (D-218, Q-503s C).** `ParryVisuals::ApplyFieldPick`: a swing pick guards with the weapon in the option's element (plain: the spark only), a pulse pick guards unarmed in its element (`FParryVisualInputs::bIce` tints Ice). `GatherInputs` applies it when `ULoadoutComponent::GetFieldAttackPick` has one; `GetGuardStyle` reads the pick first. Never picked (AI seats): the guard and priority settings. Spec `WoR.Presentation.ParryVisuals`. | feature/B-503s-wheel-pick-active-parry |
| 2026-11-09 | B-170f (Q-170f2): `CanContinueTurn` no longer stops an AI-played turn after one action; the AI is asked again and spends or banks itself (`UAIDecisionManager`, AISystem.md). A Void-broken turn stays one action. | `feature/B-170f-ai-actions-cloud` (UNBUILT) |
| 2026-11-09 | B-032d (Q-032d): per-impact defense for every spell shape behind `wor.Combat.PerImpactDefense` (default 1). `SpellImpactPlan` (new: impacts per target = arrivals summed over the cast entries, `ImpactBaseSlice`, `wor.Combat.PrintSpellImpacts`); the shape gate in `ExecuteSpellAsync` re-opens every offensive spell's windows count-based (B-032's one-entry HitCount-1 path unchanged); `UActionExecutor::ApplyRemainingImpacts` lands a count-based window's leftover impacts one by one at its close (failsafe, timeout, reconcile) instead of the lumped tail; `ReconcileDefenseWindowsAtAnimationEnd` / `LandFallbackImpacts` land an ability's un-notified impacts at Skill-end through `RouteImpactFrame`; `OnAsyncActionTimeout` iterates a copy; a montage-less spell dispatches every cast entry. Spec `WoR.Combat.PerImpactDefense`. Unbuilt (cloud pre-write). | `feature/B-032d-per-impact-defense-cloud` (UNBUILT) |
| 2026-11-12 | B-032d built on the desktop (`feature/B-032d-per-impact-defense`): docs-only merge conflicts; full suite 1846/0, `WoR.Combat+Turns+Defense` 347/0 after the review fix; wor-reviewer no must-fix. Review fix: `OnActionAnimationEnded` (Skill) compares the action serial after `ReconcileDefenseWindowsAtAnimationEnd`, so a fallback impact that finishes the action can't queue a Return leg on the next one. | `feature/B-032d-per-impact-defense` |
| 2026-11-14 | B-032b: the lumped spell defense path is deleted. `ApplyDamageAfterDefense` always lands the window's remaining impacts one by one (`ApplyRemainingImpacts`), so a support spell of several hits (timer close) lands them at the close; `wor.Combat.PerImpactDefense` and `SpellImpactPlan::IsPerImpactDefenseOn` are gone (`GetPlanString` lost its flag), as are `ApplyOneImpact`'s `bDamageIsPerImpact`, the projectile orphan window, `EnsureResultResolved` and `ProcessMultiHit`. Full suite 2019/0. | refactor/B-032b-lumped-path-delete |
| 2026-11-14 | B-165: the old sync router `SubmitAction` and the legacy `ACombatOrchestratorTestActor` (its last caller) are deleted (D-204 waiver; no Blueprint node, the two test Blueprints deleted first). `SubmitActionAsync` is the only way in; `WoR.Combat.OrchestratorActions` covers what the actor tested. | chore/B-165-delete-submit-action-2 |
| 2026-11-14 | B-453e (D-190, Q-453e): "AI finishes my turn when I idle". With `FSavedSettings::bAIFinishesIdleTurn` on, a player's action request starts an idle clock (`GetIdleTurnSeconds`, 30 s); a submitted action stops it, `NoteTurnActivity` (the battle menu's selections, Back, target cycling) restarts it; when it runs out the menu closes and `AIDecisionManager` decides this and the turn's later actions (`IsAIFinishingIdleTurn`), until the next turn starts. Only in a game with no guests (TODO: co-op activity) | `feature/B-453e-ai-finishes-idle-turn-cloud` |
| 2026-11-23 | B-588 (D-263, PA-32): a row move goes to any row. `GetMoveToRowRefusedReason` / `TryMoveToRow(Actor, Row)`: free, once per turn (`bRowMoveUsedThisTurn`), refused with no fight, off-turn, stunned, after the turn's move, for the row the actor is in, or a full row. The shared refusals are `GetRowMoveTurnRefusal`; the one-row `TryMoveRow` (OBSOLETE until PIE) now calls `TryMoveToRow`, so both share the one move. Push and pull unchanged. The server runs a client's `ECombatFreeCommand::MoveToFront / MoveToMiddle / MoveToBack` (`ACombatPlayerController::ApplyFreeCommand`). Specs in `WoR.Combat.RowMove` | `feature/B-588-position` |
| 2026-11-24 | Weapon trail (Crown): `WeaponTrail` (`Combat/Presentation/WeaponTrail.h`). One universal trail for every weapon but bows, guns and shields (`WeaponTrail::HasTrail`): one empty soft slot `WeaponTrailVFX` on `UImpactVisualDefaults`, plus `PlainTrailColor` and `TrailWindUpSeconds`. Plays in a `Weapon Trail` anim notify state (`UWeaponTrailWindow`); an attack or weapon skill montage without one gets timers from the first Impact minus the wind-up to the last Impact (`ScheduleFallback`, from `PlaySkillStep`; start timer kept with the telegraph timers). Ribbon ends: `TrailStart` / `TrailEnd` sockets, else the mesh's long axis, passed as user vectors in the mesh's local space; tint `ElementColor` from the running action's infusion element (plain for none, Physical, Raw). Known limit: the fallback runs on the server only and clients tint plain. Debug `wor.Debug.WeaponTrail [Element] [Actor]`; spec `WoR.Presentation.WeaponTrail`. Impact VFX unchanged. The fallback's play-rate floor is `FCombatCameraRules::MinPlayRate`. | `feature/weapon-glow-trail` |
| 2026-11-24 | Trail level (Crown): the trail's tint is brightened by the running action's infusion level (`WeaponTrail::GetInfusedLevel`, the higher of spell and ability level; `TintFor`) from the same `InfusionLevelVisuals` table as the glows. | feature/weapon-glow-trail |
| 2026-11-25 | B-619 (D-273): `EffectTint` (`Combat/Presentation/EffectTint.h`) sets the SoftTofu packs' `User.Color_` vector for a real element (not None or Generic, `ParryVisuals::IsColouringElement`), so the plain look stays as authored. `ASkillProjectile::ApplyElementColors` (muzzle, flight, hit) and `SpawnVFXArrayEntry` set it; `FCosmeticVFX::bSoftTofuColour` sends it to co-op clients (from CoreColor). The spell-only tint sites (support, ground, instant, muzzle in ActionExecutor.cpp) are unchanged. | `feature/B-619-softtofu-color-tint` |
| 2026-11-25 | B-618 (Q-618) skill sounds: `FSkillSFXEntry` (`Skills/Definitions/SkillSFXEntry.h`: label, Notify or Impact role, soft `USoundBase`, attach and socket, volume, pitch) and `USkillDataBase::SFXArray`, index-ordered like `VFXArray`. The runner's SFX notify plays Notify entry `Index` at its attach point (socket-attached for CasterSocket); `ImpactVisuals::SpawnForImpact` plays the Impact entries on a Hit or Crit (`SkillSounds::ChooseImpactSounds`, `Combat/Presentation/SkillSounds.h`). `wor.SkillSFX.Log`; `PrintSkillData` lists the sounds. TODO: sounds are not sent to co-op clients yet. | `feature/B-618-skill-sounds` |
| 2026-11-25 | B-611 (Q-611) practice fight: `UTrialRunSubsystem::EnterPracticeEncounter` (hub's `AHubTrainingDummy`, `wor.Hub.TrainingDummy`) sets `bPracticeFight` and travels to `PracticeLevel` against `PracticeDummy` (DefaultGame.ini). `ABattleGameMode` marks every fighter `bCannotFall` (CheckDeath refills HP) and the dummy `bTrainingDummy` (`WoRPractice::MarkFighter`); `RequestActionFromActor` passes a dummy's turn next tick. In practice `FinishCombat` skips destruction, repair, payout, form meters and the loadout write-back; `BeginFlee` takes no Gold and the Flee row reads End practice; `ComputeCastWear` is 0; `ExecuteItem` keeps the use; `HandleCombatEnd` goes straight to `ExitEncounter`, which doesn't save. The return stand moved from `ATrialGameMode` up to `AWoRGameModeBase::RestartPlayer`, so the hub takes it too. `EndAbandonedPractice` clears a practice left by quitting. Known: a co-op guest can't start one and sees Flee, not End practice (the flag is the host's). Spec `WoR.Hub.PracticeFight` | `feature/B-611-training-dummy` |
| 2026-11-30 | B-663: `StartCombat` preloads the fight's effects (`WoRFightEffects::GatherPaths` / `Preload`, `Combat/Presentation/FightEffectPreload.h`) after granting loadout skills, only with a game viewport; `FightEffectsHandle` holds them for the fight and `ReleaseCombatResources` releases it. Log `[FightEffects] N of M effect(s) loaded and warmed in T ms`. Spec `WoR.Combat.FightEffects`. | `feature/B-663-preload-fight-effects` |
| 2026-11-30 | B-663b: the fight effect preload no longer waits for Niagara compiles in its load callback (one 796 ms frame). `WoRFightEffects` warms one system per frame on a core ticker: in the editor it starts a deferred compile with `PollForCompilationComplete(true)` (no wait; the engine's `PollSystemCompilations` finishes it), then `PrecacheAssetPSOs`; cooked builds warm all at once. The `[FightEffects]` line names what is still compiling. | `fix/B-663b-no-blocking-compile` |
| 2026-12-01 | S-12: `UActionExecutor::ClearPendingSpellData` unbinds the spell notify, and `ExecuteSpellAsync` clears a stale pending spell before binding (a cast with no `SkillMontage`, or a cut chain, never reached `FinishMontageChain`; the next cast's `AddDynamic` ensure froze the editor 4.5 s). Spec `WoR.Combat.SpellNotifyBind`. | `fix/S-12-boss-transition` |
| 2026-12-01 | S-26 (D-292): a Refractor's turn-start EP refill is 20% of MaxEP (`CombatConstants::REFRACTOR_TURN_START_EP_SHARE_OF_MAX`, TODO tune), others 10%, through `TurnStartEnergy::GetShareOfMax`; `wor.Energy.Print` prints the holder's own share. Spec `WoR.Energy.TurnStart` | feature/S-26-refractor-energy |
| 2026-12-01 | S-41: defense windows log at Log level (`LogWoRCombat`): `Window #N open` (attacker, defender, count-based failsafe or close timer and its length, game time), `Window timer fired`, `Window #N closed (<reason>)` with the reason (by the action, reopened, failsafe timer, window timer), the game and wall-clock seconds open and whether its timer was still running (`UDefenseSystem::CloseWindow`, `FDefenseState::WindowId` / `WindowOpenRealTime`); `ExecuteSpellAsync` logs each per-impact reopen. The failsafe runs on the game clock, so a slowed game clock (an unfocused, throttled editor) shows as 8 s game against more real seconds. Spec `WoR.Defense.Failsafe` | fix/S-41-defense-failsafe |
| 2026-12-06 | S-80: (b) `ExecuteSpellAsync` no longer closes and reopens a spell target's window to make it close per impact; `UDefenseSystem::MakeWindowCountBased` switches the open window in place (failsafe re-armed), so one `OnDefenseWindowOpened` per target per cast and buffered presses survive (`bReopeningSpellWindows` removed). (a) With `wor.Combat.InstantImpacts` 0 a montage-less skill no longer waits for the 8 s failsafe and lands undefended: `ScheduleMontagelessResolve` cues the defense and calls `FinishMontagelessAction` (the instant path's resolve) after `MONTAGELESS_RESOLVE_SECONDS` (1 s, TODO tune). Specs `WoR.Combat.PerImpactDefense` (S-80). | fix/S-80-guard-windows |
| 2026-12-06 | S-84: `USkillDataBase::PostLoad` reads an out-of-range `TargetType` (saved under a retired name, e.g. Tidal Wave's `AllEnemies`) as Enemy and warns to re-save. The count-based window's close lines (`UDefenseSystem::CloseWindow`, `UActionExecutor` defense resolved) say each landed hit used its own guard and their damage reaches only hits not landed; `ScheduleMontagelessResolve`'s line names the stand-in swing | `fix/S-84-baseline-fixes` |
| 2026-12-07 | S-85b: `UEncounterComponent::HandleOverlap` logs (Log) every reason a player pawn's overlap starts no fight: not a player character, its window already open, another encounter's window open (`FindAnotherOpenWindow`, was `IsAnotherWindowOpen`), the Prism pile's hold, or the trial refusing the fight; for the post-wipe field where nothing engaged. | `fix/S-85b-wipe-encounters` |
| 2026-12-07 | S-92: the fight preload (`WoRFightEffects::GatherPaths`) also reads each skill's RitualCastMontage, SkillMontage and ReturnMontage notifies: a `UCombatNotify`'s Telegraph VFX (the arm tell, 189 ms on first use) and any Niagara system a notify holds. The opening passes the first Boss or MiniBoss-rank enemy to the camera for the code entrance. | fix/S-92-miniboss-entrance-and-fixes |
| 2026-12-07 | S-91: `ACombatOrchestrator::FindCurrent(World)`, the orchestrator whose fight is in progress, else the first. The turn cap, Broken Darkness, the scaling / damage-math / orchestrator debug commands and the battle HUD (state binding, Intel view and subject) use it instead of the first orchestrator in the world. | fix/S-91-orchestrator-lookup-and-boss-length |
| 2026-12-07 | S-99: a Cast notify uses the pending spell's targets, size and damage only when its cast is that spell (`PendingSpellCaster` and `PendingSpellData` match); an ability's Cast entry (Force Strike) falls back to its own action's targets, so a spell that never reached its animation end (an enemy's spell at our BD Spirit) no longer aims the next ability's projectile at an ally. Logs `[Runner] ... ignores ... stale spell targets`. | `fix/S-99-spirit-ep-defense-cue` |
| 2026-12-07 | S-112 (Crown: the projectile doesn't come out of the character's hand): every projectile started at the caster's capsule centre. `ASkillProjectile::GetLaunchOrigin` (read in `InitializeCommon`, i.e. when the Cast notify spawns it, so it follows the animation) takes a socket from `ChooseLaunchSocket`: the skill's Muzzle-role VFX entry on a caster socket (where its cast flash plays; `FSkillCastEntry` has no socket of its own), else `DEFAULT_LAUNCH_SOCKET` (`hand_r`), of those the mesh has; else the capsule centre. `FCosmeticProjectileLaunch` carries `Origin` / `bHasOrigin`, so the client copy leaves from the same spot; the defence cue's flight time is measured from it. Specs `WoR.Combat.SkillProjectile` (S-112), `WoR.Net.Presentation` (the copy's origin). | `fix/S-112-projectile-from-hand` |
| 2026-12-07 | S-114 (Crown: two front-row enemies in columns A and B, the Ember (a Caster, Back row via `GetPlaceholderEnemyStartRow`) right behind B, column C empty: "two enemies on column B"). `UCombatGridSubsystem::AssignTeamWithPreferences` now auto-places a team's unplaced actors front row first (`CombatGridStart::FRONT_TO_BACK`, a stable sort). Each actor takes, centre-out, a free cell in its row whose column has no teammate in any row in front of it, and stands behind someone only when no such column is free (Verbose log). Chosen formation cells are still placed first and kept; rows and their modifiers are unchanged. With `MAX_TEAM_SIZE` 3 the stacking fallback only happens when chosen cells already fill the columns in front. The same applies to the party's auto-placed members: next to a chosen Front/Centre, an unset member takes Middle/Left, not Middle/Centre. The clear-column search stays within the actor's own row before the other rows are tried, so rows win over columns. Spec `WoR.Grid.FormationStart` (S-114). | `fix/S-114-back-row-free-column` |
| 2026-12-07 | S-115 (Crown: skills with no approach of their own swing mid-hop; LateralCut and OverheadChop strike ~0.2 s in). `USkillDataBase::ApproachMontage` (optional, a hard ref like its neighbours): the chain is now [RitualCastMontage] → [ApproachMontage] → SkillMontage → [ReturnMontage] (`EMontagePhase::Approach`). `PlayApproachStep` gives the approach clip the warp burst and hop stretch to the strike point (same warp target and ExecutionRange); `PlaySkillStep`, when the approach ran, pins the warp target where the actor stands and plays with no burst, so the strike lands in place. Null = SkillMontage carries the approach exactly as before. The approach clip's own Impact / Cast notifies are ignored (runner, defence cue scan, notify validator); its VFX / SFX still play and are preloaded. An interrupt during the approach closes the chain and the S-107 home dash brings the attacker back. Specs `WoR.Combat.FallenAttackerHome` (S-115). | `feature/S-115-approach-montage` |
| 2026-12-07 | S-117 (Crown, the E33 turn shot: the enemy not straight in front of the hero, open ground between). `UCombatGridSubsystem::CalculateWorldPosition` turns every enemy cell around the arena centre by `CombatGridConstants::ENEMY_GRID_YAW_DEGREES` (15, TODO tune) toward the party's left; `PlaceActorAtGridPosition` turns enemies by `ENEMY_FACING_YAW_DEGREES` so each still faces the party. The party's cells, rows, columns (S-114) and the strike points (measured from the placed actors) are unchanged. Spec `WoR.Grid.FormationStart` (S-117). | `feature/S-117-enemy-grid-yaw` |
| 2026-12-07 | S-118 (Crown: show every defence attempt): `ResolveImpactDefense` reports each impact's result through `UDefenseSystem::ReportImpactAttempt` (`ClassifyAttempt`: Perfect Guard / Guard / Dodge / Too early / No defence). An undefended impact waits `DEFENSE_TOO_LATE_SECONDS` (0.15, TODO tune) for a late press (`TakeLatePress` in `SubmitDefenseInput`: Too late, the hit still landed, the press is used up), else ends as No defence (its timer, the next impact, a later press). `MatchAndConsumeInput` uses up presses before an impact's window (Too early). One log line per impact; `OnDefenseAttemptResolved` (Defender, Attacker, Result, ImpactIndex, TimingSeconds). `GetActiveDefenderForLocalPlayer` also returns a player defender with a miss waiting, so a press just after the last hit (window closed) still counts as Too late. Spec `WoR.Defense.Attempt`; `WoR.Defense.Match` judged in time order. | `feature/S-118-defence-attempt-feedback` |
| 2026-12-08 | S-126: `EffectTint::SetSoftTofuColour` also sets `User.Color` (a LinearColor) when the system exposes it (`HasUserColour`): `NS_Slash_Stylized`, the Lateral Cut Wave trail, has only that colour, so it kept its authored look. A system without `User.Color` is left as it is. Spec `WoR.Presentation.EffectTint` (S-126). | `fix/S-126-user-color-tint` |
| 2026-12-08 | S-128: `FPendingDefenseContext::bLandsOnArrival`, set per target by a Projectile cast entry (`DispatchSpellCast`) when the skill's projectile arrivals cover its expected impacts (more hits than projectiles still close at the animation end, not the 10 s action timeout), keeps any window a projectile lands on open past the animation end (`ReconcileCountBasedDefenseWindows`), not only a spell's: a weapon ability's projectile (OverheadChopShockwave) closed at the swing's end and landed early through `ApplyRemainingImpacts`, with no word. Its arrival resolves it with its word (`ResolveSpellArrival` -> `ResolveImpactDefense` -> `ReportImpactAttempt`). `ApplyRemainingImpacts` also reports each close-landed impact of a count-based window (failsafe, no Impact notify) from the close's outcome; a support spell's timer-close hits report none. Spec `WoR.Combat.PerImpactDefense` (S-128). | `fix/S-128-weapon-projectile-window` |
| 2026-12-08 | S-132b (Q-S132): `UDefenseSystem::MatchAndConsumeInput` gives each impact one attempt: the first press in its window decides (was the latest) and the other presses in it are used up with it; any unconsumed press before the window makes the impact Too early even with a press inside (mashing loses the hit). The S-118 keep rule (Too early for a Hard hit, inside the Easy window: kept) stays. Window sizes unchanged. Specs `WoR.Defense.Match`; the S-80 montageless specs press once on the guard cue. | `fix/S-132-defence-feel` |
| 2026-12-08 | S-136 (Q-S136): (a) `ResolveImpactDefense` stops a Too early press's guard/dodge pose at the impact so the hit reaction plays; (c) `PlayApproachStep` cues the skill leg's hits nearer its start than `DEFENSE_ICON_LEAD_SECONDS` during the dash (`SkillCuesGivenUntil` stops the skill leg cueing them again), so CrossCut's 0.03 s first hit gets the full lead; (b) no code change: the after-hit grace is never reached in play (ED-35 reworded). Spec `WoR.Combat.DefenseCueLead`. | `fix/S-136-defence-polish` |
| 2026-12-08 | S-139: a wind-up's arm turn (`TryArmDeferredActivation`) waited for its ritual clip's end even when no end could come: no `UCombatAnimInstance` (the headless balance sim's pawns) or a clip `Montage_Play` refused (`CombatAnimInstance::PlayActionMontage` sends no end then). The Breaker's HeavyStrike stalled 3 of 10 trial-sim T2 fights. The arm now waits only with a combat anim and a clip that is playing; else it finishes at once (warning). `UActionExecutor::GetWaitString` (debug) is printed on a sim stall. Spec `WoR.Combat.DeferredArm` covers the no-anim case; the refused-clip case has no headless test. Trial sim after: 2/0, no stalls. | `fix/S-139-heavystrike-sim-stall` |
