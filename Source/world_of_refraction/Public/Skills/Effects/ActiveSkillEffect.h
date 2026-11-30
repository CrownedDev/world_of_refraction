// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Skills/Effects/ESkillEffectTiming.h"
#include "Skills/Effects/ESkillTrigger.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Effects/EDamageScope.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Skills/Effects/TurnSpan.h"
#include "ActiveSkillEffect.generated.h"

/**
 * FActiveSkillEffect
 * Runtime status effect instance applied to actors during combat
 *
 * Supports:
 * - Multiple timing modes (immediate, start/end of turn, conditional, persistent)
 * - Stacking with configurable limits
 * - Source tracking for effect ownership
 * - Conditional triggers via ESkillTrigger
 * - Duration tracking per affected actor's turn (not global)
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FActiveSkillEffect
{
	GENERATED_BODY()

	/** Display name for UI and logs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	FString EffectName = TEXT("Unnamed Effect");

	/** Unique identifier for stacking/removal purposes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	int32 EffectID = 0;

	/** Optional description for UI tooltips */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	FString Description = TEXT("");

	/** When this effect processes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing")
	ESkillEffectTiming ProcessTiming = ESkillEffectTiming::StartOfOwnTurn;

	/** If ProcessTiming = OnTrigger, what condition activates it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing",
			  meta = (EditCondition = "ProcessTiming == ESkillEffectTiming::OnTrigger"))
	ESkillTrigger TriggerCondition = ESkillTrigger::None;

	/** Threshold for HP/Energy percentage triggers (source side). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing",
			  meta = (ClampMin = "0", ClampMax = "100",
					  EditCondition = "ProcessTiming == ESkillEffectTiming::OnTrigger"))
	float TriggerThreshold = 30.0f;

	/** Target-side condition mirrored from FSkillEffect::TargetCondition. */
	UPROPERTY(BlueprintReadWrite, Category = "Timing")
	ESkillTrigger TargetTriggerCondition = ESkillTrigger::None;

	/** Threshold for the target-side trigger (0..100). */
	UPROPERTY(BlueprintReadWrite, Category = "Timing",
			  meta = (ClampMin = "0", ClampMax = "100"))
	float TargetTriggerThreshold = 100.0f;

	/** Secondary source-side trigger condition, mirrored from FSkillEffect::SecondaryCondition.
	 *  Combined with TriggerCondition via bRequireBothTriggers (AND / OR). */
	UPROPERTY(BlueprintReadWrite, Category = "Timing")
	ESkillTrigger SecondaryTriggerCondition = ESkillTrigger::None;

	/** Threshold for the secondary source-side trigger (0..100). */
	UPROPERTY(BlueprintReadWrite, Category = "Timing",
			  meta = (ClampMin = "0", ClampMax = "100"))
	float SecondaryTriggerThreshold = 30.0f;

	/** True = both primary and secondary triggers must be met (AND). False = either suffices (OR). */
	UPROPERTY(BlueprintReadWrite, Category = "Timing")
	bool bRequireBothTriggers = true;

	/** Whether this trigger condition is currently active (for conditional effects) */
	UPROPERTY(BlueprintReadOnly, Category = "Timing")
	bool bTriggerActive = false;

	/** N-condition trigger group (Cluster C), carried from FSkillEffect::Conditions at conversion and shared across every payload of the source effect. */
	UPROPERTY(BlueprintReadWrite, Category = "Timing")
	TArray<FSkillCondition> Conditions;

	/** Turns remaining (ticks on affected actor's turn, not global) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duration")
	int32 RemainingTurns = 3;

	/** Initial duration (for UI display of "X/Y turns remaining") */
	UPROPERTY(BlueprintReadOnly, Category = "Duration")
	int32 InitialDuration = 3;

	/** Effect never expires (equipment bonuses, auras, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Duration")
	bool bPermanent = false;

	/** Counts the holder's turns by the one rule (FTurnSpan, D-051): ends as the holder's turn starts, not at turn end. */
	UPROPERTY(BlueprintReadOnly, Category = "Duration")
	bool bCountsHolderTurns = false;

	UPROPERTY(BlueprintReadOnly, Category = "Duration")
	FTurnSpan HolderTurns;

	void StartHolderTurnSpan(int32 Turns)
	{
		bCountsHolderTurns = true;
		HolderTurns = FTurnSpan::OfHolderTurns(Turns);
		RemainingTurns = HolderTurns.TurnsLeft;
		InitialDuration = HolderTurns.TurnsLeft;
	}

	/** Charge count — a SEPARATE governor from RemainingTurns (Option b: not overloading duration). 0 = unlimited (no charge system; existing effects are byte-identical — every consume site no-ops at 0). >0 = the effect fires/triggers up to Charges times, decrementing per fire, and is removed at 0 via ConsumeCharge — its OWN removal path, independent of TickDurations' turn-expiry. ⚠️ Footgun: a charged effect MUST be bPermanent OR RemainingTurns > 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Charges")
	int32 Charges = 0;

	/** When this Last Stand saves its holder, the HP it leaves is raised by the Healing Boost the holder has, and then the holder's buffs and debuffs go, as at a death (USkillEffectManager::RemoveEffectsOnDeath). (D-253) */
	UPROPERTY(BlueprintReadOnly, Category = "Charges")
	bool bDeathSaveTakesEffects = false;

	/** Type of effect (buff, debuff, DOT, etc.) - uses unified enum */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	ESkillEffectType EffectType = ESkillEffectType::None;

	/** Effect magnitude (damage amount, buff percentage, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	float EffectValue = 0.0f;

	/** Element for elemental DOTs and resistance calculations; None = non-elemental */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	ESpellElement Element = ESpellElement::None;

	/** Which hits a damage or defence boost counts for (WoRDamageScope::Matches). All = every hit. (D-166) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	EDamageScope DamageScope = EDamageScope::All;

	/** Physical-damage type this effect keys on (for physical-type status
	 *  resistance). None = effect keys on Element instead. A resistance effect
	 *  targets EITHER an element OR a physical type, never both. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	EPhysicalDamageType PhysicalType = EPhysicalDamageType::None;

	/** Keyed Ice, so Element is Water. (Q-145b) */
	UPROPERTY(BlueprintReadOnly, Category = "Effect")
	bool bKeyedIce = false;

	/** Status-bar buildup contributed per damage event. */
	UPROPERTY(BlueprintReadOnly, Category = "Effect")
	float BuildupPerTick = 0.0f;

	/** A DOT sized as a share of the holder's max HP (the status-bar cap DOT): its ticks ignore
	 *  element resistance, as Reality Burst does (Q-064). */
	UPROPERTY(BlueprintReadOnly, Category = "Effect")
	bool bShareOfMaxHP = false;

	/** Can multiple instances of this effect stack on same target? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking")
	bool bCanStack = false;

	/** Current stack count */
	UPROPERTY(BlueprintReadOnly, Category = "Stacking")
	int32 CurrentStacks = 1;

	/** Maximum stacks allowed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking",
			  meta = (EditCondition = "bCanStack", ClampMin = "1", ClampMax = "99"))
	int32 MaxStacks = 3;

	/** If true, reapplying refreshes duration instead of adding stacks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stacking")
	bool bRefreshDurationOnReapply = true;

	/** Applies at most once per combat per holder and source (D-011). */
	UPROPERTY(BlueprintReadWrite, Category = "Stacking")
	bool bFiresOncePerMatch = false;

	/** Carried from FSkillEffect::bDoesNotStack (D-053): a copy from another source adds nothing. */
	UPROPERTY(BlueprintReadWrite, Category = "Stacking")
	bool bDoesNotStack = false;

	/** Actor who applied this effect (for damage attribution, cleanse targeting) */
	UPROPERTY(BlueprintReadOnly, Category = "Source")
	TWeakObjectPtr<AActor> SourceActor;

	/** Name of spell/ability that applied this effect */
	UPROPERTY(BlueprintReadOnly, Category = "Source")
	FString SourceAbilityName = TEXT("");

	/** Team index of source (for friendly fire checks, cleanse logic) */
	UPROPERTY(BlueprintReadOnly, Category = "Source")
	int32 SourceTeamIndex = -1;

	/** Who gave it, for identity (EffectIdentity::MakeSourceKey). 0 = not stamped yet:
	 *  ApplyEffect keys it on the source actor + ability name. Gear stamps its item. */
	UPROPERTY(BlueprintReadOnly, Category = "Source")
	int32 SourceKey = 0;

	/** Put on its holder by the holder's own gear (ApplyEquipmentEffects, or a gear trigger that
	 *  targets the wearer). Cleanse and Iolite leave these alone, yours and the enemy's (D-015). */
	UPROPERTY(BlueprintReadOnly, Category = "Source")
	bool bFromGear = false;

	/** Has this effect been processed this turn? (prevents double-processing) */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	bool bProcessedThisTurn = false;

	/** Is this effect marked for removal at end of processing? */
	UPROPERTY(BlueprintReadOnly, Category = "Runtime")
	bool bPendingRemoval = false;

	/** Opt out of fire-on-application. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing")
	bool bDelayFirstExecution = false;

	FActiveSkillEffect()
	{
		InitialDuration = RemainingTurns;
	}

	static FActiveSkillEffect BuildRuntimeFromPayload(
		const FString &Name,
		int32 PackedEffectID,
		const FSkillEffectPayload &P,
		const TArray<FSkillCondition> &Conditions,
		bool bStackable,
		int32 MaxStacks,
		bool bFiresOnce,
		ESpellElement Element = ESpellElement::None,
		bool bAutoDetectTimingByType = false)
	{
		FActiveSkillEffect Effect;
		Effect.EffectName = Name;
		Effect.EffectID = PackedEffectID;
		const bool bPayloadKeysElement = P.Element != ESpellElement::None && P.Element != ESpellElement::Generic;
		const ESpellElement KeyElement = bPayloadKeysElement ? P.Element : Element;
		Effect.EffectType = SkillEffectClassification::ResolveKeyed(P.EffectType, KeyElement);
		Effect.EffectValue = (P.Value != 0) ? static_cast<float>(P.Value) : (P.Magnitude * 100.0f);
		Effect.bPermanent = P.bPermanent;
		Effect.bDelayFirstExecution = P.bDelayFirstExecution;
		Effect.RemainingTurns = P.Duration;
		Effect.InitialDuration = Effect.RemainingTurns;
		Effect.Charges = P.Charges;
		// D-166
		const bool bScopedType = WoRDamageScope::IsScopedType(Effect.EffectType);
		Effect.DamageScope = bScopedType ? P.DamageScope : EDamageScope::All;
		const bool bElementScoped = bScopedType && P.DamageScope == EDamageScope::Element;
		if (bElementScoped && (KeyElement == ESpellElement::None || KeyElement == ESpellElement::Generic))
		{
			UE_LOG(LogTemp, Warning, TEXT("[FActiveSkillEffect] '%s' is scoped to one element but has none (payload and caller both "
										  "None / Generic): it counts for no hit. Set the payload's Element."),
				   *Effect.EffectName);
		}
		Effect.Element = Effect.EffectType == ESkillEffectType::ApplyDOTOnHit ? KeyElement
						 : SkillEffectClassification::IsReflect(Effect.EffectType) ? (bPayloadKeysElement ? P.Element : ESpellElement::None)
						 : bElementScoped ? KeyElement
						 : (Effect.EffectType == ESkillEffectType::DamageBuff || Effect.EffectType == ESkillEffectType::DamageDebuff) ? ESpellElement::None
						 : Element;
		// Q-064c
		const bool bIceKeyableType = Effect.EffectType == ESkillEffectType::ResistanceBuff ||
									 Effect.EffectType == ESkillEffectType::ResistanceDebuff ||
									 Effect.EffectType == ESkillEffectType::NegateElement ||
									 Effect.EffectType == ESkillEffectType::NegateElementTotal;
		Effect.bKeyedIce = P.bKeyedIce && bIceKeyableType && Effect.Element == ESpellElement::Water;
		if (P.bKeyedIce && !Effect.bKeyedIce)
		{
			UE_LOG(LogTemp, Warning, TEXT("[FActiveSkillEffect] '%s' is keyed Ice but isn't a Water resistance buff / debuff or "
										  "Ward: the Ice key is ignored."),
				   *Effect.EffectName);
		}

		if (P.Charges > 0 && P.Duration == 0 && !P.bPermanent && !SkillEffectClassification::IsNegate(P.EffectType))
		{
			UE_LOG(LogTemp, Warning,
				   TEXT("[FActiveSkillEffect] '%s' has Charges=%d but Duration=0 and not permanent — "
						"charges will NEVER fire (instant lane, never stored). Set bPermanent or Duration > 0."),
				   *Effect.EffectName, P.Charges);
		}

		Effect.ProcessTiming = P.ProcessTiming;
		if (bAutoDetectTimingByType)
		{
			if (Effect.IsDOT())
			{
				Effect.ProcessTiming = ESkillEffectTiming::EndOfOwnTurn;
			}
			else if (Effect.EffectType == ESkillEffectType::HealthRestore ||
					 Effect.EffectType == ESkillEffectType::EnergyRestore)
			{
				Effect.ProcessTiming = ESkillEffectTiming::StartOfOwnTurn;
			}
			else if (Effect.EffectType == ESkillEffectType::EnergyDrain)
			{
				Effect.ProcessTiming = ESkillEffectTiming::EndOfOwnTurn;
			}
		}

		Effect.Conditions = Conditions;

		Effect.bCanStack = bStackable;
		Effect.MaxStacks = MaxStacks;
		Effect.bFiresOncePerMatch = bFiresOnce;

		for (const FSkillCondition &C : Conditions)
		{
			if (IsOwnerSide(C.Subject) && C.Trigger != ESkillTrigger::Always && C.Trigger != ESkillTrigger::None)
			{
				Effect.ProcessTiming = ESkillEffectTiming::OnTrigger;
				break;
			}
		}

		return Effect;
	}

	static TArray<FActiveSkillEffect> CreateAllFromSkillEffect(
		const FString &SourceName,
		int32 SourceID,
		const FSkillEffect &Source,
		int32 EffectIndex)
	{
		TArray<FActiveSkillEffect> Out;

		const FString ResolvedName = Source.EffectName.IsEmpty() ? (SourceName + TEXT(" Effect")) : Source.EffectName;

		if (Source.Payloads.Num() > 0)
		{
			for (int32 p = 0; p < Source.Payloads.Num(); ++p)
			{
				const FSkillEffectPayload &P = Source.Payloads[p];
				if (P.EffectType == ESkillEffectType::None)
				{
					continue;
				}
				Out.Add(BuildRuntimeFromPayload(
					ResolvedName,
					EffectIdentity::PackEffectID(SourceID, EffectIndex, p),
					P,
					Source.Conditions,
					Source.bStackable,
					Source.MaxStacks,
					Source.bFiresOncePerMatch,
					P.Element));
				Out.Last().bDoesNotStack = Source.bDoesNotStack;
			}
		}

		return Out;
	}

	// TODO(Cluster D): deprecate — single-payload convenience wrapper kept so callers not yet repointed to CreateAllFromSkillEffect still compile.
	static FActiveSkillEffect CreateFromSkillEffect(
		const FString &SourceName,
		int32 SourceID,
		const FSkillEffect &Source,
		int32 EffectIndex)
	{
		TArray<FActiveSkillEffect> All = CreateAllFromSkillEffect(SourceName, SourceID, Source, EffectIndex);
		return All.Num() > 0 ? All[0] : FActiveSkillEffect();
	}

	static FActiveSkillEffect CreateFromInfusion(
		const FString &AbilityName,
		int32 AbilityID,
		ESpellElement InfusedElement,
		float DOTDamage,
		int32 Duration)
	{
		FActiveSkillEffect Effect = CreateDOT(
			AbilityName + TEXT(" Infusion"),
			AbilityID * 10 + 5,
			DOTDamage,
			Duration,
			InfusedElement);
		return Effect;
	}

	static FActiveSkillEffect CreateFromPhysicalDamageType(
		const FString &WeaponName,
		int32 WeaponID,
		uint8 PhysicalType,
		int32 StatusBuildup,
		float InfusionMultiplier,
		int32 HitCount,
		int32 DurationOverride = 0)
	{
		constexpr int32 BLEED_DEFAULT_DURATION = 3;
		constexpr int32 ARMOR_BREAK_DEFAULT_DURATION = 2;
		constexpr int32 STUN_DEFAULT_DURATION = 1;

		FActiveSkillEffect Effect;
		Effect.EffectID = WeaponID * 10 + 7;

		float TotalBuildup = static_cast<float>(StatusBuildup) * InfusionMultiplier * static_cast<float>(HitCount);

		switch (PhysicalType)
		{
		case 0:
			Effect.EffectName = WeaponName + TEXT(" Bleed");
			Effect.EffectType = ESkillEffectType::DOT;
			Effect.Element = ESpellElement::None;
			Effect.EffectValue = TotalBuildup * 0.5f;
			Effect.RemainingTurns = BLEED_DEFAULT_DURATION;
			Effect.ProcessTiming = ESkillEffectTiming::EndOfOwnTurn;
			Effect.bCanStack = true;
			break;

		case 1:
			Effect.EffectName = WeaponName + TEXT(" Armor Break");
			Effect.EffectType = ESkillEffectType::DefenseDebuff;
			Effect.EffectValue = TotalBuildup * 0.3f;
			Effect.RemainingTurns = ARMOR_BREAK_DEFAULT_DURATION;
			Effect.ProcessTiming = ESkillEffectTiming::Persistent;
			Effect.bCanStack = true;
			Effect.MaxStacks = 3;
			break;

		case 2:
			Effect.EffectName = WeaponName + TEXT(" Stun");
			Effect.EffectType = ESkillEffectType::Stun;
			Effect.EffectValue = 1.0f;
			Effect.RemainingTurns = STUN_DEFAULT_DURATION;
			Effect.ProcessTiming = ESkillEffectTiming::StartOfOwnTurn;
			Effect.bCanStack = false;
			Effect.bRefreshDurationOnReapply = true;
			break;

		default:
			Effect.EffectName = TEXT("Unknown Physical Effect");
			Effect.EffectType = ESkillEffectType::None;
			break;
		}

		if (DurationOverride > 0 && Effect.EffectType != ESkillEffectType::None)
		{
			Effect.RemainingTurns = DurationOverride;
		}

		Effect.InitialDuration = Effect.RemainingTurns;
		return Effect;
	}

	static FActiveSkillEffect CreateFromWeaponInfusion(
		const FString &AbilityName,
		const FString &WeaponName,
		int32 AbilityID,
		ESpellElement InfusedElement,
		float BaseDOTDamage,
		int32 Duration,
		float WeaponInfusionMultiplier)
	{
		float AdjustedDamage = BaseDOTDamage * WeaponInfusionMultiplier;
		FActiveSkillEffect Effect = CreateDOT(
			AbilityName + TEXT(" (") + WeaponName + TEXT(" Infusion)"),
			AbilityID * 10 + 8,
			AdjustedDamage,
			Duration,
			InfusedElement);
		return Effect;
	}

	static FActiveSkillEffect CreateBuff(const FString &Name, int32 ID, ESkillEffectType Type, float Value, int32 Duration)
	{
		FActiveSkillEffect Effect;
		Effect.EffectName = Name;
		Effect.EffectID = ID;
		Effect.EffectType = Type;
		Effect.EffectValue = Value;
		Effect.RemainingTurns = Duration;
		Effect.InitialDuration = Duration;
		Effect.ProcessTiming = ESkillEffectTiming::StartOfOwnTurn;
		return Effect;
	}

	static FActiveSkillEffect CreateDOT(const FString &Name, int32 ID, float DamagePerTurn, int32 Duration, ESpellElement InElement)
	{
		FActiveSkillEffect Effect;
		Effect.EffectName = Name;
		Effect.EffectID = ID;
		Effect.EffectType = ESkillEffectType::DOT;
		Effect.EffectValue = DamagePerTurn;
		Effect.RemainingTurns = Duration;
		Effect.InitialDuration = Duration;
		Effect.Element = InElement;
		Effect.ProcessTiming = ESkillEffectTiming::EndOfOwnTurn;

		return Effect;
	}

	static FActiveSkillEffect CreatePersistent(const FString &Name, int32 ID, ESkillEffectType Type, float Value)
	{
		FActiveSkillEffect Effect;
		Effect.EffectName = Name;
		Effect.EffectID = ID;
		Effect.EffectType = Type;
		Effect.EffectValue = Value;
		Effect.bPermanent = true;
		Effect.ProcessTiming = ESkillEffectTiming::Persistent;
		return Effect;
	}

	bool IsBuff() const
	{
		return SkillEffectClassification::IsBuff(EffectType, EffectValue);
	}

	bool IsDebuff() const
	{
		return SkillEffectClassification::IsDebuff(EffectType, EffectValue);
	}

	// D-015
	bool IsCleansable() const
	{
		return !bFromGear;
	}

	bool IsDOT() const
	{
		return EffectType == ESkillEffectType::DOT;
	}

	bool DealsDamage() const
	{
		return IsDOT() ||
			   EffectType == ESkillEffectType::RetaliationDamage ||
			   EffectType == ESkillEffectType::SelfDamage ||
			   EffectType == ESkillEffectType::BurstDamage;
	}

	float GetStackedValue() const
	{
		return EffectValue * static_cast<float>(CurrentStacks);
	}

	float Strength() const
	{
		return FMath::Abs(EffectValue);
	}

	bool IsInstant() const
	{
		return RemainingTurns == 0 && !bPermanent;
	}

	bool CanAddStack() const
	{
		return bCanStack && CurrentStacks < MaxStacks;
	}

	FString GetDurationString() const
	{
		if (bPermanent)
		{
			return TEXT("Permanent");
		}
		return FString::Printf(TEXT("%d/%d turns"), RemainingTurns, InitialDuration);
	}

	FString GetStackString() const
	{
		if (!bCanStack || CurrentStacks <= 1)
		{
			return TEXT("");
		}
		return FString::Printf(TEXT("x%d"), CurrentStacks);
	}

	bool operator==(const FActiveSkillEffect &Other) const
	{
		return EffectID == Other.EffectID && SourceKey == Other.SourceKey;
	}

	void ResetTurnFlags()
	{
		bProcessedThisTurn = false;
	}
};

FORCEINLINE uint32 GetTypeHash(const FActiveSkillEffect &Effect)
{
	return GetTypeHash(Effect.EffectID);
}