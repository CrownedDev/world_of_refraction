// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "UObject/ObjectKey.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "GameplayTagContainer.h"
#include "SkillEffectManager.generated.h"

class UCharacterDataComponent;
class URingData;
enum class ESkillCheck : uint8;
struct FSkillConditionGroup;

// D-011
struct FWoRFiredOnceKey
{
	TObjectKey<AActor> Holder;
	int32 EffectID = 0;
	int32 SourceKey = 0;

	bool operator==(const FWoRFiredOnceKey &Other) const
	{
		return Holder == Other.Holder && EffectID == Other.EffectID && SourceKey == Other.SourceKey;
	}

	friend uint32 GetTypeHash(const FWoRFiredOnceKey &Key)
	{
		return HashCombine(HashCombine(GetTypeHash(Key.Holder), GetTypeHash(Key.EffectID)), GetTypeHash(Key.SourceKey));
	}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEffectApplied, AActor *, Target, const FActiveSkillEffect &, Effect);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEffectRemoved, AActor *, Target, const FActiveSkillEffect &, Effect);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEffectTriggered, AActor *, Target, const FActiveSkillEffect &, Effect);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnEffectStacksChanged, AActor *, Target, const FActiveSkillEffect &, Effect, int32, NewStacks);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnEffectDurationChanged, AActor *, Target, const FActiveSkillEffect &, Effect, int32, RemainingTurns);

/** Result of attempting to apply an effect */
UENUM(BlueprintType)
enum class EEffectApplicationResult : uint8
{
	Applied UMETA(DisplayName = "Applied (New Effect)"),
	StackAdded UMETA(DisplayName = "Stack Added"),
	DurationRefreshed UMETA(DisplayName = "Duration Refreshed"),
	Rejected UMETA(DisplayName = "Rejected (Max Stacks/Immunity)")
};

/**
 * USkillEffectManager
 *
 * Per-fight world subsystem (B-336) that manages all skill effects on all actors.
 * Central authority for buff/debuff/DOT tracking during combat.
 *
 * Design Principles:
 * - Durations tick on AFFECTED actor's turn (not global turn count)
 * - Stacking rules configurable per effect
 * - Integrates with ESkillTrigger for conditional effects
 * - Server-authoritative for multiplayer
 *
 * Usage:
 * - CombatOrchestrator calls ProcessStartOfTurnEffects/ProcessEndOfTurnEffects
 * - ActionExecutor calls ApplyEffect when spells/abilities hit
 * - UI binds to events for visual feedback
 */
