# Combat Character

## Overview

`ACombatCharacter` is the C++ base for every combat-capable character. It exists
for one reason: to **natively create the combat component stack** so those
components exist earlier in the spawn lifecycle than Blueprint-authored ones can.

It holds no logic of its own — no `BeginPlay`, no tick, no state. It is a
constructor and ten component pointers. Behaviour lives in the components.

Chain: `ACharacter` → `ACombatCharacter` → `BP_TestCharacterBase` → the character
and enemy Blueprints (`BP_CombatCharacter_*`, `BP_EnemyBase` →
`BP_Enemy_Generic`).

## Why native components

Blueprint-panel components live in the Blueprint's **SimpleConstructionScript
(SCS)** and are not instantiated until `FinishSpawningActor` runs the construction
script. `ABattleGameMode::SpawnCombatant` deliberately spawns deferred:

```
SpawnActorDeferred  →  assign CharacterData  →  FinishSpawningActor
```

The asset must be assigned in that middle window so
`UCharacterDataComponent::BeginPlay` runs its init cascade against the *right*
asset rather than the Blueprint default. An SCS component does not exist there —
`FindComponentByClass` returns null — which is exactly the bug that aborted every
battle before T-C1a (see the `BattleGameMode` abort path).

Native components also give lifecycle guarantees, typed C++ access without a
lookup, and a Components panel that isn't cluttered with gameplay plumbing.

## Architecture

### Native component stack (constructor order)

| # | Member | Class |
|---|--------|-------|
| 1 | `CharacterDataComponent` | `UCharacterDataComponent` |
| 2 | `WeaponMeshComponent` | `UWeaponMeshComponent` |
| 3 | `CurrencyComponent` | `UCurrencyComponent` |
| 4 | `InventoryComponent` | `UInventoryComponent` |
| 5 | `CrystalInventoryComponent` | `UCrystalInventoryComponent` |
| 6 | `EvolutionInventoryComponent` | `UEvolutionInventoryComponent` |
| 7 | `InfusionVFXComponent` | `UInfusionVFXComponent` |
| 8 | `LoadoutComponent` | `ULoadoutComponent` |
| 9 | `BrokenDarknessComponent` | `UBrokenDarknessManager` |
| 10 | `BattleConfigComponent` | `UBattleConfigComponent` |

All are `UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")`
`TObjectPtr<>` members.

`UBrokenDarknessManager` is present on **every** combat character, inert unless the
owner is BD — all its behaviour gates on `bIsFlipped`, seeded from
`CharacterData->bBrokenDarknessInnate`. A uniform contract was chosen over a
conditionally-present component.

`UBattleConfigComponent` holds runtime battle context (grid position, owning party,
team index, display context) — set by `ABattleGameMode` at spawn time. Unlike the
rest of the stack it has **no cascade dependency**: it reads nothing from its
siblings at init, so it appends last and its ordering is free (Arc 1 of the
Encounter Composition System). See `docs/Architecture/PartySystem.md`.

### Still on the BP SCS (deliberately)

- `hubCamera` (`UCameraComponent`), `hubSpringArm` (`USpringArmComponent`) — engine
  components, hub-navigation concern
- `elementColorDebug` (`UElementColorDebugComponent`) — debug-only affordance

`characterMovement`, `capsuleComponent`, and `mesh` come natively from `ACharacter`.

## ⚠️ Constructor order matters

Component `BeginPlay` runs in **registration order**: native components before SCS
components, and among natives in **constructor-declaration order**.

**`CharacterDataComponent` must stay first.** Its `BeginPlay` runs the init
cascade — inventory init, loadout init, world-stat seed, pool recompute, HP/EP
seed, born-BD flag — that seeds the state every other component reads. Each new
promotion appends *after* the previous one; nothing is inserted above it.

Two concrete hazards this ordering protects, both found during the promotion arc:

- **`ULoadoutComponent::BeginPlay`** calls `EnsureDefaultLoadout()`, which injects a
  `"Default"` loadout when `SavedLoadouts` is empty. If Loadout ran before the
  cascade populated loadouts, it would inject a spurious one built from a stale
  `CharacterClass`.
- **`UBrokenDarknessManager`** read a flag the cascade seeds — see below.

