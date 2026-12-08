// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/EActionType.h"
#include "Combat/Actions/ActionPipsRules.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Definitions/ESpellSource.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/Damage/WoRHitKind.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/FlawlessParry.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Infusion/EChargeInfusionType.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Combat/Defense/DefenseDifficulty.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "ActionStructs.generated.h"

class USpellData;
class UAbilityData;
class USkillDataBase;

/**
 * FAction
 * Represents a combat action to be executed
 * Filled by UI/AI and passed to ActionExecutor
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FAction
{
	GENERATED_BODY()

	/** Type of action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	EActionType ActionType = EActionType::None;

	/** Target(s) of the action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	TArray<AActor *> Targets;

	/** Spell data (if ActionType == Spell) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Data")
	USpellData *SpellData = nullptr;

	/** Item crystal identity (when ActionType == Item).
	 *  The slot index in the active loadout is not carried — ActionExecutor
	 *  finds the matching slot by FCrystalId at execution time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Data")
	FCrystalId ItemData;

	/** Source of spell (Innate, Ring, Evolution, Item) - determines post-cast logic */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Spell")
	ESpellSource SpellSource = ESpellSource::Innate;

	/** D-301 point 3: the Broken Darkness pool tab the spell was picked from (Darkness or the absorbed element), so a
	 *  Generic spell listed in both casts in that tab's element. None: not picked from a tab (the AI). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Spell")
	ESpellElement BDCastPool = ESpellElement::None;

	/** Unified skill data for attacks AND abilities (the merged pointer; base type — every instance is a
	 *  UAbilityData, with bIsAttack=true for basic attacks). The sole non-spell skill pointer after the
	 *  attack/ability merge; USkillDataBase::IsAttack() distinguishes a basic attack from a slottable
	 *  ability. Set at every construction site; read via ResolveActionSkill. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Data")
	USkillDataBase *SkillData = nullptr;

	/** True only on the fire-time resubmission of a deferred activation (D8 —
	 *  set by the Stage 8c fire path). Costs were paid at ARM: the cost paths
	 *  (CalculateActionEnergyCost / ApplyCommitCosts) skip when this is set, and
	 *  the arm interception ignores the action's ActivationDelay so the fire
	 *  executes instead of re-arming. */
	UPROPERTY()
	bool bIsDeferredFire = false;

	// ==================== INFUSION OPTIONS ====================

	/** Selected infusion source - determines element and weapon stat trade-off
	 *  Set by player via Combat Menu BEFORE charging */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Infusion")
	EInfusionSourceOption SelectedSource = EInfusionSourceOption::None;

	/** D-271 (B-593): an Ice infusion from SelectedSource. Only a Water source honours it: the hits deal Ice (the Ice
	 *  hit kind, the Ice bar) and the infusion costs ICE_INFUSION_COST_MULTIPLIER more, except on a spell marked
	 *  Deals Ice. Ignored at level 0 or on a source that isn't Water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Infusion")
	bool bIceInfusion = false;

	/** Spell charge infusion level (0 = none, 1 = status boost, 2 = damage boost)
	 *  L1: 1.5x size, +50% status buildup, base damage
	 *  L2: 2.0x size, base status, +30% damage
	 *  Set by hold-to-charge for SPELLS */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Infusion", meta = (ClampMin = "0", ClampMax = "2"))
	int32 SpellInfusionLevel = 0;

	/** Ability charge infusion level (0 = none, 1 = status boost, 2 = damage boost)
	 *  L1: +status buildup from SelectedSource (physical or element)
	 *  L2: +30% damage, no status
	 *  Set by hold-to-charge for ABILITIES */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Infusion", meta = (ClampMin = "0", ClampMax = "2"))
	int32 AbilityInfusionLevel = 0;

	// ==================== HELPERS ====================

	bool IsValid() const
	{
		if (ActionType == EActionType::None)
			return false;
		if (ActionType == EActionType::Spell && !SpellData)
			return false;
		// Attacks folded into Ability (attack/ability merge); both validate via the merged SkillData
		// pointer (set at construction alongside the legacy AbilityData/AttackData).
		if (ActionType == EActionType::Ability && !SkillData)
			return false;
		return true;
	}

	bool RequiresTarget() const
	{
		return ActionType != EActionType::Defend &&
			   ActionType != EActionType::Flee &&
			   ActionType != EActionType::SwitchWeapon &&
			   ActionType != EActionType::EndTurn;
	}

	/** B-170c (Q-170b, Q-170c): the banked actions this costs. A skill or spell its asset's ActionCost, an item
	 *  its table cost; Defend DEFEND_COST (B-645); End Turn, a switch and a ritual's fire (paid at arming) are free;
	 *  Flee is 0 here and spends the whole bank (D-282, ACombatOrchestrator::PayActionCost).
	 *  Body in ActionStructs.cpp (needs the skill and item types). */
	int32 GetActionCost() const;

	/** B-645 (D-282): the category this counts toward (ActionPipsRules::CanUseCategory): Skill for an attack, ability or
	 *  spell (arming a ritual too), Utility for an item or Flee, Defend for Defend, Free for the rest and a ritual's fire. */
	EWoRActionCategory GetActionCategory() const;

	// Body in ActionStructs.cpp — needs USkillDataBase's full type to call SkillData->IsAttack() for the
	// "Basic Attack" vs "Ability" label (the forward declaration here can't reach the virtual).
	FString GetActionName() const;

	/** Is spell charge infusion active? */
	bool IsSpellInfused() const
	{
		return SpellInfusionLevel > 0;
	}

	/** Is ability charge infusion active? */
	bool IsAbilityInfused() const
	{
		return AbilityInfusionLevel > 0;
	}

	/** Get the active charge level for current action type */
	int32 GetChargeLevel() const
	{
		if (ActionType == EActionType::Spell)
		{
			return SpellInfusionLevel;
		}
		else if (ActionType == EActionType::Ability)
		{
			return AbilityInfusionLevel;
		}
		return 0;
	}

	/** Is using physical source (weapon stats apply)? */
	bool IsPhysicalSource() const
	{
		return SelectedSource == EInfusionSourceOption::Raw;
	}

	/** Is using elemental source (weapon stats don't apply)? */
	bool IsElementalSource() const
	{
		return SelectedSource != EInfusionSourceOption::Raw && SelectedSource != EInfusionSourceOption::None;
	}
};

