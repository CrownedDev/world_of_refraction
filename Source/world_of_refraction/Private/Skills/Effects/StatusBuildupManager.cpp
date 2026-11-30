// Copyright Epic Games, Inc. All Rights Reserved.

#include "Skills/Effects/StatusBuildupManager.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "Combat/CombatConstants.h"
#include "Skills/Effects/BarCapTriggerResolver.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Resistance/ClassInnateResistanceTable.h"
#include "Combat/Resistance/ResistanceQuery.h"
#include "Engine/GameInstance.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GAS/WoRAttributeSets.h"
#include "GAS/WoRBuildupExecution.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace
{
	FAutoConsoleCommandWithWorld GDumpStatusBarsCmd(
		TEXT("wor.StatusBars.Print"),
		TEXT("DEBUG: print every combatant's status bar and where it lives (B-042o)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
		{
			const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
			const UStatusBuildupManager *Buildup = WoRFight::Get<UStatusBuildupManager>(GI);
			if (!Buildup)
			{
				return;
			}
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->FindComponentByClass<UCharacterDataComponent>())
				{
					UE_LOG(LogTemp, Log, TEXT("[StatusBuildupManager] %s"), *Buildup->GetBarDebugString(*It));
				}
			}
		}));
}

void UStatusBuildupManager::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);

	StatusBarStates.Empty();

	UE_LOG(LogTemp, Log, TEXT("[StatusBuildupManager] Initialized"));
}

void UStatusBuildupManager::Deinitialize()
{
	StatusBarStates.Empty();
	EffectManagerRef = nullptr;

	UE_LOG(LogTemp, Log, TEXT("[StatusBuildupManager] Deinitialized"));

	Super::Deinitialize();
}

USkillEffectManager *UStatusBuildupManager::GetEffectManager() const
{
	if (!EffectManagerRef)
	{
		const_cast<UStatusBuildupManager *>(this)->EffectManagerRef = WoRFight::Get<USkillEffectManager>(this);
	}
	return EffectManagerRef;
}

float UStatusBuildupManager::GetStatusBarPercent(AActor *Target) const
{
	if (!Target)
	{
		return 0.0f;
	}

	if (!StatusBarStates.Contains(Target))
	{
		return 0.0f;
	}

	return FMath::Clamp(GetStatusBarBuildup(Target) / CombatConstants::STATUS_EFFECT_THRESHOLD, 0.0f, 1.0f);
}

float UStatusBuildupManager::GetStatusBarBuildup(AActor *Target) const
{
	if (!Target)
	{
		return 0.0f;
	}

	if (const UAbilitySystemComponent *ASC = GetBarASC(Target))
	{
		return ASC->GetNumericAttribute(UWoRAttributeSet_Vitals::GetBuildupAttribute());
	}
	const FStatusBarState *State = StatusBarStates.Find(Target);
	return State ? State->CurrentBuildup : 0.0f;
}

float UStatusBuildupManager::GetBuildupToTrigger(AActor *Target) const
{
	if (!Target)
	{
		return CombatConstants::STATUS_EFFECT_THRESHOLD;
	}

	const float Current = StatusBarStates.Contains(Target) ? GetStatusBarBuildup(Target) : 0.0f;
	return FMath::Max(0.0f, CombatConstants::STATUS_EFFECT_THRESHOLD - Current);
}

ESkillEffectType UStatusBuildupManager::GetPendingTrigger(AActor *Target) const
{
	if (!Target)
	{
		return ESkillEffectType::None;
	}

	const FStatusBarState *State = StatusBarStates.Find(Target);
	if (!State)
	{
		return ESkillEffectType::None;
	}

	bool bSourceIsBrokenDarkness = false;
	if (AActor *LastSrc = State->LastSource.Get())
	{
		if (UCharacterDataComponent *SrcComp = LastSrc->FindComponentByClass<UCharacterDataComponent>())
		{
			bSourceIsBrokenDarkness = SrcComp->IsBrokenDarkness();
		}
	}
	return BarCapTriggerResolver::ResolveTrigger(State->GetPendingHitKind(), bSourceIsBrokenDarkness);
}

ESpellElement UStatusBuildupManager::GetPendingElement(AActor *Target) const
{
	if (!Target)
	{
		return ESpellElement::None;
	}

	const FStatusBarState *State = StatusBarStates.Find(Target);
	return State ? State->PendingElement : ESpellElement::None;
}

