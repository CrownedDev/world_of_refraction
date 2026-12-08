# Skill Effect System

## Overview

The Skill Effect System is the central authority for buff/debuff/DOT tracking during turn-based combat in *World of Refraction*. It owns every runtime status effect on every combatant — damage-over-time ticks, stat modifiers, gate effects (Stun/Silence/HealBlock), passive-layer modifiers, immunities, equipment bonuses, on-hit triggers, and (this branch) **conditional effects that fire on defense outcomes at impact**.

Its core type is `USkillEffectManager`, a `UGameInstanceSubsystem`. Per the project architecture rules, immutable design-time effect definitions live in `UPrimaryDataAsset`-style assets (now `UEffectDefinition` bundles of `FSkillEffect` structs), while mutable runtime state is held by the manager as `FActiveSkillEffect` instances.

Key design principles:
- Durations tick on the **affected actor's turn**, not a global turn counter.
- Stacking rules are configurable per effect.
- An effect's **identity is its authoring definition** — the same `UEffectDefinition` referenced from two sources resolves to the same `EffectID` and *merges* on a target rather than double-applying.
- Conditional effects integrate with `ESkillTrigger`; defense-outcome triggers dispatch from `UDefenseSystem::OnDefenseResolved`.
- The system is server-authoritative for multiplayer (apply/heal/damage all route through `Server*` functions on `UCharacterDataComponent`).