/**
 * FActionValidationResult
 * Result of validating an action before execution
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FActionValidationResult
{
	GENERATED_BODY()

	/** Is the action valid to execute? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	bool bIsValid = false;

	/** Error message if not valid (shown to player) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	FString ErrorMessage;

	/** Energy cost that would be spent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Validation")
	int32 EnergyCost = 0;

	// Constructors
	FActionValidationResult() = default;
	FActionValidationResult(bool bValid, const FString &Error = TEXT(""), int32 Cost = 0)
		: bIsValid(bValid), ErrorMessage(Error), EnergyCost(Cost) {}
};

/**
 * FActionResult
 * Result of executing an action
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FActionResult
{
	GENERATED_BODY()

	/** Was execution successful? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	bool bSuccess = false;

	/** What type of action was executed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	EActionType ActionType = EActionType::None;

	/** Who executed the action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	AActor *Executor = nullptr;

	/** Who was affected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	TArray<AActor *> AffectedTargets;

	/** Energy spent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	int32 EnergySpent = 0;

	/** Total damage dealt (sum across all targets) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	int32 TotalDamageDealt = 0;

	/** Total healing done (sum across all targets) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	int32 TotalHealingDone = 0;

	/** Was any hit a critical? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	bool bWasCritical = false;

	/** Did any target die from this action? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	bool bCausedDeath = false;

	/** Status effects applied to targets */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	int32 StatusEffectsApplied = 0;

	/** Error message if failed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result")
	FString ErrorMessage;

	// ==================== INFUSION TRACKING ====================

	/** Which source option was selected */
	UPROPERTY(BlueprintReadOnly, Category = "Result|Infusion")
	EInfusionSourceOption SourceOptionUsed = EInfusionSourceOption::None;

	/** Whether weapon stats were applied */
	UPROPERTY(BlueprintReadOnly, Category = "Result|Infusion")
	bool bWeaponStatsApplied = false;

	// ==================== DEFENSE SYSTEM DATA ====================

	/**
	 * Final spell/attack size for defense calculations
	 * Used by DefenseSystem to determine if dodge is viable
	 * Size > DodgeThreshold means dodge fails, must Block/Parry
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result|Defense")
	float AttackSize = 0.0f;

	/** Base damage before defense applied (for defense calculations) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result|Defense")
	int32 BaseDamageBeforeDefense = 0;

	/** Element of the attack (for resistance calculations); None until resolved */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Result|Defense")
	ESpellElement AttackElement = ESpellElement::None;

	// Per-target damage breakdown (for UI/logging)
	TMap<AActor *, int32> DamagePerTarget;
};
// ==================== ASYNC EXECUTION CONTEXT ====================