float UStatusBuildupManager::GetTotalElementResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType) const
{
	if (!Target)
	{
		return 0.0f;
	}

	USkillEffectManager *EffectMgr = GetEffectManager();
	if (!EffectMgr)
	{
		return 0.0f;
	}

	const TArray<FActiveSkillEffect> Buffs = EffectMgr->GetEffectsByType(Target, ESkillEffectType::ResistanceBuff);
	const TArray<FActiveSkillEffect> Debuffs = EffectMgr->GetEffectsByType(Target, ESkillEffectType::ResistanceDebuff);

	// D-148
	const auto MatchesAxis = [Element, PhysicalType](const FActiveSkillEffect &Effect) -> bool
	{
		return (Effect.PhysicalType != EPhysicalDamageType::None)
				   ? (PhysicalType != EPhysicalDamageType::None)
				   : (Effect.Element == Element);
	};

	float BuffSum = 0.0f;
	for (const FActiveSkillEffect &Effect : Buffs)
	{
		if (MatchesAxis(Effect))
		{
			BuffSum += Effect.GetStackedValue();
		}
	}

	float DebuffSum = 0.0f;
	for (const FActiveSkillEffect &Effect : Debuffs)
	{
		if (MatchesAxis(Effect))
		{
			DebuffSum += Effect.GetStackedValue();
		}
	}

	return (BuffSum - DebuffSum) / CombatConstants::STAT_PERCENT_DIVISOR;
}

float UStatusBuildupManager::GetTotalStatusResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType) const
{
	return WoRResistance::GetTotalStatusResistance(Target, Element, PhysicalType);
}

bool UStatusBuildupManager::AddStatusBuildup(AActor *Source, AActor *Target, float Amount,
											 ESpellElement Element, EPhysicalDamageType PhysicalType,
											 bool bSkipBaseStatAmp)
{
	return AddStatusBuildupForHit(Source, Target, Amount, FWoRHitKind::FromPair(Element, PhysicalType), bSkipBaseStatAmp);
}