> **2026-06 reshape.** This branch (`feature/dynamic-skill-effects`) replaced the legacy flat `FSkillEffect` (two fixed conditions + one payload + scalar fields) with a **dynamic** shape (`Conditions[]` + `Payloads[]`), moved authoring into **reference-only `UEffectDefinition` bundles**, introduced **definition-identity merge**, and added the **defender / conditional trigger** path. The legacy flat fields, `MigrateLegacyToNew`, and the migration parity guard were deleted — the dynamic shape is the sole end state. See the [Changelog](#changelog).

## Architecture

### `USkillEffectManager` (`UGameInstanceSubsystem`)

Central service. Owns all effect state and exposes the application/removal/query API.

Important internal fields:
- `TMap<TWeakObjectPtr<AActor>, TArray<FActiveSkillEffect>> ActiveEffects` — all active effects, keyed per actor. Not a `UPROPERTY` (`TArray` nested in a `TMap` is not reflection-supported).
- `TSet<int32> FiredOnceThisMatch` — `EffectID`s that have fired this combat (backs `bFiresOncePerMatch`); cleared by `ResetForNewCombat`.
- `TMap<TWeakObjectPtr<AActor>, TArray<FGatheredEffect>> ArmedConditionals` — gear **conditional** effects armed per actor at combat start; read by the defender-trigger handler. Cleared by `ResetForNewCombat`.
- `int32 NextInstanceID` — counter for `GenerateInstanceID()`.

Public-facing API groups (all `UFUNCTION(BlueprintCallable)` unless noted):
- **Application** — `ApplyEffect`, `ApplyEffects`, `ApplyInfusionDOT`, `ApplyEquipmentEffects`, `ApplyPhysicalDamageEffect`, `ApplyWeaponInfusionDOT`.
- **Removal** — `RemoveEffectByID`, `RemoveEffectsByName`, `RemoveEffectsByType`, `RemoveAllBuffs`, `RemoveAllDebuffs`, `RemoveAllDOTs`, `RemoveAllEffects`, `ClearAllEffects`, `RemoveEffectsBySource`.
- **Combat lifecycle** — `ResetForNewCombat` (clears fires-once + armed conditionals), `ArmConditionalEffects(Actor, Conditionals)` (stores a per-actor armed set at combat start).
- **Turn processing** — `ProcessStartOfTurnEffects`, `ProcessEndOfTurnEffects`, `ProcessTriggerEffects`.
- **Queries** — `GetActiveEffects`, `GetEffectsByType`, `HasEffectByID`, `HasEffectOfType`, `GetTotalStatModifier`, `GetEffectCount`, `GetBuffCount`, `GetDebuffCount`.
- **Status checks** — `IsStunned`, `IsSilenced`, `HasActiveDOT`, `IsImmuneToEffectType`.
- **Event handlers (`UFUNCTION`)** — `OnDamageDealtHandler` (bound to `UActionExecutor::OnDamageDealt`), `OnDefenseResolvedHandler` (bound to `UDefenseSystem::OnDefenseResolved`).
- **Debug** — `DebugPrintEffects`, `DebugPrintAllEffects` (both `CallInEditor`), `GetEffectsSummary`, `WOR_StartingEffects` (`Exec`).
- **Buildup bridge (non-`UFUNCTION`)** — `ApplyTriggeredSkillEffect`, the single buildup → effect entry point: `UStatusBuildupManager::TriggerSkillEffectFromBuildup` calls it when a target's buildup bar caps. Public so the separate buildup subsystem can call across the boundary.

Notable internal helpers: `ProcessEffectsWithTiming`, `TickDurations`, `ApplyEffectLogic` (the per-type effect resolver), `IsTriggerConditionMet` / `IsSingleTriggerMet` (condition evaluation), `ResolveSubjectActors` (subject → actor set), `FindEffectByID`, `ResetTurnFlags`, `IsSpeedEffect`, `NotifySpeedChanged`.

`EEffectApplicationResult` reports how `ApplyEffect` resolved: `Applied`, `StackAdded`, `DurationRefreshed`, `Rejected`.

### The authoring type layer

Effects are authored as a tree: a **`UEffectDefinition`** bundle holds **`FSkillEffect`**s; each `FSkillEffect` holds a **`Conditions[]`** group (`FSkillCondition`) and a **`Payloads[]`** list (`FSkillEffectPayload`). Sources (weapons/rings/evolutions/skills) don't author effects inline — they **reference** definitions.

#### `UEffectDefinition` (`UPrimaryDataAsset`)

A named, authored effect **bundle**. Fields:
- `FText DisplayName` — UI / shop / authoring label.
- `TArray<FSkillEffect> Effects` — the bundled effects (new shape). An item referencing this bundle gets *every* effect in the list.
- `int32 Price` — shop price (ready for the later shop phase; harmless now).

`IsDataValid` (editor) is the **sole stable-ID guard**: a bundle's effects index `0..N-1` in this def's `DefID*100` window, so it caps **≤10 effects per definition** (`EFFECT_ID_SUBBAND_MAX + 1`) and **≤9 payloads per effect** (`LoadoutConstants::MAX_PAYLOADS`). Exceeding either is a validation error — that is the only place packed IDs could collide. `LogEffect` (`CallInEditor`) dumps each effect's `Conditions[]`/`Payloads[]`.

Sources reference bundles via `TArray<TObjectPtr<UEffectDefinition>> ReferencedEffects` (on `UEquipmentDataBase`, `UEvolutionItemData`, `USkillDataBase`). Inline `Effects[]` was **deleted** from all owners — bundles are the sole source.

#### `FSkillEffect` (`USTRUCT(BlueprintType)`)

One authored effect. Dynamic shape:
- `FString EffectName` — display name.
- `TArray<FSkillCondition> Conditions` — the condition group (gate). **Empty == `Always`** (unconditional). Single source of truth for gating.
- `TArray<FSkillEffectPayload> Payloads` — one effect may carry several payloads; each payload is one applied effect.
- Stacking (per-effect, shared across payloads): `bStackable`, `MaxStacks` (1–99), `bFiresOncePerMatch`.

Classifiers read the arrays directly: `IsValid` (any payload typed), `IsBuff`/`IsDebuff` (any payload classifies so, via `SkillEffectClassification`), `IsRestore`, `IsDrain` (a restore payload with `DrainPercent>0` **and** an owner-side `OnHit` condition), `IsInstant` (all payloads `Duration==0`), `IsConditional` (non-empty group), `HasTargetCondition` (any target-side entry), `IsConditionalEffect` (any target-side entry **or** any non-`Always` trigger — its complement is a *starting* effect). `GetDescription`/`DescribePayload` render the shape for debug/UI. `PostSerialize` → `SyncThresholdFlags` keeps each condition's `bUsesThreshold` live.

#### `FSkillCondition` (`USTRUCT(BlueprintType)`)

One entry in a condition group:
- `ESkillTrigger Trigger` — when satisfied (default `Always`).
- `float Threshold` (0–100) — for threshold triggers; editor-gated by `bUsesThreshold`.
- `ECondCombine Combine` — `And` / `Or`, joining this entry with the **previous** entry in the group.
- `ECondSubject Subject` — which actor(s) this evaluates against (default `Self`).

#### `FSkillEffectPayload` (`USTRUCT(BlueprintType)`)

The "what happens" half:
- `ESkillEffectType EffectType` (default `None`).
- `float Magnitude` (decimal percent, e.g. `0.2` = 20%) **or** `int32 Value` (flat) — author one, not both.
- `int32 Duration` (turns; 0 = instant).
- `ETargetType Target` (Self/Ally/Enemy/Anyone) + `ETargetCount TargetCount` (Single/Double/All) — **per-payload** targeting.
- `float DrainPercent` (0–1) — for drain payloads.

#### `ECondCombine` / `ECondSubject` (`UENUM(BlueprintType)`)

- `ECondCombine` — `And`, `Or`.
- `ECondSubject` — `Self`, `SelfTeam` (any ally), `Target`, `TargetTeam` (any enemy). `Self`/`SelfTeam` are the **owner's** side; `Target`/`TargetTeam` are the owner's **target's** side. **Team scopes fire if ANY member meets the condition.** This is the universal "whose state" axis for *all* condition types (it replaced the old `bTargetSide` bool).

#### `FGatheredEffect` (`USTRUCT`)

The carrier produced by the gather accessors: `{ int32 DefID, int32 BundleIndex, FSkillEffect Effect }`. `DefID` is the owning `UEffectDefinition`'s `GetUniqueID()` (its `*100` ID window); `BundleIndex` is the effect's position within the def's `Effects[]`. These two feed `PackEffectID` so the same definition yields the same `EffectID` regardless of which source referenced it.

### `ESkillEffectType` (`UENUM(BlueprintType)`)

The unified, **element-agnostic** status type enum (unchanged this branch). Effects are generic mechanics; the element (`ESpellElement`) supplies the display name (`DOT` + `Fire` = "Burn"). Categories: core status-bar triggers, pillar/sub-stat buff-debuff pairs, utility (`HealthRestore`, `EnergyRestore`, …), special combat (`SelfDamage`), debuff removal (`CleanseSelf`/`CleanseAllies`, `RemoveSpeedDebuff`, …), bar-cap gate effects (`Stun`, `HealBlock`, `Silenced`, `RandomSkill`), the Phase 2 passive layer (`Modify*`, `Restore*Percent`, `Drain*`, reflect types, `Grant*Immunity`, `Apply*ToTarget`, `ExtraAction`, `GuaranteedCrit`, `IgnoreDefense`, `DoubleHit`, `LastStand` (formerly `Revive`, now live — see below)), and the sweep-4 gauge manipulators (`StatusIncrease`/`StatusDecrease`). New values are **appended only** to preserve `.uasset` enum-by-value stamping.

### `ESkillTrigger` (`UENUM(BlueprintType)`)

Trigger conditions. This branch **appended** the defense-outcome triggers: `OnParry`, `OnPerfectParry`, `OnPerfectBlock`, `OnPerfectDodge` (`OnBlock`/`OnDodge` already existed), plus `OnTakeDamage`. **Superset semantics** — a perfect outcome fires both its perfect trigger **and** the base (an effect authored `OnParry` fires on *any* parry; `OnPerfectParry` only on a perfect one). There is deliberately **no "miss" trigger**. Mapping lives in `SkillTriggerUtils::DefenseOutcomeToTriggers`.

### `FActiveSkillEffect` (`USTRUCT(BlueprintType)`)

The **runtime instance** applied to an actor. Holds identity (`EffectName`, `EffectID`), timing (`ProcessTiming` of type `ESkillEffectTiming`; legacy `TriggerCondition`/… fields default-construct — the runtime carries `Conditions[]` instead), duration (`RemainingTurns`, `InitialDuration`, `bPermanent`), effect data (`EffectType`, `EffectValue`, `Element`), the carried condition group (`Conditions`), stacking (`bCanStack`, `CurrentStacks`, `MaxStacks`, `bRefreshDurationOnReapply`, `bFiresOncePerMatch`), source tracking (`SourceActor`, `SourceAbilityName`, `SourceTeamIndex`), and runtime flags (`bProcessedThisTurn`, `bPendingRemoval`, `bTriggerActive`).

Static factories:
- `CreateAllFromSkillEffect(SourceName, SourceID, Source, EffectIndex)` — builds **one runtime per payload** of an authored `FSkillEffect`. Each is packed `EffectIdentity::PackEffectID(SourceID, EffectIndex, SubIndex=payloadIndex)`, carries `Source.Conditions`, the stacking flags, and is promoted to `OnTrigger` timing when any owner-side condition is non-trivial. Used by equipment/evolution starting effects (`ApplyEquipmentEffects`).
- `CreateFromSpellEffect(...)` — builds **one** runtime for a single payload; auto-detects timing (DOT → `EndOfOwnTurn`, restores → `StartOfOwnTurn`). The caller carries `Conditions[]`/stacking. Used by the cast apply loop *and* the defender-trigger fire.
- `CreateFromSkillEffect` — deprecated single-payload wrapper (returns the first runtime of `CreateAllFromSkillEffect`); kept only for not-yet-repointed callers.
- `CreateFromInfusion` / `CreateFromWeaponInfusion` / `CreateFromPhysicalDamageType` — Space-B synthetic factories (`base*10 + offset` IDs, a deliberately separate ID space from the def-identity Space-A).
- `CreateBuff`, `CreateDOT`, `CreatePersistent` — quick constructors.

Helpers: `IsBuff`/`IsDebuff` (delegate to the single-source `SkillEffectClassification`), `IsDOT`, `GetStackedValue` (`EffectValue * CurrentStacks`), `CanAddStack`, `GetDurationString`, `GetStackString`. `operator==` / `GetTypeHash` key on `EffectID`.

## How it works

### Definition identity & the ID scheme

`EffectIdentity::PackEffectID(SourceID, EffectIndex, SubIndex) = SourceID*100 + EffectIndex + SubIndex*10` (`EffectIdentity.h`) is the single owner of the **Space-A** packing scheme: a per-source 100-slot window with the effect index in the ones place and the payload index in the tens place.

- **Equipment / evolution / cast** all pack `PackEffectID(DefID, BundleIndex, PayloadIndex)`.
- Because `DefID` is the `UEffectDefinition`'s identity, the **same bundle referenced by two sources** (weapon + ring, spell + weapon) produces the **same `EffectID`** for the same effect+payload. On a given target that means `ApplyEffect`'s `FindEffectByID` finds the existing instance and **merges** — refresh duration if non-stacking, add a stack if `bStackable` (the effect's own flag governs) — instead of stacking a duplicate. Identity is **per-Target**.
- This dissolved the old equipment **actor-window aggregate** collision (where effects were keyed on `Actor->GetUniqueID()*100 + i`).
- Caps (≤10 effects, ≤9 payloads) are enforced in `UEffectDefinition::IsDataValid` — the only collision surface.
- **Space B** (`CreateFromInfusion`/`WeaponInfusion`/`PhysicalDamageType`, `base*10 + offset`) is a separate ID space. The cast physical-DOT path now packs by def-identity (Space-A `PayloadEffectID`), discarding the factory's `WeaponID*10+7` re-pack that previously double-packed and risked a Space-B collision.
- *id-overflow NOTE:* `SourceID*100` overflows `int32` only above ~21.47M; `SourceID` is `GetUniqueID()` (live UObject-slot index, far below that). Documented, unreachable — not live debt.

### Gather → apply flow

1. **Gather.** Sources expose def-identity accessors returning `TArray<FGatheredEffect>`:
   - Equipment/evolution: `GetStartingEffectsGathered()` (non-conditional subset) and `GetConditionalEffectsGathered()`.
   - Skills: `GetAllEffectsGathered()`.
   - `ULoadoutComponent` aggregates per character class: `GetActiveEffectsGathered(Actor)` (starting) and `GetActiveConditionalEffectsGathered(Actor)` (conditional), mirroring `GetActiveStatBonus` coverage + the innate primary-slot evolution (an evolution *attached* to a weapon/ring contributes nothing).
2. **Apply (starting, combat start).** `ApplyEquipmentEffects(Target, Effects)` runs each `FGatheredEffect` through `CreateAllFromSkillEffect(EffectName, DefID, Effect, BundleIndex)` and `ApplyEffect`s every produced payload — def-identity packed, so duplicates from another source merge.
3. **Apply (cast).** `UActionExecutor::ApplySkillEffects` loops per effect → per payload, resolves targets per payload via `GetEffectTargets`, packs `PayloadEffectID`, builds one runtime via `CreateFromSpellEffect`, carries `Conditions`/stacking, and `ApplyEffect`s.
4. **Apply (defender triggers).** See [Conditional / defender triggers](#conditional--defender-triggers) below.

### Effect application — `ApplyEffect`

1. Reject a null target; check `IsImmuneToEffectType`.
2. **Fires-once gate** — if `bFiresOncePerMatch` and `EffectID ∈ FiredOnceThisMatch`, reject *before* any stacking/refresh.
3. Stamp source attribution; set `InitialDuration` from `RemainingTurns`.
4. `FindEffectByID` on the target's array:
   - found + `bCanStack` + `CanAddStack()` → `CurrentStacks++`, optional refresh, broadcast `OnEffectStacksChanged`, return `StackAdded`.
   - found + `bRefreshDurationOnReapply` → reset `RemainingTurns`, broadcast `OnEffectDurationChanged`, return `DurationRefreshed`.
   - found + neither → `Rejected`.
5. Otherwise append. `Immediate` timing runs `ApplyEffectLogic` now (and marks `bPendingRemoval` unless permanent). Broadcast `OnEffectApplied`; speed effects call `NotifySpeedChanged`. On a fresh apply, record `bFiresOncePerMatch` into `FiredOnceThisMatch` (exactly once — the gate above blocks re-entry).

### Condition evaluation

`SkillTriggerUtils` classifies triggers: `IsThresholdTrigger` (HP/EP %), `IsDefenseOutcomeTrigger` (the 7 impact-driven values), `DefenseOutcomeToTriggers` (outcome → trigger set, superset rule).

`EvaluateConditionGroup(Conditions, Participates, IsMet)` (`FSkillCondition.h`) is the shared two-predicate AND/OR fold reused by every eval site:
- `Participates(C)` false skips the entry entirely (a `continue` — distinct from `IsMet` returning false, which still folds into the AND/OR sets).
- Result: all participating `And` entries met **and** (no participating `Or` entries, or ≥1 met). Empty / all-skipped == true.
- Each call site supplies its own predicates: source-state (cast), action-result (`ActionExecutor`), or defense-outcome (defender path).

`ResolveSubjectActors(Subject, Owner, Target)` maps an `ECondSubject` to the actor(s) it evaluates against: `Self`→{Owner}, `Target`→{Target}, `SelfTeam`/`TargetTeam`→that side's `UTurnManager::GetTeamMembers`. State checks **ANY-fold** over the set (a one-element set reduces to the prior single-actor check). `IsTriggerConditionMet` prefers the `Conditions[]` group when present, falling back to the legacy two-field logic only for synthetic Space-B effects that carry no group.

### Conditional / defender triggers

Conditional effects are a **gear** concept (skills fire all their effects on cast). The flow:

1. **Arm.** At combat start, `ACombatOrchestrator` calls `SkillEffectManager->ResetForNewCombat()` then, per actor, `ArmConditionalEffects(Actor, Loadout->GetActiveConditionalEffectsGathered(Actor))`. The armed sets sit inert in `ArmedConditionals` until an outcome fires them.
2. **Dispatch.** `OnDefenseResolvedHandler` is bound to `UDefenseSystem::OnDefenseResolved(Defender, Attacker, DefenseType, bPerfect, ImpactIndex)`. It maps the outcome to its trigger set via `DefenseOutcomeToTriggers`, then evaluates from **both perspectives** — `{Owner=Defender, Target=Attacker}` ("I parried") and `{Owner=Attacker, Target=Defender}` ("my target dodged me").
3. **Guard.** For each armed effect, a **defense-trigger guard** skips any group that contains no `IsDefenseOutcomeTrigger` condition — so a pure-threshold conditional never leaks into the impact path.
4. **Evaluate.** `EvaluateConditionGroup` runs with: `Participates = IsOwnerSide(Subject) || Target != nullptr`; `IsMet` dispatches — a defense-outcome condition requires `OutcomeTriggers.Contains(Trigger)` **and** that `ResolveSubjectActors(Subject, Owner, Target)` contains the actual `Defender` (so the outcome's perspective resolves correctly per owner); other (threshold) conditions ANY-fold `IsSingleTriggerMet` over the subject's actors.
5. **Fire (per payload).** On a match, for each payload: resolve application targets via `UActionExecutor::GetEffectTargets(Owner, {Target}, P.Target, P.TargetCount, OwnerTeam, …)`, pack `PayloadEffectID = PackEffectID(DefID, BundleIndex, PayloadIndex)`, build **one** runtime via `CreateFromSpellEffect`, carry the authored stacking/fires-once flags, and `ApplyEffect`. Building one runtime per payload (not `CreateAllFromSkillEffect`, which expands *all* payloads) avoids an N² double-apply inside the per-payload loop.
   - The defense-outcome conditions are the **gate** (already passed) and are deliberately **not** copied onto the runtime, so the consequence ticks on its natural timing (DOT end-of-turn, etc.) rather than being promoted to an inert `OnTrigger` effect.
   - Element stays `Generic` (no cast context — parity with equipment effects).
   - Def-identity is preserved: a defender-fired effect from the same bundle as a cast/gear effect merges and shares the fires-once gate.

### Turn processing

- **`ProcessStartOfTurnEffects`** — `ResetTurnFlags`, process `StartOfOwnTurn` then `Persistent` timings, then `ProcessTriggerEffects(OnTurnStart)`.
- **`ProcessEndOfTurnEffects`** — process `EndOfOwnTurn` timings (DOTs, drain), `ProcessTriggerEffects(OnTurnEnd)`, `TickDurations`, then sweep `bPendingRemoval`.
- **`ProcessEffectsWithTiming`** — per matching, not-yet-processed effect: `ApplyEffectLogic`, set flag, broadcast `OnEffectTriggered`.
- **`TickDurations`** — decrement non-permanent/non-immediate effects, broadcast `OnEffectDurationChanged`, remove at 0 (broadcast `OnEffectRemoved`); speed expiry triggers one `NotifySpeedChanged`.
- **`ProcessTriggerEffects`** — for `OnTrigger`-timed effects whose `TriggerCondition` matches the event, evaluate `IsTriggerConditionMet`; on a rising edge set `bTriggerActive` and run `ApplyEffectLogic`.

### Effect resolution — `ApplyEffectLogic`

A large `switch` on `EffectType` using `GetStackedValue()` (unchanged this branch):
- `DOT` — full tick damage via `ServerTakeDamage`; **lethal** (leave-≥1-HP clamp removed, `a9bb3e8c`). Optional per-tick status buildup (`BuildupPerTick`) routes through `UStatusBuildupManager`.
- `HealthRestore` / `EnergyRestore` / `EnergyDrain` — `ServerHeal` / `ServerGainEnergy` / `ServerSpendEnergy`.
- All stat-modifier types — **passive no-ops**; queried via `GetTotalStatModifier`.
- `RemoveSpeedDebuff` / `RemoveDamageDebuff` / `RemoveDefenseDebuff` — `RemoveEffectsByType`.
- `SelfDamage`, `DrainHP` (lethal), `DrainEnergy` — direct mutations.
- Gate effects (`Stun`, `HealBlock`, `Silenced`) — no-op markers; enforcement lives elsewhere (`ActionExecutor::ValidateAction`, `ServerHeal`, EP-cost gates).
- Passive-layer (`Modify*`, reflect, `Lifesteal`, `AbsorbDamage`, `Grant*Immunity`, `Apply*ToTarget`) — passive markers consumed by the damage pipeline / buildup manager / on-hit handler.
- `HealingReceivedBuff` — recipient-side healing amplifier and the **mirror of `HealBlock`**. Passive presence-read marker (no-op in `ApplyEffectLogic`), summed via `GetTotalStatModifier` and applied at the **same four heal sites `HealBlock` gates** — HoT `HealthRestore` / `RestoreHPPercent` ticks (bearer), drain-on-hit (`User`), lifesteal-on-hit (`Attacker`) — in the else branch *after* the gate (**gate-then-amplify**): `Amount × (1 + bonus% / STAT_PERCENT_DIVISOR)`. Distinct from the dead healer-side `ModifyHealing` ("Healing Up"). Revive (`ServerResurrect`) is unaffected. No granter authored yet.
- `RestoreHPPercent` / `RestoreEnergyPercent` — percent of `MaxHP`/`MaxEP`.
- `CleanseSelf` / `CleanseAllies` — `RemoveAllDebuffs` on self / each ally.
- `ExtraAction` — `UTurnManager::RequestExtraTurn`.
- `RandomSkill`, `GuaranteedCrit`, `IgnoreDefense`, `DoubleHit` — log-only stubs (see Known Limitations). `LastStand` (formerly `Revive`) is **live** — death-denial via `USkillEffectManager::ConsumeLastStandCharge` (best-of-N, restores HP%, consumes a charge).
- `StatusIncrease` / `StatusDecrease` — instant gauge build/drain via `UStatusBuildupManager` (`AddStatusBuildup` / `ReduceStatusBuildupByAmount`). Element/value handling per the tables below.

#### `StatusIncrease` / `StatusDecrease` element & value

`Effect.Element` for these two is set by `ActionExecutor::ApplySkillEffects` from the resolved cast element (four-branch: Spell/Ability × infused/uninfused; abilities/attacks uninfused → `Generic`). Every other effect type stays `Generic` in the loop. Runtime `Value`: gauge manipulators + DOT pass authored `Value`/`P.Value` through; every other type uses the `Magnitude × 100` percentage shape.

### On-hit effects — `OnDamageDealtHandler`

Bound to `UActionExecutor::OnDamageDealt`. When the attacker carries the effect: `Lifesteal` (heal % of damage), `ApplyBurnToTarget`/`ApplyChillToTarget` (Fire/Water DOT on the victim, default 10, 3 turns), `ApplyStunToTarget` (1-turn Stun on a **critical** hit only).

### Buildup-triggered effects

`ApplyTriggeredSkillEffect` is the bar-cap entry point: it builds a full-power `FActiveSkillEffect` per `StatusType` using bar-cap magnitudes and applies it. `BurstDamage` and bar-cap `DOT` are lethal (1-HP clamp removed, `a9bb3e8c`).

## Integration Points

### Delegates broadcast (all `BlueprintAssignable`)

- `OnEffectApplied`, `OnEffectRemoved`, `OnEffectTriggered` — `AActor* Target`, `const FActiveSkillEffect& Effect`.
- `OnEffectStacksChanged` — adds `int32 NewStacks`.
- `OnEffectDurationChanged` — adds `int32 RemainingTurns`.

### Subsystems / components it depends on

- `UActionExecutor` — forced init dependency; binds to its `OnDamageDealt`; **reuses its (now public) `GetEffectTargets`** for per-payload target resolution on the defender-trigger fire.
- `UDefenseSystem` — forced init dependency; binds to its `OnDefenseResolved` to dispatch defender triggers at impact.
- `UTurnManager` — team queries (`GetActorTeam`/`GetTeamMembers`) for subject resolution + `CleanseAllies`; `NotifySpeedChanged`; `RequestExtraTurn`.
- `UCharacterDataComponent` — HP/EP state and all `Server*` mutations.
- `SkillEffectDisplayNames` — element-aware display names.

### Systems that depend on it

- `CombatOrchestrator` — drives `ProcessStart/EndOfTurnEffects`; at combat start calls `ResetForNewCombat` + `ArmConditionalEffects`; applies starting effects via `ApplyEquipmentEffects`.
- `UActionExecutor` — calls `ApplyEffect` / `ApplySkillEffects` when spells/abilities hit.
- `UStatusBuildupManager` — calls `ApplyTriggeredSkillEffect` on bar cap; queries `HasEffectOfType` for immunity gating.
- `UAIDecisionManager` — queries effect state for survival/cleanse decisions.
- `ULoadoutComponent` — supplies gathered effects (`GetActiveEffectsGathered` / `GetActiveConditionalEffectsGathered`).
- UI — binds events; uses `GetEffectsSummary`.

### File map (this branch's additions)

- `Public/Skills/Effects/EffectDefinition.h` + `Private/.../EffectDefinition.cpp` — `UEffectDefinition` bundle + `IsDataValid` caps.
- `Public/Skills/Effects/EffectIdentity.h` — `PackEffectID` + parity `static_assert`s.
- `Public/Skills/Effects/FSkillCondition.h` — `FSkillCondition`, `IsOwnerSide`/`IsTargetSide`, `EvaluateConditionGroup`.
- `Public/Skills/Effects/FSkillEffectPayload.h` — `FSkillEffectPayload`.
- `Public/Skills/Effects/FGatheredEffect.h` — `FGatheredEffect`.
- `Public/Skills/Effects/ECondCombine.h`, `ECondSubject.h` — the condition enums.
- `Public/Skills/Effects/SkillTriggerUtils.h` — `IsThresholdTrigger`, `IsDefenseOutcomeTrigger`, `DefenseOutcomeToTriggers`.
- `Public/Skills/Effects/SkillEffectDebug.h` + `.cpp` — effect-shape debug dumps.

## Known Limitations / TODOs

- **`RandomSkill` unimplemented** — `ApplyEffectLogic` logs a warning; full implementation pending.
- **`Apply*ToTarget` Phase B hook** — the working path today is the manager's own `OnDamageDealtHandler`; the broader `ActionExecutor` OnHit/OnCrit broadcast is still pending.
- **`GuaranteedCrit` / `IgnoreDefense` / `DoubleHit`** — `ApplyEffectLogic` cases are log-only. (`LastStand`, formerly `Revive`, is **live** — see `USkillEffectManager::ConsumeLastStandCharge`.)
- **Per-element immunities** — `Grant<Element>Immunity` is enforced only in `UStatusBuildupManager::AddStatusBuildup` (which has `Element` in scope); `ApplyEffect`'s immunity check covers only `Stun`/`Silenced`/`DOT`.
- **Defender-trigger element is `Generic`** — defense-fired effects have no cast context, so DOT/status payloads fired this way don't inherit an element (acceptable for the current gear authoring).
- **Attacker-perspective is `Target`-subject only** — "react to how my target defended" works via `ECondSubject::Target`/`TargetTeam`; there is no separate attacker-side trigger and no accuracy-miss trigger (flagged future axes).
- **Cast-time target-state conditions** — "cast fires only if target below X%" is not supported at the cast site (the cast loop is action-result-driven; target-side *state* eval is the impact path's job).
- **AI lethal-DOT guess one tick high** — `AIDecisionManager` multiplies TickDamage by RemainingTurns; during the holder's own turn (after its turn-start payout) that is one tick more than is left (B-225, Q-225).
- **id-overflow NOTE** — documented, unreachable (see ID scheme).

## Starting effects (gear, combat start)

A **starting effect** is a gear-authored `FSkillEffect` with no trigger condition — the complement of `FSkillEffect::IsConditionalEffect()`. At combat start, `ACombatOrchestrator` applies each combatant's `ULoadoutComponent::GetActiveEffectsGathered` (the starting subset) via `ApplyEquipmentEffects`. They land through the normal `ApplyEffect` path as ordinary clearable effects (wiped by `ClearAllEffects` at combat end). **Conditional** gear effects are *not* auto-applied — they are armed (`ArmConditionalEffects`) and await their defense-outcome triggers. Mid-fight swaps (B-081, D-008, Q-081): `ULoadoutComponent::ToggleEquipment` / `SetActiveRingIndex` call `SwapGearEffects`, which re-arms the conditionals and runs `USkillEffectManager::SwapEquipmentEffects`: the old gear's starting effects come off (by EffectID + item SourceKey), the new gear's passives (all payloads `bPermanent`) go on; one-shot, timed and charged starting effects are given once a fight. Only while `IsGearArmed` (battle prep armed the actor; `ClearAllEffects` disarms). `SetActiveLoadoutIndex` (a whole-loadout change) is not a mid-fight swap and does not swap effects.

Coverage mirrors `GetActiveStatBonus` per class plus the innate (primary-slot) evolution; an evolution *attached* to a weapon/ring contributes no effects. Debug: `WOR_StartingEffects` (`Exec`) prints the per-source PRE list with a coverage cross-check and the POST contents.

## Changelog

| Date | Change | Branch |
|------|--------|--------|
| 2026-05-17 | Initial documentation | docs/architecture-documentation |
| 2026-05-28 | Sweep-4 — `StatusIncrease`/`StatusDecrease` gauge manipulators; four-branch resolved cast element; absolute `Value` for these two | feature/integration-gaps-sweep-4 |
| 2026-06-11 | Starting effects: combat-start gear application filtered to non-conditional effects; coverage mirrors `GetActiveStatBonus` + innate evolution | feature/starting-effects |
| 2026-06-16 | Doc-sync: transient sub-stat effect types; single-source `SkillEffectClassification`; `RandomDebuff` classification | feature/realtime-defense |
| 2026-06-20 | **Dynamic effect reshape** — `FSkillEffect` → `Conditions[]` (`FSkillCondition`, per-entry AND/OR via `ECondCombine`, subject via `ECondSubject`) + `Payloads[]` (`FSkillEffectPayload`); added `EvaluateConditionGroup`, stable `EffectID`s, authored `bStackable`/`MaxStacks`/`bFiresOncePerMatch`; legacy flat fields + `MigrateLegacyToNew` + parity guard deleted. | feature/dynamic-skill-effects |
| 2026-06-20 | **Reference-only authoring** — effects authored once in `UEffectDefinition` bundles, referenced via `ReferencedEffects`; inline `Effects[]` deleted from all owners; gather via `Get*EffectsGathered()` → `FGatheredEffect`. | feature/dynamic-skill-effects |
| 2026-06-20 | **Definition-identity merge** — `EffectIdentity::PackEffectID(DefID, BundleIndex, PayloadIndex)`; same bundle from two sources → same `EffectID` → merges via `FindEffectByID`; per-Target; equipment actor-window collision dissolved; caps ≤10 effects / ≤9 payloads in `UEffectDefinition::IsDataValid`. | feature/dynamic-skill-effects |
| 2026-06-20 | **Cleanups** — cast physical-DOT packs by def-identity (was double-packed `WeaponID*10+7`); dead window helpers removed; id-overflow downgraded to a documented NOTE. | feature/dynamic-skill-effects |
| 2026-06-20 | **Defender / conditional triggers** — appended defense-outcome `ESkillTrigger`s (superset rule); `bTargetSide` → `ECondSubject`; `ResolveSubjectActors` + team ANY-fold; gear conditionals armed at combat start (`ArmedConditionals`) and fired by `OnDefenseResolvedHandler` (binds `UDefenseSystem::OnDefenseResolved`); defense-trigger guard; per-payload fire via `GetEffectTargets` + `CreateFromSpellEffect` + `ApplyEffect` (def-identity). | feature/dynamic-skill-effects |
| 2026-06-22 | **Effect feature arcs (back-fill)** — `Charges` (finite-fire governor, separate from duration; charged-dur-0 footgun guard at the build choke point); **Last Stand** death-intercept (`ConsumeLastStandCharge`, best-of-N) — renamed from `Revive`; three-axis lifecycle — duration / timing / fire-on-apply decoupled (`bPermanent` explicit, `bDelayFirstExecution`, **dur-0 = INSTANT** lane: runs `ApplyEffectLogic` once, never stored); `HealBlock` enforcement. | feature/instant-effects, feature/effect-strength-policy, feature/effect-expansion |
| 2026-06-22 | **Effect-build unification** — extracted `FActiveSkillEffect::BuildRuntimeFromPayload` single-payload core; `CreateAllFromSkillEffect` (gear — byte-identical), the spell cast path (`ActionExecutor::ApplySkillEffects`), and the defender-trigger path now all route through it; **deleted `CreateFromSpellEffect`** — its dur-0 clamp + silently-dropped `bPermanent`/`Charges`/`bDelayFirstExecution` are gone, so spells now honour those four fields. `EffectValue` preserved via post-build override (cast EffMagMult / defender pre-rounding); ProcessTiming type-detect is an opt-in core param (`bAutoDetectTimingByType`). | feature/effect-build-unification |
| 2026-06-23 | **`HealingReceivedBuff`** — recipient-side healing amplifier, the symmetric mirror of `HealBlock`. Appended enum value (DisplayName "Healing Boost", `IsBuff` → true); passive presence-read no-op in `ApplyEffectLogic`; amplifies at the same four heal sites `HealBlock` gates (HoT `HealthRestore`/`RestoreHPPercent` ticks, drain, lifesteal) in the else branch after the gate (gate-then-amplify), via `GetTotalStatModifier` / `STAT_PERCENT_DIVISOR`. Healer-side `ModifyHealing` and revive untouched; no granter authored yet. | feature/healing-received |
| 2026-06-23 | **`ModifyHealing` retired** — the dead healer-side heal chain (`UActionExecutor::ApplyHealing` → `UDamageCalculator::CalculateHealing` → the lone `ModifyHealing` read) was deleted. The `ModifyHealing` enum value is **kept + `UMETA(Hidden)`** (append-only stamping + `DefaultEngine.ini` EnumRedirects forbid deletion); its `IsBuff`/display-name/`ApplyEffectLogic`-no-op sites remain harmless (reference a still-present hidden value). Recipient-side amplification is `HealingReceivedBuff`. | chore/modifyhealing-cleanup |
| 2026-10-26 | **B-180:** `ESkillEffectType::PushBack` / `PullForward` appended (D-096). Instant only (Duration 0; a stored one logs a warning and does nothing, so it cannot re-fire per tick): `ApplyEffectLogic` moves the target one row through `UCombatGridSubsystem::PushActorBack` / `PullActorForward` around `UActionExecutor::GetArenaCenter` (new getter). A taken cell or the last row is refused by the grid. Neither buff nor debuff (Q-180). | feature/B-180-row-changes |
| 2026-10-26 | **B-168:** `ESkillTrigger::OnGuard` / `OnPerfectGuard` appended (D-087). `SkillTriggerUtils::DefenseOutcomeToTriggers` fires On Guard + legacy On Block on every Guard, and On Perfect Guard + legacy On Perfect Block / On Parry / On Perfect Parry on a Perfect one, so old authored effects keep working (each effect still fires once per resolution). Reflect effects already land as pure damage (`ServerTakeDamage`). | feature/B-168-guard |
| 2026-10-26 | B-044 (research, no code): `docs/analysis/EffectsOverhaul.md` compares this system with the deckbuilder's effect model and GAS GameplayEffects, ports D-092's absorb family, lists what D-031's text needs, and plans B-042 (feature table + 15 steps). Questions Q-044 … Q-044k. | chore/B-044-effects-overhaul-review |
| 2026-10-26 | B-004: the **GameplayAbilities** plugin is enabled in `world_of_refraction.uproject` (CommonUI already was). No module dependency added yet: `Build.cs` gains `GameplayAbilities` / `GameplayTasks` with the first job that uses them (B-040 onwards). No behaviour change. | chore/B-004-enable-plugins |
| 2026-10-26 | **B-040** (GAS stage 1): native gameplay tags in `Tags/WoRGameplayTags.h` (`WoRTags::`: Element.*, Class.*, Status.Stun/Silence/HealBlock/DOT, Immunity.All/Stun/Silence/DOT/Element.*) with enum to tag maps; `USkillEffectManager::GetEffectTags(Actor)` builds the Status/Immunity tags from the active effects. Read sites still use the enum queries (Q-040, until the ASC in stage 2). Debug: `UWoRTagDebug`, console `wor.Tags.Print` / `wor.Tags.Compare`; spec `WoR.Tags`. | feature/B-040-gas-tags |
| 2026-10-26 | **B-041:** `RemoveAllEffects` and `ClearAllEffects` now empty the store **before** broadcasting `OnEffectRemoved` (every single-effect removal already did). Before, a listener re-reading the target saw the cleared effects: `UCharacterDataComponent`'s MaxHP/EP pool recompute kept a cleared pool buff, and the new GAS attribute mirror kept a removed stat buff. Side effect: an effect a listener applies during the clear now survives it (before it was wiped, or the loop could break on the changed map). | feature/B-041-gas-attributes |
| 2026-10-26 | **B-062:** effect identity is (holder, EffectID, `SourceKey`). `ApplyEffect` stamps the source (actor + ability) unless gear did (the item, `FGatheredEffect::SourceKey`); a same-source re-apply replaces value and duration (Q-044 A), another source adds its own copy (D-012, D-053) unless `bDoesNotStack`. Fires-once (`FWoRFiredOnceKey`) is per holder and source (D-011), instants included; doesn't-stack effects get one use per holder. Full bars use `EffectIdentity::MakeStatusCapEffectID(type, element)` instead of `FMath::Rand`. `wor.Effects.Print` shows sources; the file logs to `LogWoREffects`. Spec `WoR.Effects.Identity`. | feature/B-062-effect-identity |
| 2026-10-26 | **B-063:** `FTurnSpan` (`Skills/Effects/TurnSpan.h`), the one holder-turn counting rule (D-051). Effects with `bCountsHolderTurns` count at the holder's turn end (`CountHolderTurnSpans`) and end as its turn starts, before payouts (`ExpireFinishedHolderTurnSpans`); `TickDurations` skips them. Every full-bar break uses it for `STATUS_CAP_TURNS` = 1 (D-090). Burn pays at turn start (once on landing on the holder's own turn, Q-063); Water slows Action + Spell Speed; BD Darkness drains EP; Wind calls `UTurnManager::DelayNextTurn`. Spec `WoR.Effects.StatusBreaks`. | feature/B-063-status-breaks |
| 2026-10-26 | **B-112:** `ApplyTriggeredSkillEffect` handles `CritChanceDebuff` (the Light break), `LIGHT_BREAK_CRIT_CHANCE_DOWN_PERCENT`; it used to fall to `default` and do nothing. | fix/B-112-light-break |
| 2026-10-26 | **B-148:** Silenced seals EP (D-038): `GetSealedEP` / `GetSpendableEP` (`SILENCE_SEALED_EP_FRACTION`); `UActionExecutor::ValidateAction` and `SpendEnergy` check spendable EP, the spells-only block is gone (`CanActorCastSpells` OBSOLETE, kept until PIE), AI `GetCurrentEP` returns spendable EP. Display name "Silenced" (D-070). Spec `WoR.Effects.SilenceSeal`. | feature/B-148-silence-seal |
| 2026-10-26 | **B-065:** `FActiveSkillEffect::bFromGear` / `IsCleansable()` (D-015): set by `ApplyEquipmentEffects` and by a gear trigger landing on its wearer; `RemoveAllBuffs` / `RemoveAllDebuffs` (CleanseSelf / CleanseAllies), the targeted Remove*Debuff cleanses (new `CleanseEffectsByType`) and Iolite skip it; Iolite removes by identity (new `RemoveEffectByIdentity`), and the AI's `HasDangerousDebuff` ignores gear effects. `RemoveEffectsByType` (not a cleanse) is unchanged. `wor.Effects.Print` shows "from gear". Spec `WoR.Effects.CleanseGear`. | feature/B-065-cleanse-skips-gear |
| 2026-10-26 | B-081 (D-008, Q-081): `SwapEquipmentEffects` and `IsGearArmed`; `ClearAllEffects` also empties `ArmedConditionals`. Gear effects follow a mid-fight weapon toggle or ring switch (old off, new passives on, conditionals re-armed), no stacking, skill/enemy/boss-phase effects untouched. Known edge: a `bDoesNotStack` copy rejected because another source held it does not come back when that source swaps off. Spec `WoR.Effects.GearSwap`. | feature/B-081-gear-effects-follow-swap |
| 2026-10-27 | B-064b (Q-064): DOT ticks deal `GetDotTickDamage` (stacked value x the holder's element resistance multiplier, 1:1, +-50%); the AI's DOT lethality checks read it too. Non-elemental DOTs and share-of-max-HP DOTs (`bShareOfMaxHP`, the bar-cap DOT) unchanged. | feature/B-064b-dot-element-resistance |
| 2026-10-27 | B-032c (Q-032): DamageReflect / ReflectPhysicalDamage / ReflectSpellDamage return a share of the HP the target lost; DoubleHit skips a killed target (`UActionExecutor::ApplyHit`). | fix/B-032c-reflect-hp-lost |
| 2026-10-27 | B-042: `ProcessStartOfTurnEffects` / `ProcessEndOfTurnEffects` also drive the owner's `UWoRTurnEffectTracker` (GAS turn-counted effects), right after the enum spans expire / count. | feature/B-042-gas-turn-tracker |
| 2026-10-27 | B-042b: `FWoREffectSpecBuilder` builds a GAS spec from an `FActiveSkillEffect` (identity, stacked value, ticks); nothing in the manager calls it yet (B-042c). | feature/B-042b-gas-effect-builder |
| 2026-10-27 | B-042c: `HasEffectOfType`, `GetTotalStatModifier` and `GetTotalStatModifierForElement` read the GAS mirror for ported types when `wor.Effects.UseGAS` is 1 (default 0, Q-042c). | feature/B-042c-gas-effect-mirror |
| 2026-10-27 | B-042d: `OnDamageDealtHandler`, `OnDefenseResolvedHandler` and the turn start / end processing send `Event.Combat.*` GameplayEvents (`GAS/WoRCombatEvents.h`). | feature/B-042d-gas-combat-events |
| 2026-10-27 | B-042k: every effect type has a GAS family, so `wor.Effects.UseGAS 1` reads every type from the mirror. | feature/B-042k-gas-remaining-families |
| 2026-10-27 | B-042n: the DOT and HealthRestore ticks compute through `WoRTickMath` (same numbers); GAS ticks share it (GASSystem.md, Q-042n). | feature/B-042n-gas-dot-hot-ticks |
| 2026-10-27 | B-225: `ApplyTimingRule` in `ApplyEffect`: every timed effect counts holder turns (`FTurnSpan`, D-051); a per-turn payout (`IsPayoutType`, Start/End/Persistent timing) pays at the holder's turn start, exactly N (Q-044c, Q-063). `TickDurations` flagged obsolete. Q-225. | feature/B-225-effect-timing |
| 2026-10-27 | B-042h: at UseGAS 1 turn start / end run the tracker first and the stored copies follow it (GASSystem.md); `CountHolderTurnSpans` broadcasts after counting every span. | feature/B-042h-gas-effect-lifetime |
| 2026-10-27 | B-042x: `HasActiveDOT` / `GetEffectTags` read through `HasEffectOfType` (tags at UseGAS 1). | feature/B-042x-gas-tag-reads |
| 2026-10-27 | B-042y: DOT / HOT payouts call `PayTickThroughGAS` first (GAS tick spec at UseGAS 1), enum write as fallback. | feature/B-042y-gas-getters-hp |
| 2026-11-02 | B-042yd: EnergyRestore / EnergyDrain / DrainEnergy / RestoreEnergyPercent / DrainHP / SelfDamage / RestoreHPPercent (past its HealBlock gate) call `PayPayoutThroughGAS` first (GAS tick spec at UseGAS 1, instants included), enum write as fallback. | refactor/B-042yd-gas-payouts |
| 2026-11-02 | B-247 (A6): `USkillEffectManager::HealActor` is the one heal path (amplify + HealBlock gate) for direct heals, HOT ticks, lifesteal, drain and percent restores; each broadcasts `OnHealingDone` (lifesteal, percent and HOT did not before). The broadcast amount is the amplified heal, before the max-HP cap. | refactor/B-247-one-heal-path |
| 2026-11-02 | B-248 (A8): an element's bar-cap break name comes from `WoRGameNames::GetElementBreakName`, keyed off the trigger `BarCapTriggerResolver` fires (D-090: Water's slow is Frozen); Heal Block's default name is Heal Blocked; `GetDisplayInfo` flagged obsolete. | refactor/B-248-status-per-element |
| 2026-11-02 | B-250 (A10): one effect-bundle flatten helper for `EquipmentDataBase` and `EvolutionItemData` (8 copies before); same null-skip, partition and bundle index. | refactor/B-250-bundle-flatten |
| 2026-11-02 | B-267 (D-054, Q-267): `ModifyEnergyCost` / `ModifyTurnSpeed` take their sign and buff / debuff class from the target's side at apply (`ApplyEffect`); `IsDebuff` no longer lists them unconditionally; text follows `FSkillEffectPayload::GetClassifyingMagnitude`. | fix/B-267-sign-aware-cost-speed |
| 2026-11-02 | B-268 (D-056, Q-268): `SkillEffectClassification::ResolveLegacyAlias` (CritDebuff -> CritChanceDebuff at apply), `HasNoReader` (EnergyDebuff, RandomDebuff: validation warns) and `IsRetired` (SpeedBuff / SpeedDebuff: refused); the dead types are `meta=(Hidden)` and the unreachable trigger cases flagged obsolete. | fix/B-268-dead-effect-types |
| 2026-11-02 | B-300 (ET-17): `ProcessTriggerEffects` latches only threshold triggers (`SkillTriggerUtils::IsThresholdTrigger`), so On Turn Start / End fire every event and spend a charge each time. It now claims the effects to fire first, then fires each from a **copy**: `ApplyEffectLogic` gets that copy, so a write to the effect during its own apply is lost (the charge is consumed on the live entry afterwards); an effect removed earlier in the pass is skipped. Spec `WoR.Effects.TurnTriggerRepeat`. | fix/B-300-turn-triggers-every-turn |
| 2026-11-02 | B-042ye: `GetHeldEffects` / `PreviewDotTickDamage` (GAS at UseGAS 1) for per-effect reads; `GetBuffCount` / `GetDebuffCount` count the held list. | refactor/B-042ye-gas-effect-reads |
| 2026-11-03 | B-249 (A9): `SkillEffectClassification::GetElementImmunityType` is the one element -> GrantXxxImmunity map; `UItemExecutor`'s resist-or-immunity items and `UStatusBuildupManager`'s element-immunity gate read it (their private copies removed); its GAS tag rows match (spec `WoR.Effects.ElementImmunityMap`). Same behaviour. | refactor/B-249-element-immunity-map |
| 2026-11-03 | B-275 (S9, Q-275): element-keyed members `GrantElementImmunity` and `ApplyDOTOnHit` (appended). `SkillEffectClassification::ResolveKeyed` turns them into the old member at build time (`BuildRuntimeFromPayload`): immunity via `GetElementImmunityType`, Fire / Water DoT on hit to Burn / Chill; any other element stays keyed and deals a DoT of its element on hit. Payload element None or Generic takes the cast element. Text, names and GAS families added; old members kept. Spec `WoR.Effects.Keyed`. | refactor/B-275-keyed-effects |
| 2026-11-08 | B-383 (D-166): `EDamageScope` (All / Physical / Spell / Element) on `FSkillEffectPayload` and `FActiveSkillEffect` (`BuildRuntimeFromPayload` copies it; the Element scope keys to the payload's element, else the cast element); `GetTotalStatModifierForHit` sums a type's effects whose scope matches a hit; the GAS identity carries the scope (`SumMagnitudeForHit`). | feature/B-383-damage-scopes-cloud (unbuilt) |
| 2026-11-09 | B-064a: `ESkillEffectType::IceBreak` appended (a break trigger, never stored: its row applies Water's slow plus damage); named "Ice break" (placeholder, Q-064a2), worded in `EffectText`, a debuff in `SkillEffectClassification::IsDebuff`, mirrored as `UWoRGE_Periodic` beside `BurstDamage`. `USpellData::bDealsIce` gives a Water spell's hits the Ice hit kind. | `feature/B-064a-ice-cloud` (UNBUILT) |
| 2026-11-09 | B-170d (Q-170f, Q-170g, Q-170e, Q-170d2): `ESkillEffectType` appends `GainActions`, `LoseActions`, `MaxActionsBuff`, `MaxActionsDebuff` (`SkillEffectClassification::IsActionChange`; GAS: Gain / Lose in `UWoRGE_Action`, the Max pair in the summed stat modifiers). `ApplyEffect`: a Gain / Lose with Duration 0 takes the instant lane (`ApplyEffectLogic` changes the bank; a gain may pass Max), with Duration N it waits on the holder (`UCharacterDataComponent::AddWaitingActionChange`), never stored; a permanent one is refused. `ExtraAction` is shown as Extra Turn. `BreakTable::ActionPipsRows` / `For(Trigger, bActionPips)`: with the fight's latched action pips Water slows Spell Speed only, Wind slows Action Speed and waits -1 action (a new gust only, no delay), Ice also takes 1 action at once (`ApplyTriggeredSkillEffect`). `EffectText` lines for the four types and the pips-mode Wind / Ice breaks. Specs `WoR.Combat.ActionEffects`, `WoR.Effects.StatusBreaks`, `WoR.Text.Effects`. | `feature/B-170d-action-effects-cloud` (UNBUILT) |
| 2026-11-09 | B-170g (Q-170h, Q-170g2): the Turn Speed family (`TurnSpeedBuff`, `TurnSpeedDebuff`, `ModifyTurnSpeed`) is retired for new authoring: `SkillEffectClassification::IsTurnSpeedFamily`, and `UEffectDefinition::IsDataValid` **warns** on it (an error once B-170h deletes the speed timeline's reads; the entries stay, append-only, flagged OBSOLETE). The D-056 error no longer recommends the Turn Speed pair. `wor.Data.ListTurnSpeed` lists what is left. | `feature/B-170g-turn-speed-retire-cloud` (UNBUILT) |
| 2026-11-12 | Q-064a2 (Crown) / Q-064a3: every break shows "<Element> Break" and every DoT "<Element> DoT" (`WoRGameNames::FormatBreakName` / `FormatDoTName` / `GetElementDoTName` / `GetIceName`); the bar-cap path names its effect with `SkillEffectDisplayNames::GetBreakDisplayName`, so a plain DoT no longer takes its element's break name; the on-hit and Garnet DoTs take their element's DoT name; "Frozen" / "Frost Bite" gone. | fix/B-064a-crown-answer-cloud |
| 2026-11-22 | **B-580 (D-253): death takes buffs and debuffs.** `RemoveEffectsOnDeath(Target)` removes every effect that does not `SurvivesDeath` and empties the status bar; `UCharacterDataComponent::CheckDeath` calls it before `OnDied`. **How "part of the character" is marked (checked before choosing the filter):** every passive from gear (weapon, adapter, apparel, the innate evolution) goes through `ApplyEquipmentEffects`, which sets `bFromGear`; boss phase and gate passives set it too; so do gear triggers that target the wearer. Permanence is the authored `bPermanent`. No stored effect is an aura (ET-48), and no flag marks one. So the filter is `bFromGear && bPermanent`: a timed buff the wearer's gear gave goes, and a permanent buff from a skill goes. `FActiveSkillEffect::bDeathSaveTakesEffects` (Sapphire's ward) makes a Last Stand's save count the Healing Boost and then clear; `DoesNextLastStandTakeEffects` asks before the charge is consumed. Other Last Stands are unchanged. Spec `WoR.Combat.DeathAndRevival`. | `feature/B-580-death-and-revival` |
| 2026-11-22 | **B-580, what the death clear reaches (the brain's read, each with a spec).** (1) `ApplyEffect` runs a new effect's first fire on a copy and finds the stored one again by identity: a first tick can kill the holder or trigger Sapphire's save, which empties the store the old code still held a reference into. An effect its own first fire took away is not announced as applied. (2) `ApplyEffect` refuses, on a dead character, anything that would not survive a death; `AddStatusBuildupForHit` refuses buildup on the dead. So a killing blow's debuff, an on-hit burn and its buildup no longer land on the corpse. (3) `RemoveEffectsOnDeath` also clears the two other buff stores: absorbers on `UWoRTurnEffectTracker` (`RemoveAbsorbsOnDeath`; `FWoRAbsorbCharge::bPartOfCharacter`, set from `SurvivesDeath` when the absorber is applied, keeps a permanent gear one) and `ClearWaitingActionChanges`. (4) `ApplyHit` reads the target's reflect percents before the damage (`GetReflectPercent`), so the hit that kills is still reflected (Q-032). **Audit of other reads of the target's effects after a hit's damage:** `OnDamageDealtHandler` reads the attacker's effects only and applies on-hit DOTs and a crit stun to the target (now refused on the dead); the skill's own effect payloads are applied after the damage (same); `Event.Combat.Hit` reaches the target's GAS reactions after the damage, so a saved target's non-gear reactions to that hit are already gone; On Guard and DoubleHit already check the target is alive. Known and left: a debuff carried by the hit that triggered Sapphire's save lands after the save cleared, so the saved character keeps it. | `feature/B-580-death-and-revival` |
| 2026-11-25 | **B-621 (Q-621).** `GetEffectTargets`: a single **Ally** payload lands on the action's target when it is on the user's side (the picked ally), else on the user as before (it was always the user). This also reaches `SkillEffectManager`'s triggered effects, whose "target" is the other actor in the exchange: an ally there now gets the payload. The executor's no-damage Self / Ally skip (`SupportSkillRules::IsFriendlyNoDamageSkill`, ability and spell path) feeds its targets straight into `AffectedTargets`, so their effects apply at finalize with no defense window. `USkillDataBase::PostLoad`: the TargetType redirects are retired; a migrated skill left at Enemy takes Self / Ally / Anyone back from `LegacyTargetType`, which is then cleared. | `fix/B-621-self-buff-targettype` |
| 2026-12-01 | **S-8.** The cast path's per-payload value (`ActionExecutor.cpp` RuntimeValue) reads **Value** when Magnitude is 0, as the card text (`EffectText.cpp:79`) and the item / reaction core (`ActiveSkillEffect.h:242`) already did; a payload with a Magnitude is unchanged. So a heal over time authored Value 8 heals 8 HP a turn, and a RestoreHPPercent Value 25 heals 25%. `UEffectDefinition::IsDataValid` warns on a restore payload (Heal, HealthRestore, RestoreHPPercent, EnergyRestore, RestoreEnergyPercent) with Value and Magnitude both 0, or both set. | `fix/S-8-heal-payload-value` |
| 2026-12-01 | **S-14b.** The drain (`ActionExecutor.cpp` [F]: a restore that scales with damage dealt, OnHit) and `UAbilityData::IsDataValid`'s drain-without-OnHit warning use `SkillEffectClassification::IsHealthRestore` / `IsEnergyRestore`, so a `DrainPercent` on Heal, RestoreHPPercent or RestoreEnergyPercent with an OnHit source now drains instead of its own restore, as a flat HealthRestore / EnergyRestore already did (before, the drain was ignored and the normal restore applied). An asset authored that way changes behaviour; none was checked (Content not readable here). Spec in `WoR.Data.Validation`. | `fix/S-14b-restore-checks` |
| 2026-12-02 | **S-60 (ET-47).** `ApplyEffectLogic` handles plain `Cleanse`: it shares `CleanseSelf`'s case (`RemoveAllDebuffs` on the holder; gear effects stay, ET-46). Before, the type did nothing. Spec in `EffectsBaselineSpec`. | `fix/S-60-boss-heal-cleanse-labels` |
| 2026-12-08 | **S-131.** A cast effect's `EffectName` is its effect bundle's `UEffectDefinition::DisplayName` when set (Pin's `DA_Effect_Pin_Slow`: "Pinned"), else "<skill> Effect" as before: `FGatheredEffect::DisplayName`, filled by `USkillDataBase::GetAllEffectsGathered`, read in `ActionExecutor` [J]. It reaches the log, `wor.Effects.PrintAll` and the old character panel; the new battle HUD's chips, status tooltip and Intel rows name an effect by its type (`WoRGameNames::GetSkillEffectTypeName`, D-062), unchanged. `EffectName` stays an FString (the FText is read once at apply). Item gathers (`EffectBundles::GatherWithIds`) carry no name yet. Spec `WoR.Combat.ActionEffects` (S-131). |
| 2026-12-08 | **S-135.** `UCharacterDataComponent::ServerHeal` returns the heal it gave after the boss cap (S-79, 15% of max HP); `HealActor`, the heal-over-time tick and the drain fallback broadcast that, so the popup and `OnHealingDone` show what landed (Cauterize: +54, was +90). Overheal past max HP was not subtracted (S-137 fixed it). A heal on a dead target, or with no authority, now gives 0, so no popup (it used to show the raw amount). Spec `WoR.Boss.TurnCaps` (S-135). | `fix/S-135-heal-popup` |
| 2026-12-08 | **S-137.** `ServerHeal` returns the HP really gained (after the boss cap and up to max HP), so every heal popup and `OnHealingDone` (`HealActor`, heal-over-time ticks, drains, items, lifesteal) shows only what was missing: the boss 24 HP down gains +24, not +54; a heal at full HP gains 0 and shows no popup. Most RPGs (Expedition 33 too) show the real gain. Spec `WoR.Boss.TurnCaps` (S-137). | `fix/S-137-heal-shows-gain` |