/** Per-hit hybrid flags (B1), resolved from the authored FDamageSplitEntry / FSkillCastEntry into a
 *  per-index table parallel to ResolvedDifficulty. Read by ImpactIndex (melee) / CastEntryIndex (spell). */
USTRUCT()
struct FResolvedHitFlags
{
	GENERATED_BODY()

	bool bIgnoreDamage = false;
	bool bIgnoreStatus = false;
	bool bInterruptable = false;
};

/**
 * FPendingDefenseContext
 * Tracks a single target's pending defense resolution during async action execution
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FPendingDefenseContext
{
	GENERATED_BODY()

	/** Target awaiting defense resolution */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	TWeakObjectPtr<AActor> Target;

	/** Attacker who initiated the attack */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	TWeakObjectPtr<AActor> Attacker;

	/** Base damage before defense */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 BaseDamage = 0;

	/** Attack size for dodge calculations */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	float AttackSize = 1.0f;

	/** Element of the attack; None = non-elemental */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	ESpellElement Element = ESpellElement::None;

	/** Number of hits to apply */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 HitCount = 1;

	/** Count-based window close (Stage 1): landed-impact tally for this defender,
	 *  incremented by each landed impact from ANY source (melee Impact notify today;
	 *  projectile arrival / AOE resolution / beam tick at Stage 6). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 ImpactsLanded = 0;

	/** Expected impacts for this defender — the count the window closes at
	 *  (ImpactsLanded == ExpectedImpacts). Set by the OPENER per attack type, NOT
	 *  hardcoded to HitCount: melee = HitCount; single projectile = 1; barrage =
	 *  FSkillCastEntry::Count (Stage 6). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 ExpectedImpacts = 0;

	/** Per-impact apply (Stage 2): the SINGLE action-level defense result, stashed at
	 *  the first impact (or from the close result for non-melee) so each impact applies
	 *  its ResolvedDamageSplit share against it. Light copy of FDefenseResult — avoids
	 *  including DefenseSystem.h here. bResultResolved gates idempotent stashing. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EDefenseType ResolvedDefenseType = EDefenseType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 ResolvedFinalDamage = 0;

	/** B-293d: the share of the impact Guard let through (1 unguarded), for the damage floor. */
	float ResolvedGuardFactor = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bResolvedSuccess = false;

	/** Stage 3: did THIS impact's matched input land inside the perfect-timing window?
	 *  Per-impact transient — overwritten by each ResolveImpactDefense call (melee path);
	 *  drives the OnDefensePerfect broadcast and future perfect-defense payoffs (content). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bResolvedPerfect = false;

	/** B-367: THIS impact's success was a luck dodge (D-085), not the player's timing: it stops no interrupt point. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bResolvedLuckDodge = false;

	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bResultResolved = false;

	/** B-042j3 (D-092 rule 8): this impact went unguarded, so its outcome (On Take Damage) is broadcast after the
	 *  hit, and only when the hit did damage (an impact the absorbers stopped fires none). Per-impact transient. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bTakeDamageOutcomePending = false;

	/** The attack's base energy cost for that deferred broadcast (OnDefenseResolved's AttackEnergyCost). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	float PendingAttackEnergyCost = 0.0f;

	/** B-365 (D-158): this defender's judged and perfect hits of the attack, for the Flawless Parry. */
	FlawlessParry::FTally FlawlessTally;

	/** Can this attack crit? */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	bool bCanCrit = true;

	/** Damage per hit (for multi-hit attacks) */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 DamagePerHit = 0;

	/** Window duration from attack data */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	float WindowDuration = 0.3f;

	/** Action category — drives ApplyHit damage-stat selection in ApplyDamageAfterDefense.
	 *  Plumbed through from the window-opening orchestrator so the post-defense applicator
	 *  knows whether to read SpellDamage (Spell) or RawDamage (Ability/Attack). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EActionType ActionType = EActionType::None;

	/** S-128: a projectile carries this defender's hit (a spell's or a weapon ability's), so the window waits for its
	 *  arrival past the animation end, and the arrival lands the hit with its defence word. */
	bool bLandsOnArrival = false;

	/** Current impact's hybrid per-hit flags (B1), stashed from ResolvedHitFlags[ImpactIndex] /
	 *  ResolvedCastFlags[CastEntryIndex] at the resolve site just before ApplyOneImpact — so ApplyOneImpact
	 *  reads them index-agnostically. bInterruptable is read here but consumed by the interrupt logic (B2). */
	bool bIgnoreDamage = false;
	bool bIgnoreStatus = false;
	bool bInterruptable = false;

	/** Infusion level (0–2) carried through to FActionHitInput. Spells/abilities populate
	 *  from Action.SpellInfusionLevel/AbilityInfusionLevel; attacks pass 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 InfusionLevel = 0;

	/** Selected infusion source. Plumbed through for future buildup routing (Phase C). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EInfusionSourceOption SelectedSource = EInfusionSourceOption::None;

	/** Base per-target buildup carried into ApplyDamageAfterDefense. Defense outcome
	 *  modifies this before it reaches ApplyHit (Phase C1 — spells only). */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	int32 BaseStatusBuildup = 0;

	/** Physical damage type carried through the defense pipeline. Drives bar-cap
	 *  trigger resolution when Element is Generic (Session Y). None for spells
	 *  and abilities. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	EPhysicalDamageType PhysicalDamageType = EPhysicalDamageType::None;

	/** B-273b: what the hit deals when it isn't the pair's own type (Ice, keyed Water); None keeps the pair's.
	 *  Carried into FActionHitInput by ApplyOneImpact. Not a UPROPERTY: Blueprints see the pair as before. */
	EWoRDamageType DealtTypeOverride = EWoRDamageType::None;

	FWoRHitKind GetHitKind() const { return FWoRHitKind::FromPair(Element, PhysicalDamageType, DealtTypeOverride); }

	/** Unique ID for this defense context */
	UPROPERTY(BlueprintReadOnly, Category = "Defense", Meta = (IgnoreForMemberInitializationTest))
	FGuid ContextId;

	FPendingDefenseContext()
	{
		ContextId = FGuid::NewGuid();
	}
};