bool UStatusBuildupManager::AddStatusBuildupForHit(AActor *Source, AActor *Target, float Amount, const FWoRHitKind &Hit,
												   bool bSkipBaseStatAmp)
{
	const ESpellElement Element = Hit.Element;
	const EPhysicalDamageType PhysicalType = Hit.Physical;
	if (!Target || Amount <= 0.0f)
	{
		return false;
	}
	// D-253
	if (const UCharacterDataComponent *TargetLife = Target->FindComponentByClass<UCharacterDataComponent>())
	{
		if (!TargetLife->bIsAlive)
		{
			return false;
		}
	}

	bool bSourceIsBrokenDarkness = false;
	if (Source)
	{
		if (UCharacterDataComponent *SrcComp = Source->FindComponentByClass<UCharacterDataComponent>())
		{
			bSourceIsBrokenDarkness = SrcComp->IsBrokenDarkness();
		}
	}

	const ESkillEffectType ResolvedTrigger =
		BarCapTriggerResolver::ResolveTrigger(Hit, bSourceIsBrokenDarkness);
	if (USkillEffectManager *EffectMgr = GetEffectManager())
	{
		if (EffectMgr->HasEffectOfType(Target, ESkillEffectType::GrantAllStatusImmunity))
		{
			UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s has GrantAllStatusImmunity — buildup absorbed"),
				   *Target->GetName());
			return false;
		}

		const bool bImmuneStun =
			(ResolvedTrigger == ESkillEffectType::Stun) &&
			EffectMgr->HasEffectOfType(Target, ESkillEffectType::GrantStunImmunity);

		const bool bImmuneSilence =
			(ResolvedTrigger == ESkillEffectType::Silenced) &&
			EffectMgr->HasEffectOfType(Target, ESkillEffectType::GrantSilenceImmunity);

		const bool bImmuneDOT =
			(ResolvedTrigger == ESkillEffectType::DOT) &&
			EffectMgr->HasEffectOfType(Target, ESkillEffectType::GrantDOTImmunity);

		if (bImmuneStun || bImmuneSilence || bImmuneDOT)
		{
			UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s immune to resolved trigger %s — buildup absorbed"),
				   *Target->GetName(), *UEnum::GetValueAsString(ResolvedTrigger));
			return false;
		}

		const ESkillEffectType ElemImmunity = SkillEffectClassification::GetElementImmunityType(Element);
		if (ElemImmunity != ESkillEffectType::None &&
		    EffectMgr->HasEffectOfType(Target, ElemImmunity))
		{
			UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s has %s — buildup absorbed"),
				   *Target->GetName(), *UEnum::GetValueAsString(ElemImmunity));
			return false;
		}
	}

	float OldBuildup = 0.0f;
	if (UAbilitySystemComponent *BarASC = GetBarASC(Target))
	{
		OldBuildup = BarASC->GetNumericAttribute(UWoRAttributeSet_Vitals::GetBuildupAttribute());
		Amount = AddThroughExecution(*BarASC, Source, Target, Amount, Hit, bSkipBaseStatAmp);
	}
	else
	{
		const FStatusBarState *Existing = StatusBarStates.Find(Target);
		OldBuildup = Existing ? Existing->CurrentBuildup : 0.0f;
		Amount = WoRBuildupMath::Compute(GatherBuildupMathInputs(Source, Target, Amount, Hit, bSkipBaseStatAmp));
	}
	FStatusBarState &State = StatusBarStates.FindOrAdd(Target);
	State.CurrentBuildup = OldBuildup + Amount;

	State.PendingElement = Element;
	State.PendingPhysicalType = PhysicalType;
	State.PendingDamageType = Hit.DamageType;
	State.LastSource = Source;
	State.TurnsSinceLastHit = 0;

	OnStatusBuildupChanged.Broadcast(Target, State.CurrentBuildup,
		CombatConstants::STATUS_EFFECT_THRESHOLD, Element, Source);

	UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status buildup: %.1f -> %.1f (+%.1f) - Hit: %s, Resolved trigger: %s"),
		   *Target->GetName(), OldBuildup, State.CurrentBuildup, Amount, *Hit.ToString(),
		   *UEnum::GetValueAsString(ResolvedTrigger));

	if (State.CurrentBuildup >= CombatConstants::STATUS_EFFECT_THRESHOLD)
	{
		if (ResolvedTrigger != ESkillEffectType::None)
		{
			UE_LOG(LogTemp, Log, TEXT("[StatusBuildupManager] %s status bar FULL - Triggering %s"),
				   *Target->GetName(), *UEnum::GetValueAsString(ResolvedTrigger));

			TriggerSkillEffectFromBuildup(Source, Target, ResolvedTrigger, Element);
			ResetStatusBar(Target);
			if (UBossPhaseComponent *Boss = Target->FindComponentByClass<UBossPhaseComponent>())
			{
				Boss->RecordStatusBreak();
			}
			return true;
		}

		UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status bar at cap but trigger is None — bar held"),
			   *Target->GetName());
	}

	return false;
}

FBuildupMathInputs UStatusBuildupManager::GatherBuildupMathInputs(AActor *Source, AActor *Target, float Amount,
																		 ESpellElement Element, EPhysicalDamageType PhysicalType,
																		 bool bSkipBaseStatAmp) const
{
	return GatherBuildupMathInputs(Source, Target, Amount, FWoRHitKind::FromPair(Element, PhysicalType), bSkipBaseStatAmp);
}

FBuildupMathInputs UStatusBuildupManager::GatherBuildupMathInputs(AActor *Source, AActor *Target, float Amount,
																		 const FWoRHitKind &Hit, bool bSkipBaseStatAmp) const
{
	const ESpellElement Element = Hit.Element;
	FBuildupMathInputs Inputs;
	Inputs.Amount = Amount;

	if (Source)
	{
		if (!bSkipBaseStatAmp)
		{
			if (const UCharacterDataComponent *SrcComp = Source->FindComponentByClass<UCharacterDataComponent>())
			{
				Inputs.SourceStatusMultiplier = SrcComp->GetEffectiveStatusMultiplier();
			}

			if (Element != ESpellElement::None && Hit.DamageType != EWoRDamageType::Ice)
			{
				if (USkillEffectManager *EffectMgr = GetEffectManager())
				{
					const float SmBuffElem = EffectMgr->GetTotalStatModifierForElement(Source, ESkillEffectType::StatusMultiplierBuff, Element);
					const float SmDebuffElem = EffectMgr->GetTotalStatModifierForElement(Source, ESkillEffectType::StatusMultiplierDebuff, Element);
					Inputs.ElementStatusMultiplier = FMath::Max(0.0f, 1.0f + (SmBuffElem - SmDebuffElem) / CombatConstants::STAT_PERCENT_DIVISOR);
				}
			}
		}

		if (const UBrokenDarknessManager *SourceBD = Source->FindComponentByClass<UBrokenDarknessManager>())
		{
			Inputs.StackMultiplier = SourceBD->GetElementStackStatusMultiplier(Element);
		}
	}

	const UCharacterDataComponent *TargetComp = Target ? Target->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (TargetComp && TargetComp->CharacterData)
	{
		Inputs.GeneralStatusResistance = WoRResistance::GetGeneralStatusResistance(Target);
		Inputs.HitTypeResistance = WoRResistance::GetHitTypeResistance(Target, Hit);
		Inputs.StatusResistBonus = WoRResistance::GetStatusResistBonus(Target);
	}
	return Inputs;
}