**Lookup itself is order-safe.** Every component (native *and* SCS) is registered
before *any* `BeginPlay` runs, so `FindComponentByClass` succeeds regardless of
order. Only *reads of initialized state* are order-sensitive. That is why
`UInfusionVFXComponent`, whose `BeginPlay` caches CharacterData / Loadout /
WeaponMesh pointers, could be promoted ahead of Loadout safely.

### The `InitializeBornBrokenDarkness()` hook

UE does **not** contractually guarantee component `BeginPlay` order, and promotion
silently changes it. Rather than leave the born-BD flip depending on that,
`UBrokenDarknessManager` exposes an explicit entry point:

```cpp
void UBrokenDarknessManager::InitializeBornBrokenDarkness()
```

Called from `UCharacterDataComponent::BeginPlay`, inside the `if (CharacterData)`
block, immediately after the born-BD flag is seeded — the first moment
`IsBrokenDarkness()` is meaningful. Idempotent (guards on `!bIsFlipped`), so it
composes safely with `TriggerTransformation()`, which handles runtime breaks and
guards the same flag.

The `OnEPChanged` binding **stays** in `UBrokenDarknessManager::BeginPlay`: it needs
only the component to exist, not any seeded state, so it is order-independent —
and keeping it there means an owner with null `CharacterData` (whose cascade never
runs) still gets its overload wiring.

This is the pattern to copy for any future component whose init depends on cascade
state: **an explicit call from the cascade, not an ordering assumption.** The
failure mode it replaces was silent — no error, no log, and only on born-BD
characters.

## AI Possession

`ACombatCharacter` sets, in its constructor:

```cpp
AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
AIControllerClass = ACombatAIController::StaticClass();
```

So **every** combat character auto-spawns an `ACombatAIController` when it finishes
spawning — placed enemies and battle-stage spawns alike. This makes engine
possession the authority on "who is driving this pawn": `IsPlayerControlled()` /
`IsBotControlled()` now answer truthfully, replacing the old asset-level
`bIsAIControlled` flag (see `ECharacterOrigin`, which now carries *identity* while
possession carries *control*).

`ACombatAIController` is a bare, behaviourless `AAIController` subclass — combat
decisions still live in `UAIDecisionManager`, which drives pawns directly and never
consults the controller. Its one job beyond hosting possession:

```cpp
void ACombatAIController::OnUnPossess()   // → Super, then Destroy()
```

**It self-destroys when displaced.** This is the single mechanism that reaps both
orphan sources:

- **Displacement** — `ABattleGameMode` has PC0 possess `LocalParty[0]`;
  `AController::OnPossess` unpossesses the incumbent AI controller first, which then
  reaps itself.
- **Login-time orphan** — `AGameModeBase` spawns PC0 a default pawn from
  `DefaultPawnClass` at login; that pawn auto-possesses an AI controller in
  `PostInitializeComponents` (before PC0 has possessed anything), and PC0 then
  displaces it. This orphan is unreachable from any GameMode hook, so a GameMode-side
  fix could not catch it — the controller reaping itself does.

All four project GameModes use an `ACombatCharacter` as `DefaultPawnClass`, so all
four leaked one controller per level load before this. Handling it on the controller
covers every GameMode, present and future, with no per-site work and no BP
reparenting.

⚠️ Forecloses one thing: an AI controller can no longer outlive its pawn to
re-possess a respawn. Not a current use case (`UAIDecisionManager` never holds a
controller), but a respawn feature would need to revisit it.

## Integration Points

- `ABattleGameMode::SpawnCombatant` — the deferred-spawn path this class exists to
  serve; assigns `CharacterData` between `SpawnActorDeferred` and `FinishSpawning`.
- `UCharacterDataComponent::BeginPlay` — the init cascade; calls into
  `UInventoryComponent`, `ULoadoutComponent`, and `UBrokenDarknessManager`.
- All consumers reach these components via `GetOwner()->FindComponentByClass<>()`,
  which is agnostic to native-vs-SCS origin. **No consumer needed changing when
  these were promoted.**

## Known Limitations / TODOs

- Per-instance component overrides on *placed* pawns were keyed to the old SCS
  nodes and do not survive promotion. Every captured default across all 9 BPs was
  already at its C++ default, so nothing was lost — but placed instances are worth
  re-checking after any future promotion.