/**
 * FActionExecutionContext
 * Tracks an entire async action execution across multiple targets
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FActionExecutionContext
{
	GENERATED_BODY()

	/** Unique ID for this action execution */
	UPROPERTY(BlueprintReadOnly, Category = "Execution", Meta = (IgnoreForMemberInitializationTest))
	FGuid ExecutionId;

	/** The action being executed */
	UPROPERTY(BlueprintReadOnly, Category = "Execution")
	FAction Action;

	/** Actor executing the action */
	UPROPERTY(BlueprintReadOnly, Category = "Execution")
	TWeakObjectPtr<AActor> Executor;

	/** Running result (updated as defenses resolve) */
	FActionResult PartialResult;

	/** Pending defense contexts per target */
	TMap<TWeakObjectPtr<AActor>, FPendingDefenseContext> PendingDefenses;

	/** Count-based close (Stage 1): set true when the hitting animation (the Skill
	 *  montage leg) ends. The melee window closes at the LATER of (ImpactsLanded ==
	 *  ExpectedImpacts) AND this — for melee the animation is normally the later
	 *  signal, so Skill-end reconciles/closes the count-based windows. */
	UPROPERTY(BlueprintReadOnly, Category = "Execution")
	bool bAnimationFinished = false;

	/** Is execution still in progress? */
	UPROPERTY(BlueprintReadOnly, Category = "Execution")
	bool bInProgress = false;

	/** Maximum time to wait for all defenses (prevents soft-lock) */
	UPROPERTY(BlueprintReadOnly, Category = "Execution")
	float TimeoutDuration = 10.0f;

	/** Time execution started */
	double StartTime = 0.0;

	/** Per-action stat modifiers accumulated from all active sources
	 *  (Reality innate, Reality slotted, Reality infused, Evolution slotted,
	 *  Evolution infused). Read by damage/status/animation/movement consumers. */
	FActionStatModifiers ActionMods;

	/** B-357d (D-147): the gear evolutions' lasting passives this action put on its executor (an L2 action from the
	 *  item holding them, ULoadoutComponent::GetGearEvolutionPassivesForAction); taken off at FinalizeAsyncAction. */
	UPROPERTY()
	TArray<FGatheredEffect> GearEvolutionPassives;

	/** Infusion HP cost computed at COMMIT (commit-time CurrentHP, unclamped) and
	 *  deducted at FinalizeAsyncAction — after the infused effect, damage and
	 *  animation resolve — so a lethal cost kills the caster only once the action
	 *  has landed. Stashed (not recomputed at finalize) so the deducted value is
	 *  identical to commit even if the caster loses HP mid-action (e.g. reflected
	 *  damage). 0 when the action pays no infusion HP. */
	int32 PendingInfusionHPCost = 0;

	/** B-435 (D-174): the same-element sources this action uses, resolved once at commit (ApplyCommitCosts) before any
	 *  wear, so a gem worn to 0 by its own commit wear still counts for this action's EP spend and buildup. */
	TArray<EInfusionSourceOption> InfusionStack;
	bool bInfusionStackResolved = false;

	/** Per-hit damage percent table (length HitCount, sums to 100), resolved
	 *  once in FinalizeDamageInputs from the skill's DamageSplit (D1). Stash
	 *  only for now — the fused-montage runner (Stage 12) consumes it; the
	 *  legacy even-split paths ignore it. */
	TArray<float> ResolvedDamageSplit;

	/** Per-impact resolved defense difficulty (no Inherit — concrete Easy/Medium/Hard). Read at
	 *  ResolveImpactDefense by ImpactIndex. Melee live; spell deliveries Stage 6. Resolved once in
	 *  FinalizeDamageInputs in lockstep with ResolvedDamageSplit (same HitCount, same skill). */
	TArray<FDefenseDifficultyTriple> ResolvedDifficulty;

	/** Per-cast-entry resolved defense difficulty (spells), indexed by cast-entry index. Populated at
	 *  ExecuteSpellAsync; read per-impact at projectile arrival (Stage 6 cluster 4). Parallel to
	 *  ResolvedDifficulty (which is melee, impact-ordinal-indexed) — distinct index semantics, kept
	 *  separate deliberately. */
	TArray<FDefenseDifficultyTriple> ResolvedCastDifficulty;

	/** Per-hit / per-cast-entry resolved hybrid flags (B1). ResolvedHitFlags = melee, indexed by
	 *  ImpactIndex (built in FinalizeDamageInputs from DamageSplit, HitNumber-matched, sparse→full).
	 *  ResolvedCastFlags = spell, indexed by CastEntryIndex (built in ExecuteSpellAsync, per CastArray
	 *  entry). Parallel to ResolvedDifficulty / ResolvedCastDifficulty; stashed onto the per-target
	 *  context at the resolve site (StashHitFlags) just before ApplyOneImpact. */
	TArray<FResolvedHitFlags> ResolvedHitFlags;
	TArray<FResolvedHitFlags> ResolvedCastFlags;

	/** Cross-target interrupt tally for the CURRENT interruptable cast entry (choke point). Survives the
	 *  per-defender CloseDefenseWindow that removes the context, so "did ALL targets Perfect Guard this choke
	 *  point?" can be evaluated after every target has resolved. Reset per interruptable entry (first-pass-
	 *  wins). Spell-only — melee uses the live-context AllInterruptSucceeded; burst is deferred. */
	TMap<TWeakObjectPtr<AActor>, bool> ChokeOutcomes;	// target → Perfect Guarded (B-367b)
	int32 ChokeExpectedCount = 0;						// # targets for this choke (0 = no active choke)
	int32 ChokeCastEntryIndex = INDEX_NONE;				// which cast entry is the active choke
	/** B-367 (D-161): targets that perfectly defended a choke point with every hit so far perfect, kept past their
	 *  window's close so the interrupt can report each one's Flawless Parry. */
	TSet<TWeakObjectPtr<AActor>> ChokeFlawless;

	FActionExecutionContext()
	{
		ExecutionId = FGuid::NewGuid();
	}

	/** Check if all defenses are resolved */
	bool AreAllDefensesResolved() const
	{
		return PendingDefenses.Num() == 0;
	}

	/** Get number of pending defenses */
	int32 GetPendingCount() const
	{
		return PendingDefenses.Num();
	}
};
/**
 * FCombatHitResult
 * Result of a single hit on a single target
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FCombatHitResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	AActor *Target = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	int32 DamageDealt = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	int32 HealingDone = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bWasCritical = false;

	// OBSOLETE (B-277): bWasBlocked / bWasParried / bWasDodged are never written in C++; EDefenseType says which
	// defense landed. Kept until Crown checks no Blueprint reads them, then one EDefenseType field replaces them
	// (B-105 era).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bWasBlocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bWasParried = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bWasDodged = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bTargetDied = false;
};

/**
 * FActionHitInput — describes one hit applied to one target. The unified
 * input shape consumed by UActionExecutor::ApplyHit (added in Phase A of the
 * ApplyHit consolidation; see docs/analysis/Codebase_Analysis_Pass2_ApplyConsolidation.md).
 *
 * Single-hit by contract. For multi-hit attacks, BaseDamage is the already-split
 * per-hit value; the per-impact defense path (ResolveImpactDefense -> ApplyOneImpact)
 * calls ApplyHit once per impact. Per-hit-independent crit and death-break semantics
 * live there.
 *
 * Population rules per orchestrator (Session Y: trigger type resolves in
 * UStatusBuildupManager from Element + PhysicalDamageType — no StatusType is
 * plumbed through the pipeline anymore):
 *
 *   ExecuteSpellAsync:
 *     - ActionType = Spell
 *     - Element = Spell->Element
 *     - BaseStatusBuildup = Spell->CalculateStatusBuildup(...) (if non-raw)
 *     - PhysicalDamageType = None (spells have no physical type)
 *
 *   ExecuteSkillAsync (attacks + abilities — post attack/ability merge both
 *   are UAbilityData; ActionType = Ability, IsAttack() discriminates):
 *     - Element = bIsInfused ? Attacker.InnateElement : None
 *     - BaseStatusBuildup = the skill's own authored buildup
 *     - PhysicalDamageType = AbilityData->PhysicalDamageType (the skill's
 *       own authored type — Cluster C moved the field off the weapon; a
 *       None logs a warning and suppresses the physical trigger)
 *
 *   (ExecuteAttackWithInfusion on UWeaponManager was deleted in Phase C2 —
 *    its only in-source caller had zero live triggers; sync attacks now warn
 *    and fail-result on nullptr AttackData instead of delegating.)
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FActionHitInput
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit")
	AActor *Attacker = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit")
	AActor *Target = nullptr;

	/** Drives damage-stat selection (Spell → SpellDamage; Ability/Attack → RawDamage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit")
	EActionType ActionType = EActionType::None;


	/** Pre-calculation per-hit damage value. 0 if this hit deals no damage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit|Damage")
	int32 BaseDamage = 0;

	/** B-293d: the share of the hit Guard let through (1 unguarded); BaseDamage is already guarded. */
	float GuardFactor = 1.0f;

	/** S-27: the defender Perfect Guarded this hit (it plays no hit reaction). */
	bool bPerfectGuard = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit|Damage")
	bool bCanCrit = true;

	/** None when the hit carries no element. Drives element-interaction and
	 *  per-element resistance routing on the buildup side. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit")
	ESpellElement Element = ESpellElement::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit|Infusion")
	int32 InfusionLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit|Infusion")
	EInfusionSourceOption SelectedSource = EInfusionSourceOption::None;

	/** Pre-calculation per-hit buildup value. 0 if this hit applies no buildup. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit|Buildup")
	int32 BaseStatusBuildup = 0;

	/** Physical damage type. Drives bar-cap trigger when Element is Generic
	 *  (Session Y). None for spells/abilities; populated for weapon attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit|Buildup")
	EPhysicalDamageType PhysicalDamageType = EPhysicalDamageType::None;

	/** B-273b: what the hit deals when it isn't the pair's own type (Ice, keyed Water); None keeps the pair's, so
	 *  every existing caller is unchanged. ApplyHit hands the damage and the buildup the hit kind. Not a UPROPERTY. */
	EWoRDamageType DealtTypeOverride = EWoRDamageType::None;

	FWoRHitKind GetHitKind() const { return FWoRHitKind::FromPair(Element, PhysicalDamageType, DealtTypeOverride); }

	/** Per-action stat modifiers (Reality + Evolution + future per-action buffs).
	 *  Explicit on the input rather than implicit via CurrentExecutionContext —
	 *  closes audit risk #7 from the Phase 2 Apply-Consolidation map. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action Hit")
	FActionStatModifiers ActionMods;

	/** Reentrancy guard for DoubleHit skill-effect. Set true on the second hit
	 *  ApplyHit dispatches to itself so the DoubleHit check doesn't loop. */
	UPROPERTY(BlueprintReadWrite, Category = "Action Hit")
	bool bIsDoubleHit = false;
};