void UStatusBuildupManager::ResetForCombat()
{
	for (TPair<TWeakObjectPtr<AActor>, FStatusBarState> &Entry : StatusBarStates)
	{
		SetBar(Entry.Key.Get(), Entry.Value, 0.0f);
	}
	StatusBarStates.Empty();
}

UAbilitySystemComponent *UStatusBuildupManager::GetBarASC(const AActor *Target)
{
	if (!UWoREffectMirrorComponent::ReadsFromGAS() || !Target)
	{
		return nullptr;
	}
	UAbilitySystemComponent *ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	return ASC && ASC->HasAttributeSetForAttribute(UWoRAttributeSet_Vitals::GetBuildupAttribute()) ? ASC : nullptr;
}

void UStatusBuildupManager::SetBar(const AActor *Target, FStatusBarState &State, float Value)
{
	State.CurrentBuildup = Value;
	if (UAbilitySystemComponent *ASC = GetBarASC(Target))
	{
		ASC->SetNumericAttributeBase(UWoRAttributeSet_Vitals::GetBuildupAttribute(), Value);
	}
}

float UStatusBuildupManager::AddThroughExecution(UAbilitySystemComponent &TargetASC, AActor *Source, AActor *Target, float Amount,
												 const FWoRHitKind &Hit, bool bSkipBaseStatAmp)
{
	FWoRBuildupRequest Request = UWoRBuildupExecution::MakeRequest(*this, Source, Target, Amount, Hit, bSkipBaseStatAmp);
	UAbilitySystemComponent *SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Source);
	if (!SourceASC)
	{
		Request.bHasSource = false;
	}
	UAbilitySystemComponent &SpecSource = SourceASC ? *SourceASC : TargetASC;
	const FGameplayEffectSpecHandle Spec = UWoRBuildupExecution::MakeBuildupSpec(SpecSource, Request);
	const FGameplayAttribute BuildupAttribute = UWoRAttributeSet_Vitals::GetBuildupAttribute();
	const float Before = TargetASC.GetNumericAttribute(BuildupAttribute);
	if (!Spec.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[StatusBuildupManager] %s: no buildup spec; the hit adds nothing"), *GetNameSafe(Target));
		return 0.0f;
	}
	SpecSource.ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &TargetASC);
	return TargetASC.GetNumericAttribute(BuildupAttribute) - Before;
}

FString UStatusBuildupManager::GetBarDebugString(AActor *Target) const
{
	const FStatusBarState *State = Target ? StatusBarStates.Find(Target) : nullptr;
	if (!State)
	{
		return FString::Printf(TEXT("%s: no status bar"), *GetNameSafe(Target));
	}
	const UAbilitySystemComponent *ASC = GetBarASC(Target);
	return FString::Printf(TEXT("%s: %.1f / %.0f on %s (state copy %.1f), pending %s, %d turn(s) since the last hit"),
						   *GetNameSafe(Target), GetStatusBarBuildup(Target), CombatConstants::STATUS_EFFECT_THRESHOLD,
						   ASC ? TEXT("GAS") : TEXT("the enum bar"), State->CurrentBuildup, *State->GetPendingHitKind().ToString(),
						   State->TurnsSinceLastHit);
}