UCLASS()
class WORLD_OF_REFRACTION_API USkillEffectManager : public UWoRFightSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	/** Listener bound to UActionExecutor::OnDamageDealt. Drives OnHit-style
	 *  skill effects: Lifesteal, ApplyBurn/Chill/StunToTarget. */
	UFUNCTION()
	void OnDamageDealtHandler(AActor *Attacker, AActor *Target, int32 Damage, bool bCritical);

	/** Listener bound to UDefenseSystem::OnDefenseResolved. */
	UFUNCTION()
	void OnDefenseResolvedHandler(AActor *Defender, AActor *Attacker,
								  EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex,
								  float AttackEnergyCost);

	/** Listener bound to UDefenseSystem::OnFlawlessParry (B-365): fires the armed On Flawless Parry effects, from the defender's side and the attacker's, as a defense outcome does. */
	UFUNCTION()
	void OnFlawlessParryHandler(AActor *Defender, AActor *Attacker);

	void FireDefenseTriggerEffects(AActor *Defender, AActor *Attacker, const TArray<ESkillTrigger> &OutcomeTriggers,
								   EDefenseType DefenseType, bool bPerfect, float AttackEnergyCost);

	/**
	 * Apply a skill effect to a target actor
	 * Handles stacking, duration refresh, and immunity checks
	 *
	 * @param Target Actor to apply effect to
	 * @param Effect The effect to apply (copied, so modifications are safe)
	 * @param Source Actor applying the effect (for attribution)
	 * @param SourceAbility Name of spell/ability applying effect
	 * @param SourceTeam Team index of source (-1 if unknown)
	 * @return Result indicating how the effect was handled
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	EEffectApplicationResult ApplyEffect(AActor *Target, FActiveSkillEffect Effect,
										 AActor *Source = nullptr, const FString &SourceAbility = TEXT(""), int32 SourceTeam = -1);

	/** S-149c: ApplyEffect for a skill cast's effect; a re-cast of one held from the same source (refreshed or stacked) also sends
	 *  OnEffectReapplied, so the battle HUD names it again. Gear, on-hit and Defend effects use ApplyEffect and float nothing on a re-apply. */
	EEffectApplicationResult ApplyCastEffect(AActor *Target, const FActiveSkillEffect &Effect, AActor *Source, const FString &SourceAbility, int32 SourceTeam = -1);

	/**
	 * Apply multiple effects at once (for abilities with multiple effects)
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	void ApplyEffects(AActor *Target, const TArray<FActiveSkillEffect> &Effects,
					  AActor *Source = nullptr, const FString &SourceAbility = TEXT(""), int32 SourceTeam = -1);

	/**
	 * Apply infusion DOT from ability
	 * Call when an infused ability hits a target
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	void ApplyInfusionDOT(
		AActor *Target,
		const FString &AbilityName,
		int32 AbilityID,
		ESpellElement InfusedElement,
		float DOTDamage,
		int32 Duration,
		AActor *Source = nullptr,
		int32 SourceTeam = -1);

	// D-053
	void ApplyEquipmentEffects(AActor *Target, const TArray<FGatheredEffect> &Effects);

	// D-008, Q-081
	int32 SwapEquipmentEffects(AActor *Target, const TArray<FGatheredEffect> &OldEffects,
							   const TArray<FGatheredEffect> &NewEffects);

	/**
	 * Apply physical damage type skill effect (Generic character weapon attacks)
	 * Slash → Bleed, Pierce → Armor Break, Impact → Stun
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Weapons")
	void ApplyPhysicalDamageEffect(
		AActor *Target,
		const FString &WeaponName,
		int32 WeaponID,
		uint8 PhysicalType,
		int32 StatusBuildup,
		float InfusionMultiplier,
		int32 HitCount,
		AActor *Source = nullptr,
		int32 SourceTeam = -1);

	/**
	 * Apply infusion DOT through weapon (with weapon's InfusionStatusMultiplier)
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Weapons")
	void ApplyWeaponInfusionDOT(
		AActor *Target,
		const FString &AbilityName,
		const FString &WeaponName,
		int32 AbilityID,
		ESpellElement InfusedElement,
		float BaseDOTDamage,
		int32 Duration,
		float WeaponInfusionMultiplier,
		AActor *Source = nullptr,
		int32 SourceTeam = -1);

	/** Remove a specific effect by ID */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	bool RemoveEffectByID(AActor *Target, int32 EffectID);

	// D-012
	bool RemoveEffectByIdentity(AActor *Target, int32 EffectID, int32 SourceKey);

	/** Remove all effects with a specific name */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	int32 RemoveEffectsByName(AActor *Target, const FString &EffectName);

	/** Remove all effects of a specific type */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	int32 RemoveEffectsByType(AActor *Target, ESkillEffectType EffectType);

	// D-015
	int32 CleanseEffectsByType(AActor *Target, ESkillEffectType EffectType);

	/** Remove all buffs from target, except gear effects (cleanse rule, D-015) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	int32 RemoveAllBuffs(AActor *Target);

	/** Remove all debuffs from target, except gear effects (cleanse rule, D-015) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	int32 RemoveAllDebuffs(AActor *Target);

	/** Remove all DOTs from target */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	int32 RemoveAllDOTs(AActor *Target);

	/** Remove ALL effects from target (cleanse, death, combat end) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	void RemoveAllEffects(AActor *Target);

	/** Remove all effects from ALL actors (combat end cleanup) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	void ClearAllEffects();

	// D-253
	int32 RemoveEffectsOnDeath(AActor *Target);

	// ET-48
	static bool SurvivesDeath(const FActiveSkillEffect &Effect);

	bool DoesNextLastStandTakeEffects(AActor *Owner) const;

	/** Reset per-match state at the start of a new combat (clears the fires-once set +
	 *  armed conditionals). */
	UFUNCTION()
	void ResetForNewCombat();

	void ArmConditionalEffects(AActor *Actor, const TArray<FGatheredEffect> &Conditionals);

	bool IsGearArmed(const AActor *Actor) const { return FindArmedConditionals(Actor) != nullptr; }

	/** Remove effects applied by a specific source (when source dies, etc.) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects")
	int32 RemoveEffectsBySource(AActor *Source);

	/**
	 * Process all start-of-turn effects for an actor
	 * Called at the beginning of the actor's turn
	 *
	 * @param Actor The actor whose turn is starting
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Turn Processing")
	void ProcessStartOfTurnEffects(AActor *Actor);

	/**
	 * Process all end-of-turn effects for an actor
	 * Called at the end of the actor's turn, also ticks durations
	 *
	 * @param Actor The actor whose turn is ending
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Turn Processing")
	void ProcessEndOfTurnEffects(AActor *Actor);

	/**
	 * Process conditional trigger effects
	 * Called when a trigger event occurs (crit, kill, damage taken, etc.)
	 *
	 * @param Actor The actor to check effects for
	 * @param Trigger The trigger that occurred
	 * @param TriggerValue Optional value for threshold checks (HP%, etc.)
	 */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Turn Processing")
	void ProcessTriggerEffects(AActor *Actor, ESkillTrigger Trigger, float TriggerValue = 0.0f);

	void WOR_StartingEffects();

	static bool IsPayoutType(ESkillEffectType EffectType);

	/** Get all active effects on an actor */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	TArray<FActiveSkillEffect> GetActiveEffects(AActor *Actor) const;

	const TArray<FActiveSkillEffect> *FindActiveEffects(AActor *Actor) const { return ActiveEffects.Find(Actor); }

	// Q-064
	static int32 GetDotTickDamage(AActor *Actor, const FActiveSkillEffect &Effect);

	/** Actor's effects as the read source holds them, for per-effect reads (the AI, the character panel, the buff / debuff counts): with wor.Effects.UseGAS 1 on an actor with a mirror, the stored effects GAS holds, with the tracker's turns left (UWoREffectMirrorComponent::ReadHeldEffects); otherwise GetActiveEffects. (Q-042x) */
	UFUNCTION(BlueprintCallable, BlueprintPure = false, Category = "Skill Effects|Query")
	TArray<FActiveSkillEffect> GetHeldEffects(AActor *Actor) const;

	int32 PreviewDotTickDamage(AActor *Actor, const FActiveSkillEffect &Effect, bool bAfterAbsorbers = true) const;

	/** Get all effects of a specific type on actor */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	TArray<FActiveSkillEffect> GetEffectsByType(AActor *Actor, ESkillEffectType EffectType) const;

	/** Check if actor has a specific effect by ID */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	bool HasEffectByID(AActor *Actor, int32 EffectID) const;

	/** Check if actor has any effect of a specific type */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	bool HasEffectOfType(AActor *Actor, ESkillEffectType EffectType) const;

	// D-015
	bool HasCleansableEffectOfType(AActor *Actor, ESkillEffectType EffectType) const;

	/** GAS stage 1 (B-040): the Status.* / Immunity.* tags the actor's active effects give it
	 *  (WoRTags::EffectTypeToTag). Read-only view of the same effects HasEffectOfType reads. */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	FGameplayTagContainer GetEffectTags(AActor *Actor) const;

	bool IsConditionHeld(const FSkillCondition &Condition, AActor *Owner, AActor *Target) const;

	/** Last Stand support (death-DENIAL, not resurrection). */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|LastStand")
	float ConsumeLastStandCharge(AActor *Owner);

	/** Get total stat modifier from all effects of a category */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	float GetTotalStatModifier(AActor *Actor, ESkillEffectType ModifierType) const;

	/** Element-keyed variant: sums only effects of ModifierType whose Element EXACTLY matches BuildupElement. */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	float GetTotalStatModifierForElement(AActor *Actor, ESkillEffectType ModifierType, ESpellElement BuildupElement) const;

	// D-166
	float GetTotalStatModifierForHit(AActor *Actor, ESkillEffectType ModifierType, ESpellElement HitElement, bool bHitIsSpell) const;

	/** A sub-stat's net transient modifier in percent: Modify + Buff - Debuff over the
	 *  channels StatModifierTable lists for it (B-020). 0 when nothing is active. */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	float GetNetStatModifier(AActor *Actor, ESubStat Stat) const;

	/** Count active effects on actor */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	int32 GetEffectCount(AActor *Actor) const;

	/** Count buffs on actor */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	int32 GetBuffCount(AActor *Actor) const;

	/** Count debuffs on actor */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Query")
	int32 GetDebuffCount(AActor *Actor) const;

	/** Check if actor is stunned (cannot act) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Status Checks")
	bool IsStunned(AActor *Actor) const;

	/** Check if actor is silenced (part of its EP is sealed, D-038) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Status Checks")
	bool IsSilenced(AActor *Actor) const;

	/** EP that Silenced seals: SILENCE_SEALED_EP_FRACTION of max EP while silenced, else 0 (D-038). */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Status Checks")
	int32 GetSealedEP(AActor *Actor) const;

	/** EP the actor can spend now: current EP minus the sealed part, floored at 0 (D-038).
	 *  Every EP spend (spells, abilities, infusion) validates and pays against this. */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Status Checks")
	int32 GetSpendableEP(AActor *Actor) const;

	/** Check if actor has any DOT effects */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Status Checks")
	bool HasActiveDOT(AActor *Actor) const;

	/** Check if actor is immune to a specific effect type */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Status Checks")
	bool IsImmuneToEffectType(AActor *Actor, ESkillEffectType EffectType) const;

	int32 HealActor(AActor *Recipient, int32 Amount, AActor *Healer, ESkillEffectType GateType = ESkillEffectType::HealthRestore);

	void BroadcastHealing(AActor *Healer, AActor *Recipient, int32 Amount) const;

	/** Broadcast when effect applied */
	UPROPERTY(BlueprintAssignable, Category = "Skill Effects|Events")
	FOnEffectApplied OnEffectApplied;

	/** S-149c: a skill cast applied an effect held from the same source again (a stack added or its duration refreshed; ApplyCastEffect only) */
	UPROPERTY(BlueprintAssignable, Category = "Skill Effects|Events")
	FOnEffectApplied OnEffectReapplied;

	/** Broadcast when effect removed */
	UPROPERTY(BlueprintAssignable, Category = "Skill Effects|Events")
	FOnEffectRemoved OnEffectRemoved;

	/** Broadcast when effect processes (deals damage, applies buff, etc.) */
	UPROPERTY(BlueprintAssignable, Category = "Skill Effects|Events")
	FOnEffectTriggered OnEffectTriggered;

	/** Broadcast when stacks change */
	UPROPERTY(BlueprintAssignable, Category = "Skill Effects|Events")
	FOnEffectStacksChanged OnEffectStacksChanged;

	/** Broadcast when duration changes */
	UPROPERTY(BlueprintAssignable, Category = "Skill Effects|Events")
	FOnEffectDurationChanged OnEffectDurationChanged;

	/** Print all active effects for an actor to log. Console trigger: wor.Effects.Print
	 *  (in the .cpp; targets the active combatant). No CallInEditor — a
	 *  a subsystem has no Details panel to host a button. */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Debug")
	void DebugPrintEffects(AActor *Actor) const;

	/** Print all effects for all tracked actors. Console trigger: wor.Effects.PrintAll
	 *  (in the .cpp). No CallInEditor — a subsystem has no Details panel
	 *  to host a button. */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Debug")
	void DebugPrintAllEffects() const;

	/** Get formatted string of all effects on actor (for UI) */
	UFUNCTION(BlueprintCallable, Category = "Skill Effects|Debug")
	FString GetEffectsSummary(AActor *Actor) const;

	// Do not call from inside USkillEffectManager itself; effect-side internals should use ApplyEffect directly.
	void ApplyTriggeredSkillEffect(AActor *Source, AActor *Target, ESkillEffectType StatusType, ESpellElement Element);