- `UWeaponMeshComponent` is the only component in the stack that ticks
  (`bCanEverTick = true`, `TickInterval = 0.1f`), which sits awkwardly against the
  project's event-driven / avoid-Tick rule. Not addressed here.
- `hubCamera` / `hubSpringArm` remain SCS. If hub navigation ever needs the same
  lifecycle guarantees, they are the next candidates.

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-07-20 | Initial documentation. Records the Combat Component C++ Promotion arc: 8 components promoted off the BP SCS onto `ACombatCharacter` (WeaponMesh, Currency, Inventory, CrystalInventory, EvolutionInventory, InfusionVFX, Loadout, BrokenDarkness), joining `CharacterDataComponent` from T-C1a. Adds the `InitializeBornBrokenDarkness()` cascade hook replacing BeginPlay-order dependence. Every captured SCS default across all 9 BPs was already at its C++ default — no re-entry needed. `UCombatMovementComponent`, listed on the roadmap, did not exist (dissolved by the warp-positioning work, `9563ff2d` / `9d064648`); `EvolutionInventory` took its slot. | feature/combat-components-cpp |
| 2026-07-20 | Encounter Composition Arc 1 (Party Foundation, merged `e5908739`): `UBattleConfigComponent` added as the 10th native (runtime battle context, no cascade dependency). New §AI Possession — `AutoPossessAI` + `AIControllerClass = ACombatAIController`, and the `OnUnPossess` self-reap that handles displacement and login-time orphan controllers in one mechanism. `ECharacterOrigin` now carries identity while engine possession carries control, replacing `bIsAIControlled`. | feature/encounter-composition-arc1 |
| 2026-10-27 | B-139: `UCombatAnimInstance` caches `ULoadoutComponent` in `CacheReferences` (no per-frame `FindComponentByClass`); the shared function-local `static LogCounter` and its dead diagnostic are gone. `UInfusionVFXComponent`'s empty `TickComponent` removed. No behaviour change. | refactor/B-139-anim-instance-cleanup |
| 2026-11-02 | B-262 (P8): `ASkillProjectile` sweeps and rotates in one `SetActorLocationAndRotation` and ticks only between Launch and impact; `ULoadoutComponent` caches its sibling components once (serves the anim instance); the infusion timer keeps its fixed step (Q-262). | refactor/B-262-per-frame-fixes |
| 2026-11-18 | Fix: `UCombatAnimInstance::NativeInitializeAnimation` binds `OnPlayMontageNotifyBegin` with `AddUniqueDynamic`. A mesh swap (`WoRSpiritLook::Dress`, `SetSkeletalMesh`) runs the init again on the same instance, and the second `AddDynamic` tripped the engine ensure at `ScriptDelegates.h:1551`. Spec `WoR.Combat.AnimInit`. | fix/anim-notify-bind-twice |
| 2026-12-01 | S-22: `UCharacterData` gains soft `DownedEnterMontage` / `DownedIdleMontage` (Animation|Downed). `UCombatAnimInstance::UpdateDowned` plays them while `bIsAlive` is false (enter once, then the idle on each end), never the stance idle (also in `ResumeStanceMontage`), and stops them on a revive. `UActionExecutor::PlayReturnStep` places an attacker that fell mid-attack back at its slot (`GridPosition` / `GridRotation`). Spec `WoR.Combat.FallenAttackerHome`. | fix/S-22-fallen-attacker-home |
| 2026-12-01 | S-27: hit reactions (ED-37f). `HitReaction` (Combat/Mechanics) picks the side (`PickSide`) and light, heavy or none (`Pick`); `UCharacterData` gains soft `HitLightFront/Back/Left/RightMontage` and `HitHeavyMontage` (Animation|Hit Reaction, empty falls back to Front). `ApplyHit` picks on the server and sends it in `FCombatHitShown.Reaction`; `UCombatPresentationComponent::PlayHitReaction` plays it on every machine through `UCombatAnimInstance::PlayHitReaction` (skipped during an action or move montage, the downed pose or death; the stance idle resumes after). Debug: `wor.Net.PrintPresentation` shows the last reaction; `[HitReact]` Verbose lines on LogWoRCombat. | feature/S-27-hit-reactions |
| 2026-12-01 | S-40: a character that falls on its own action moves back to its slot first, then falls there. `BeginMontageChain` holds its fall (`UCombatAnimInstance::SetHoldDowned`: no downed pose, no stance idle while held and dead). Every end of the action (`FinishMontageChain`, `FinishArmTurn`, `FinalizeAsyncAction`, so also cancel, an interrupt with no `ReturnMontage` and the timeout) calls `UActionExecutor::BringFallenHome`: fallen and away from its own recorded slot (`GridPositionOwner`), it moves back over `FALLEN_HOME_DASH_SECONDS` (0.3 s, next-tick lerp, TODO tune), then the hold is released and the downed pose plays there; otherwise the hold is just released. Replaces S-22's instant jump in `PlayReturnStep`. Log: `fell N away from its slot - moving it back`. Spec `WoR.Combat.FallenAttackerHome` (6 cases). | fix/S-40-die-at-slot |
| 2026-12-01 | S-37: `HitReaction::HEAVY_SHARE_OF_MAX_HP` 0.25 to 0.40 (editor job 32: hits of ~26% of Max HP all played heavy). Crits stay heavy. ED-37f. | `fix/S-37-heavy-hit-share` |
| 2026-12-06 | S-74 (Q-S74): `UCharacterData::EnemyScale` (1.0 to 1.5, `EnemySizeRules`), applied at the fight spawn by `ABattleGameMode::ApplyEnemyScale` with a lift by the capsule growth, which the fight grid keeps when it places, moves or swaps it (`ApproachWarp::GetSizeLift`); `ApproachWarp::GetSizeReach` moves the melee strike point out by the grown radius | `feature/S-74-enemy-size` |
| 2026-12-07 | S-107 (PA-24c): the end of a montage chain brings a standing attacker home when it is still more than 10 cm from its own slot (`BringStandingHome`, `STANDING_HOME_TOLERANCE`), with the S-40 quick move (the start factored into `StartHomeDash`; `bDashForFallen` keeps a revive landing only a fallen actor at once) and one warning naming the skill (a missing `ReturnMontage`). Cancel is unchanged (S-40: the attacker stays). An interrupted montage ends the chain, so it brings the attacker home as well; `ExecuteActionAsync` lands a move still running for the same actor before it records the new action's slot. Spec `WoR.Combat.FallenAttackerHome`: the old case that left a standing attacker with no return animation beside its target is replaced. Watch item (not this system): one full-suite run crashed in `WoR.UI.DefensePrompt` (null access, no stack in the run output, not reproduced in 3 later full runs); its spec now holds its widget, icon table and texture strongly (`Held`), the one dangling-pointer candidate found; the widget's own bindings are weak and unbound on destruct. | `fix/S-107-attacker-home-safety-net` |
| 2026-12-07 | S-118c (PA-24c): `PlayReturnStep` sets the attacker to its slot's facing (`GridRotation`) before the return montage plays. The SkewWarp takes the clip's motion after its window off its target in the mesh's facing at that moment, and its turn is rate-clamped (`WarpMaxRotationRate`), so an attacker still turned 15-25 degrees from its strike ended 21-37 cm off (the editor's S-118 PIE log; tolerance 20 unchanged). `ReturnStartLocation` (set at the return's start, cleared at each chain's start and end) lets `BringStandingHome` say `N cm past / short of its slot (M cm to the side) after its return animation`; with no return it keeps the old wording. Spec `WoR.Combat.FallenAttackerHome` S-118c. | `fix/S-118c-return-lands-home` |
| 2026-12-08 | S-144: a map pawn takes its battle size too: `UEncounterComponent::BeginPlay` (map only) calls `ABattleGameMode::ApplyEnemyScale` with its data's `GetEnemyScale`, so a sized mini-boss looks bigger before the fight; the encounter trigger uses absolute scale so its reach is unchanged. The size is per character data, not per rank. Spec `WoR.Combat.EnemySize`. | `fix/S-144-map-pawn-kit-and-size` |
| 2026-12-08 | S-145: `UCombatAnimInstance` matches an action montage's end by its instance id, not only its clip. A cast cut after its last hit blends out while the next action starts the same clip (a deferred Tidal Wave fired as acts-again); the old copy's end cleared the new one and resumed the stance, so Cast0 never fired and the window waited for the 8 s failsafe. Spec `WoR.Combat.AnimInit`. | `fix/S-145-deferred-cast-stall` |