void UStatusBuildupManager::ResetStatusBar(AActor *Target)
{
	if (!Target)
	{
		return;
	}

	if (FStatusBarState *State = StatusBarStates.Find(Target))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status bar reset"), *Target->GetName());

		SetBar(Target, *State, 0.0f);
		State->PendingElement = ESpellElement::None;
		State->PendingPhysicalType = EPhysicalDamageType::None;
		State->PendingDamageType = EWoRDamageType::None;
		State->LastSource = nullptr;
		State->TurnsSinceLastHit = 0;

		OnStatusBuildupChanged.Broadcast(Target, 0.0f,
			CombatConstants::STATUS_EFFECT_THRESHOLD, ESpellElement::None, nullptr);
	}
}

void UStatusBuildupManager::ReduceStatusBuildup(AActor *Target, float Fraction)
{
	if (!Target)
	{
		return;
	}

	FStatusBarState *State = StatusBarStates.Find(Target);
	if (!State)
	{
		return;
	}

	Fraction = FMath::Clamp(Fraction, 0.0f, 1.0f);
	SetBar(Target, *State, FMath::Max(0.0f, GetStatusBarBuildup(Target) * (1.0f - Fraction)));

	OnStatusBuildupChanged.Broadcast(Target, State->CurrentBuildup,
		CombatConstants::STATUS_EFFECT_THRESHOLD, State->PendingElement, State->LastSource.Get());

	UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status buildup reduced by %.0f%% -> %.1f"),
		   *Target->GetName(), Fraction * 100.0f, State->CurrentBuildup);
}

void UStatusBuildupManager::ReduceStatusBuildupByAmount(AActor *Target, float Amount)
{
	if (!Target || Amount <= 0.0f)
	{
		return;
	}

	FStatusBarState *State = StatusBarStates.Find(Target);
	if (!State)
	{
		return;
	}

	const float Before = GetStatusBarBuildup(Target);
	SetBar(Target, *State, FMath::Max(0.0f, Before - Amount));

	OnStatusBuildupChanged.Broadcast(Target, State->CurrentBuildup,
		CombatConstants::STATUS_EFFECT_THRESHOLD, State->PendingElement, State->LastSource.Get());

	UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status buildup reduced by %.1f -> %.1f (was %.1f)"),
		   *Target->GetName(), Amount, State->CurrentBuildup, Before);
}

void UStatusBuildupManager::ProcessStatusBarDecay(AActor *Target)
{
	if (!Target)
	{
		return;
	}

	FStatusBarState *State = StatusBarStates.Find(Target);
	if (!State || GetStatusBarBuildup(Target) <= 0.0f)
	{
		return;
	}

	State->TurnsSinceLastHit++;

	if (State->TurnsSinceLastHit >= CombatConstants::STATUS_DECAY_FULL_RESET_TURNS)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status bar decayed to 0 (%d turns)"),
			   *Target->GetName(), CombatConstants::STATUS_DECAY_FULL_RESET_TURNS);
		ResetStatusBar(Target);
		return;
	}

	const float OldBuildup = GetStatusBarBuildup(Target);
	SetBar(Target, *State, OldBuildup * (1.0f - CombatConstants::STATUS_DECAY_RATE));

	OnStatusBuildupChanged.Broadcast(Target, State->CurrentBuildup,
		CombatConstants::STATUS_EFFECT_THRESHOLD, State->PendingElement, State->LastSource.Get());

	UE_LOG(LogTemp, Verbose, TEXT("[StatusBuildupManager] %s status bar decayed: %.1f → %.1f (-%d%%, turn %d)"),
		   *Target->GetName(), OldBuildup, State->CurrentBuildup,
		   FMath::RoundToInt(CombatConstants::STATUS_DECAY_RATE * 100.0f),
		   State->TurnsSinceLastHit);
}

void UStatusBuildupManager::TriggerSkillEffectFromBuildup(AActor *Source, AActor *Target, ESkillEffectType StatusType, ESpellElement Element)
{
	if (!Target || StatusType == ESkillEffectType::None)
	{
		return;
	}

	USkillEffectManager *EffectMgr = GetEffectManager();
	if (!EffectMgr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[StatusBuildupManager] TriggerSkillEffectFromBuildup: USkillEffectManager unavailable; cannot apply triggered status"));
		return;
	}

	EffectMgr->ApplyTriggeredSkillEffect(Source, Target, StatusType, Element);
	OnStatusTriggered.Broadcast(Target, Source, StatusType, Element);
}