private:
	bool bApplyingCastEffect = false;  // S-149c: set by ApplyCastEffect while it runs ApplyEffect


	TMap<TWeakObjectPtr<AActor>, TArray<FActiveSkillEffect>> ActiveEffects;

	// D-011, D-064
	TSet<FWoRFiredOnceKey> FiredOnceThisMatch;

	TMap<TWeakObjectPtr<AActor>, TArray<FGatheredEffect>> ArmedConditionals;

	int32 NextInstanceID = 1;

	int32 GenerateInstanceID() { return NextInstanceID++; }

	bool HasFiredOnce(AActor *Holder, const FWoRFiredOnceKey &Key) const;
	void RecordFiredOnce(AActor *Holder, const FWoRFiredOnceKey &Key);
	const TArray<FGatheredEffect> *FindArmedConditionals(const AActor *Actor) const;

	void ProcessEffectsWithTiming(AActor *Actor, ESkillEffectTiming Timing);

	void TickDurations(AActor *Actor);

	void CountHolderTurnSpans(AActor *Actor);

	void ExpireFinishedHolderTurnSpans(AActor *Actor);

	bool ConsumeCharge(AActor *Actor, FActiveSkillEffect &Effect);

	void ApplyEffectLogic(AActor *Actor, FActiveSkillEffect &Effect);

	// D-051, Q-044c, Q-063
	void ApplyTimingRule(const AActor *Target, FActiveSkillEffect &Effect) const;

	bool IsHoldersOwnTurn(const AActor *Target) const;


	bool IsTriggerConditionMet(AActor *Actor, const FActiveSkillEffect &Effect, float TriggerValue = 0.0f, AActor *Target = nullptr) const;

	bool IsSkillGroupMet(const TArray<FSkillCondition> &Conditions, ESkillCheck Check, AActor *Owner, AActor *Target,
						 AActor *Defender = nullptr, const TArray<ESkillTrigger> &Fired = {}) const;

	bool IsSkillGroupMet(const FSkillConditionGroup &Group, ESkillCheck Check, AActor *Owner, AActor *Target,
						 AActor *Defender = nullptr, const TArray<ESkillTrigger> &Fired = {}) const;

	// OBSOLETE (B-337d): no caller since the checks go through IsSkillGroupMet; SkillConditionParitySpec keeps a copy as its parity reference.
	bool IsSingleTriggerMet(AActor *Actor, ESkillTrigger Trigger, float Threshold) const;

	TArray<AActor *> ResolveSubjectActors(ECondSubject Subject, AActor *Owner, AActor *Target) const;

	FActiveSkillEffect *FindEffectByID(AActor *Actor, int32 EffectID);

	// D-012, D-053
	FActiveSkillEffect *FindEffectByIdentity(AActor *Actor, int32 EffectID, int32 SourceKey);

	UCharacterDataComponent *GetCharacterDataComponent(AActor *Actor) const;

	void ResetTurnFlags(AActor *Actor);

	bool IsSpeedEffect(ESkillEffectType EffectType) const;

	void NotifySpeedChanged(AActor *Actor);
};