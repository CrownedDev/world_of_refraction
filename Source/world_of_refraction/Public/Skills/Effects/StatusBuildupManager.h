// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/WoRFightSubsystem.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/Damage/WoRHitKind.h"
#include "Skills/Effects/BuildupMath.h"
#include "StatusBuildupManager.generated.h"

class USkillEffectManager;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(
    FOnStatusBuildupChanged,
    AActor *, Target,
    float, CurrentBuildup,
    float, MaxBuildup,
    ESpellElement, PendingElement,
    AActor *, Source);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
    FOnStatusTriggered,
    AActor *, Target,
    AActor *, Source,
    ESkillEffectType, StatusType,
    ESpellElement, Element);

/** UStatusBuildupManager Per-fight world subsystem (B-336) that owns the per-actor status-buildup bar. */
UCLASS()
class WORLD_OF_REFRACTION_API UStatusBuildupManager : public UWoRFightSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	/** Get current status bar percentage for a target (0.0 - 1.0) */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	float GetStatusBarPercent(AActor *Target) const;

	/** Get current status bar buildup value */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	float GetStatusBarBuildup(AActor *Target) const;

	/** Get remaining buildup needed to trigger status */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	float GetBuildupToTrigger(AActor *Target) const;

	/** Get the trigger type that will fire if the bar caps now. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	ESkillEffectType GetPendingTrigger(AActor *Target) const;

	/** Get the element of the last hit that built the bar.
	 *  Used by UI for bar tinting. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	ESpellElement GetPendingElement(AActor *Target) const;

	FString GetBarDebugString(AActor *Target) const;

	/** Add buildup to target's status bar, returns true if triggered. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	bool AddStatusBuildup(AActor *Source, AActor *Target, float Amount,
	                      ESpellElement Element, EPhysicalDamageType PhysicalType,
	                      bool bSkipBaseStatAmp = false);

	// Q-145b
	bool AddStatusBuildupForHit(AActor *Source, AActor *Target, float Amount, const FWoRHitKind &Hit,
								bool bSkipBaseStatAmp = false);

	FBuildupMathInputs GatherBuildupMathInputs(AActor *Source, AActor *Target, float Amount, const FWoRHitKind &Hit,
											   bool bSkipBaseStatAmp) const;

	// OBSOLETE (B-273b): the pair form; forwards to the hit-kind form.
	FBuildupMathInputs GatherBuildupMathInputs(AActor *Source, AActor *Target, float Amount, ESpellElement Element,
											   EPhysicalDamageType PhysicalType, bool bSkipBaseStatAmp) const;

	/** Reset status bar for target */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	void ResetStatusBar(AActor *Target);

	void ResetForCombat();

	/** Reduce a target's current status buildup by Fraction (0.0-1.0).
	 *  Fraction 1.0 fully clears the bar; 0.0 is a no-op. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	void ReduceStatusBuildup(AActor *Target, float Fraction);

	/** Reduce a target's current status buildup by a flat absolute Amount. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	void ReduceStatusBuildupByAmount(AActor *Target, float Amount);

	/** Process status bar decay at turn start. Bar decays per-turn; full reset
	 *  after STATUS_DECAY_FULL_RESET_TURNS without further buildup. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	void ProcessStatusBarDecay(AActor *Target);

	/** OBSOLETE since B-216 (no gameplay caller; WoRResistance::GetTypeResistance replaces it). Kept
	 *  for UResistanceQueryDebug's legacy comparison; remove after Crown's PIE pass.
	 *  Net resistance fraction from active ResistanceBuff − ResistanceDebuff
	 *  effects on Target, matched per effect on EITHER axis: a physical-keyed
	 *  effect (PhysicalType != None) matches the incoming PhysicalType; otherwise
	 *  the effect's Element matches the incoming Element. So a Fire-Resistance buff
	 *  reduces Fire buildup only, and a Slash-Resistance buff reduces Slash buildup
	 *  only. Mismatched effects contribute zero. Returns (ΣBuff − ΣDebuff)/100
	 *  (caller clamps). Element-only queries pass PhysicalType = None — no C++
	 *  default (UHT rejects enum defaults on UFUNCTION params); Blueprint callers
	 *  must set the pin explicitly (None for element-only).
	 *
	 *  Implementation queries USkillEffectManager::GetEffectsByType for
	 *  ResistanceBuff and ResistanceDebuff — axis matching + aggregation happen here. */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	float GetTotalElementResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType) const;

	/** Unified DEFENDER-side status resistance for an incoming (Element, PhysicalType) hit — the single value AddStatusBuildup applies as Amount *= (1 - this). */
	UFUNCTION(BlueprintCallable, Category = "Status|Bar")
	float GetTotalStatusResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType) const;

	/** Broadcast when status bar buildup changes */
	UPROPERTY(BlueprintAssignable, Category = "Status|Bar|Events")
	FOnStatusBuildupChanged OnStatusBuildupChanged;

	/** Broadcast when a full bar fires its break (B-291) */
	UPROPERTY(BlueprintAssignable, Category = "Status|Bar|Events")
	FOnStatusTriggered OnStatusTriggered;

private:

	struct FStatusBarState
	{
		float CurrentBuildup = 0.0f;
		ESpellElement PendingElement = ESpellElement::None;
		EPhysicalDamageType PendingPhysicalType = EPhysicalDamageType::None;
		EWoRDamageType PendingDamageType = EWoRDamageType::None;
		TWeakObjectPtr<AActor> LastSource;

		FWoRHitKind GetPendingHitKind() const
		{
			FWoRHitKind Kind = FWoRHitKind::FromPair(PendingElement, PendingPhysicalType);
			Kind.DamageType = PendingDamageType;
			return Kind;
		}
		int32 TurnsSinceLastHit = 0;
	};

	TMap<TWeakObjectPtr<AActor>, FStatusBarState> StatusBarStates;

	static UAbilitySystemComponent *GetBarASC(const AActor *Target);

	void SetBar(const AActor *Target, FStatusBarState &State, float Value);

	float AddThroughExecution(UAbilitySystemComponent &TargetASC, AActor *Source, AActor *Target, float Amount,
							  const FWoRHitKind &Hit, bool bSkipBaseStatAmp);

	void TriggerSkillEffectFromBuildup(AActor *Source, AActor *Target, ESkillEffectType StatusType, ESpellElement Element);

	/** Cached effect manager reference. Lazy-initialised on first GetEffectManager call. */
	UPROPERTY()
	USkillEffectManager *EffectManagerRef = nullptr;

	USkillEffectManager *GetEffectManager() const;
};
