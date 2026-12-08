// Copyright Epic Games, Inc. All Rights Reserved.

#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/TickMath.h"
#include "Combat/Damage/DamageMath.h"
#include "Combat/Resistance/ResistanceQuery.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/TurnManager.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/CombatPresentationComponent.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Skills/Effects/SkillTriggerUtils.h"
#include "Skills/Effects/SkillConditions.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Combat/CombatConstants.h"
#include "Infusion/InfusionConstants.h"
#include "Character/CharacterDataComponent.h"
#include "Skills/Effects/SkillEffectDisplayNames.h"
#include "Skills/Effects/StatModifierTable.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Skills/Effects/BreakTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "AbilitySystemComponent.h"
#include "GAS/WoRTurnEffectTracker.h"
#include "GAS/WoRAbsorb.h"
#include "GAS/WoREffectMirrorComponent.h"
#include "GAS/WoREffectSpecBuilder.h"
#include "GAS/WoRCombatEvents.h"
#include "Tags/WoRGameplayTags.h"
#include "WoRLog.h"

void USkillEffectManager::Initialize(FSubsystemCollectionBase &Collection)
{
	Collection.InitializeDependency(UActionExecutor::StaticClass());
	Collection.InitializeDependency(UDefenseSystem::StaticClass());

	Super::Initialize(Collection);

	ActiveEffects.Empty();
	NextInstanceID = 1;

	if (UWorld *World = GetWorld())
	{
		if (UActionExecutor *AE = World->GetSubsystem<UActionExecutor>())
		{
			AE->OnDamageDealt.AddDynamic(this, &USkillEffectManager::OnDamageDealtHandler);
			UE_LOG(LogWoREffects, Log, TEXT("[SkillEffectManager] Bound to ActionExecutor::OnDamageDealt"));
		}
		else
		{
			UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] ActionExecutor not available at Initialize — OnDamageDealt binding skipped"));
		}

		if (UDefenseSystem *DS = World->GetSubsystem<UDefenseSystem>())
		{
			DS->OnDefenseResolved.AddDynamic(this, &USkillEffectManager::OnDefenseResolvedHandler);
			DS->OnFlawlessParry.AddDynamic(this, &USkillEffectManager::OnFlawlessParryHandler);
			UE_LOG(LogWoREffects, Log, TEXT("[SkillEffectManager] Bound to DefenseSystem::OnDefenseResolved and OnFlawlessParry"));
		}
		else
		{
			UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] DefenseSystem not available at Initialize — OnDefenseResolved binding skipped"));
		}
	}

	UE_LOG(LogWoREffects, Log, TEXT("[SkillEffectManager] Initialized"));
}

void USkillEffectManager::Deinitialize()
{
	ClearAllEffects();

	UE_LOG(LogWoREffects, Log, TEXT("[SkillEffectManager] Deinitialized"));

	Super::Deinitialize();
}

namespace
{
	constexpr float ON_HIT_DOT_DEFAULT_DAMAGE = 10.0f;
	constexpr int32 ON_HIT_DOT_TURNS = 3;

	// D-054
	bool IsOnOpposingSide(const UTurnManager *TurnManager, AActor *Target, AActor *Source, int32 SourceTeam)
	{
		if (!TurnManager || Source == Target)
		{
			return false;
		}
		const int32 SideOfSource = SourceTeam >= 0 ? SourceTeam : (Source ? TurnManager->GetActorTeam(Source) : -1);
		const int32 SideOfTarget = TurnManager->GetActorTeam(Target);
		return SideOfSource >= 0 && SideOfTarget >= 0 && SideOfSource != SideOfTarget;
	}

	int32 DealBreakShareOfMaxHP(UCharacterDataComponent *HolderComp, float Share, const TCHAR *BreakLabel)
	{
		const int32 BreakDamage = HolderComp ? FMath::RoundToInt(HolderComp->MaxHP * Share) : 0;
		if (BreakDamage > 0)
		{
			HolderComp->ServerTakeDamage(BreakDamage);
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s dealt %d (%.2f of MaxHP, can be lethal) to %s"), BreakLabel,
				   BreakDamage, Share, *GetNameSafe(HolderComp->GetOwner()));
		}
		return FMath::Max(BreakDamage, 0);
	}
}

EEffectApplicationResult USkillEffectManager::ApplyCastEffect(AActor *Target, const FActiveSkillEffect &Effect, AActor *Source,
														  const FString &SourceAbility, int32 SourceTeam)
{
	TGuardValue<bool> CastGuard(bApplyingCastEffect, true);
	return ApplyEffect(Target, Effect, Source, SourceAbility, SourceTeam);
}

EEffectApplicationResult USkillEffectManager::ApplyEffect(AActor *Target, FActiveSkillEffect Effect,
														  AActor *Source, const FString &SourceAbility, int32 SourceTeam)
{
	if (!Target)
	{
		UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] ApplyEffect: Target is null"));
		return EEffectApplicationResult::Rejected;
	}

	Effect.EffectType = SkillEffectClassification::ResolveLegacyAlias(Effect.EffectType);

	// D-253
	if (const UCharacterDataComponent *DeadCheck = GetCharacterDataComponent(Target))
	{
		if (!DeadCheck->bIsAlive && !SurvivesDeath(Effect))
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s is dead: %s not applied (D-253)"), *Target->GetName(), *Effect.EffectName);
			return EEffectApplicationResult::Rejected;
		}
	}

	if (IsImmuneToEffectType(Target, Effect.EffectType))
	{
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s is immune to %s"),
			   *Target->GetName(), *Effect.EffectName);
		return EEffectApplicationResult::Rejected;
	}

	// D-012, D-053
	if (Effect.SourceKey == 0)
	{
		Effect.SourceKey = EffectIdentity::MakeSourceKey(Source ? Source->GetUniqueID() : 0, SourceAbility);
	}

	// D-011, D-053
	const FWoRFiredOnceKey FiredOnceKey{Target, Effect.EffectID, Effect.bDoesNotStack ? 0 : Effect.SourceKey};
	if (Effect.bFiresOncePerMatch && HasFiredOnce(Target, FiredOnceKey))
	{
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s rejected on %s — already fired once this match (ID=%d)"),
			   *Effect.EffectName, *Target->GetName(), Effect.EffectID);
		return EEffectApplicationResult::Rejected;
	}

	// Q-170g, D-282
	if (SkillEffectClassification::IsActionChange(Effect.EffectType) && !Effect.IsInstant() &&
		Effect.ProcessTiming != ESkillEffectTiming::OnTrigger)
	{
		UCharacterDataComponent *Holder = GetCharacterDataComponent(Target);
		const int32 Amount = FMath::RoundToInt(Effect.EffectValue);
		if (!Holder || Effect.bPermanent || Amount <= 0)
		{
			UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] %s on %s not applied: an action change needs a positive Value and Duration 0 (now) or N (turn starts from now), not permanent"),
				   *Effect.EffectName, *Target->GetName());
			return EEffectApplicationResult::Rejected;
		}
		const bool bGain = Effect.EffectType == ESkillEffectType::GainActions;
		Holder->AddWaitingActionChange(bGain ? Amount : -Amount, Effect.RemainingTurns, /*bMayPassMax=*/true);
		OnEffectApplied.Broadcast(Target, Effect);
		if (Effect.bFiresOncePerMatch)
		{
			RecordFiredOnce(Target, FiredOnceKey);
		}
		return EEffectApplicationResult::Applied;
	}

	// D-092, Q-044
	if (SkillEffectClassification::IsNegate(Effect.EffectType))
	{
		UWoRTurnEffectTracker *Absorbers = Target->FindComponentByClass<UWoRTurnEffectTracker>();
		if (!Absorbers)
		{
			UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] %s has no UWoRTurnEffectTracker: %s (an absorber) not applied"),
				   *Target->GetName(), *Effect.EffectName);
			return EEffectApplicationResult::Rejected;
		}
		FWoRAbsorbCharge Charge;
		switch (Effect.EffectType)
		{
		case ESkillEffectType::NegatePhysical:
			Charge.Verb = EWoRAbsorbVerb::Shield;
			break;
		case ESkillEffectType::NegateElement:
		case ESkillEffectType::NegateElementTotal:
			Charge.Verb = EWoRAbsorbVerb::Ward;
			Charge.Scope = EWoRWardScope::Element;
			Charge.Element = Effect.Element;
			Charge.bKeyedIce = Effect.bKeyedIce;
			break;
		case ESkillEffectType::NegateElemental:
			Charge.Verb = EWoRAbsorbVerb::Ward;
			Charge.Scope = EWoRWardScope::Elemental;
			break;
		case ESkillEffectType::NegateDamage:
		case ESkillEffectType::NegateDamageTotal:
		default:
			Charge.Verb = EWoRAbsorbVerb::Barrier;
			break;
		}
		Charge.Mode = SkillEffectClassification::IsNegatePool(Effect.EffectType) ? EWoRChargeMode::Pool : EWoRChargeMode::Uses;
		Charge.Magnitude = FMath::RoundToInt(Effect.EffectValue);
		Charge.MaxUses = Effect.Charges;
		Charge.EffectID = Effect.EffectID;
		Charge.SourceKey = Effect.SourceKey;
		Charge.bPartOfCharacter = SurvivesDeath(Effect);  // D-253
		const int32 Turns = Effect.bPermanent ? 0 : Effect.RemainingTurns;  // D-092
		Absorbers->RemoveAbsorbsFrom(Effect.EffectID, Effect.SourceKey);
		if (!Absorbers->ApplyAbsorb(Charge, Turns, Source).IsValid())
		{
			return EEffectApplicationResult::Rejected;
		}
		if (Effect.bFiresOncePerMatch)
		{
			RecordFiredOnce(Target, FiredOnceKey);
		}
		return EEffectApplicationResult::Applied;
	}

	Effect.SourceActor = Source;
	Effect.SourceAbilityName = SourceAbility;
	Effect.SourceTeamIndex = SourceTeam;
	Effect.InitialDuration = Effect.RemainingTurns;

	// D-054, Q-267
	if (Effect.EffectType == ESkillEffectType::ModifyTurnSpeed || Effect.EffectType == ESkillEffectType::ModifyEnergyCost)
	{
		const UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(this);
		if (IsOnOpposingSide(TurnManager, Target, Source, SourceTeam))
		{
			Effect.EffectValue = -FMath::Abs(Effect.EffectValue);
		}
	}

	if (Effect.IsInstant())
	{
		ApplyEffectLogic(Target, Effect);
		OnEffectApplied.Broadcast(Target, Effect);
		if (Effect.bFiresOncePerMatch)
		{
			RecordFiredOnce(Target, FiredOnceKey);
		}
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Instant %s applied to %s (Value: %.1f, not stored)"),
			   *Effect.EffectName, *Target->GetName(), Effect.EffectValue);
		return EEffectApplicationResult::Applied;
	}

	ApplyTimingRule(Target, Effect);

	TArray<FActiveSkillEffect> &Effects = ActiveEffects.FindOrAdd(Target);

	// D-012, D-053
	FActiveSkillEffect *ExistingEffect = FindEffectByIdentity(Target, Effect.EffectID, Effect.SourceKey);
	if (ExistingEffect && UWoREffectMirrorComponent::OwnsLifetime(Target))
	{
		Target->FindComponentByClass<UWoREffectMirrorComponent>()->ForgetEnded(*ExistingEffect);
	}

	if (!ExistingEffect && Effect.bDoesNotStack && FindEffectByID(Target, Effect.EffectID))
	{
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: %s rejected — doesn't stack, another source's copy is held"),
			   *Target->GetName(), *Effect.EffectName);
		return EEffectApplicationResult::Rejected;
	}

	if (ExistingEffect)
	{
		// Q-044, D-012
		const bool bValueChanged = !FMath::IsNearlyEqual(Effect.EffectValue, ExistingEffect->EffectValue);

		if (Effect.bCanStack && ExistingEffect->CanAddStack())
		{
			ExistingEffect->CurrentStacks++;
			ExistingEffect->EffectValue = Effect.EffectValue;

			if (Effect.bRefreshDurationOnReapply)
			{
				ExistingEffect->RemainingTurns = Effect.InitialDuration;
				ExistingEffect->HolderTurns = Effect.HolderTurns;
			}

			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: %s stacked to %d on %s"),
				   *Target->GetName(), *Effect.EffectName, ExistingEffect->CurrentStacks, *Target->GetName());

			OnEffectStacksChanged.Broadcast(Target, *ExistingEffect, ExistingEffect->CurrentStacks);
			if (bApplyingCastEffect)
			{
				OnEffectReapplied.Broadcast(Target, *ExistingEffect);
			}

			if (IsSpeedEffect(Effect.EffectType))
			{
				NotifySpeedChanged(Target);
			}

			return EEffectApplicationResult::StackAdded;
		}

		const float PreviousValue = ExistingEffect->EffectValue;
		ExistingEffect->EffectValue = Effect.EffectValue;

		if (bValueChanged && IsSpeedEffect(Effect.EffectType))
		{
			NotifySpeedChanged(Target);
		}

		if (Effect.bRefreshDurationOnReapply)
		{
			ExistingEffect->RemainingTurns = Effect.InitialDuration;
			ExistingEffect->HolderTurns = Effect.HolderTurns;
		}

		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: %s re-applied by the same source — value %.1f -> %.1f, %d turns left"),
			   *Target->GetName(), *Effect.EffectName, PreviousValue, Effect.EffectValue, ExistingEffect->RemainingTurns);

		OnEffectDurationChanged.Broadcast(Target, *ExistingEffect, ExistingEffect->RemainingTurns);
		if (bApplyingCastEffect)
		{
			OnEffectReapplied.Broadcast(Target, *ExistingEffect);
		}
		return EEffectApplicationResult::DurationRefreshed;
	}

	Effects.Add(Effect);

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Applied %s to %s (ID: %d, Duration: %d, Value: %.1f)"),
		   *Effect.EffectName, *Target->GetName(), Effect.EffectID, Effect.RemainingTurns, Effect.EffectValue);

	FActiveSkillEffect Fired = Effect;
	const auto FindStored = [this, Target, &Fired]() { return FindEffectByIdentity(Target, Fired.EffectID, Fired.SourceKey); };
	// D-282
	const bool bWaitsForTrigger = Fired.ProcessTiming == ESkillEffectTiming::OnTrigger && SkillEffectClassification::IsActionChange(Fired.EffectType);
	if (!Fired.bDelayFirstExecution && Fired.ProcessTiming != ESkillEffectTiming::Immediate && !bWaitsForTrigger)
	{
		ApplyEffectLogic(Target, Fired);
		if (FActiveSkillEffect *Stored = FindStored())
		{
			Stored->bProcessedThisTurn = true;
		}
	}

	if (Effect.ProcessTiming == ESkillEffectTiming::Immediate)
	{
		ApplyEffectLogic(Target, Fired);

		if (FActiveSkillEffect *Stored = Effect.bPermanent ? nullptr : FindStored())
		{
			Stored->bPendingRemoval = true;
		}
	}

	if (!FindStored())
	{
		if (Effect.bFiresOncePerMatch)
		{
			RecordFiredOnce(Target, FiredOnceKey);
		}
		return EEffectApplicationResult::Applied;
	}

	if (IsSpeedEffect(Effect.EffectType))
	{
		NotifySpeedChanged(Target);
	}

	OnEffectApplied.Broadcast(Target, Effect);

	if (Effect.bFiresOncePerMatch)
	{
		RecordFiredOnce(Target, FiredOnceKey);
	}

	return EEffectApplicationResult::Applied;
}

void USkillEffectManager::ApplyEffects(AActor *Target, const TArray<FActiveSkillEffect> &Effects,
									   AActor *Source, const FString &SourceAbility, int32 SourceTeam)
{
	for (const FActiveSkillEffect &Effect : Effects)
	{
		ApplyEffect(Target, Effect, Source, SourceAbility, SourceTeam);
	}
}

void USkillEffectManager::ApplyInfusionDOT(
	AActor *Target,
	const FString &AbilityName,
	int32 AbilityID,
	ESpellElement InfusedElement,
	float DOTDamage,
	int32 Duration,
	AActor *Source,
	int32 SourceTeam)
{
	FActiveSkillEffect InfusionEffect = FActiveSkillEffect::CreateFromInfusion(
		AbilityName,
		AbilityID,
		InfusedElement,
		DOTDamage,
		Duration);

	ApplyEffect(Target, InfusionEffect, Source, AbilityName + TEXT(" (Infused)"), SourceTeam);
}

void USkillEffectManager::ApplyEquipmentEffects(
	AActor *Target,
	const TArray<FGatheredEffect> &Effects)
{
	if (!Target)
	{
		return;
	}

	for (const FGatheredEffect &G : Effects)
	{
		const FSkillEffect &Source = G.Effect;
		if (!Source.IsValid())
		{
			continue;
		}

		// D-053
		TArray<FActiveSkillEffect> Runtimes = FActiveSkillEffect::CreateAllFromSkillEffect(
			Source.EffectName, G.DefID, Source, G.BundleIndex);

		for (FActiveSkillEffect &Runtime : Runtimes)
		{
			Runtime.SourceKey = G.SourceKey;
			Runtime.bFromGear = true;
			ApplyEffect(Target, Runtime, nullptr, Source.EffectName, -1);
		}
	}
}

int32 USkillEffectManager::SwapEquipmentEffects(
	AActor *Target,
	const TArray<FGatheredEffect> &OldEffects,
	const TArray<FGatheredEffect> &NewEffects)
{
	if (!Target)
	{
		return 0;
	}
	const auto SameGearEffect = [](const FGatheredEffect &A, const FGatheredEffect &B)
	{
		return A.DefID == B.DefID && A.BundleIndex == B.BundleIndex && A.SourceKey == B.SourceKey;
	};
	const auto Lists = [&SameGearEffect](const TArray<FGatheredEffect> &Effects, const FGatheredEffect &Effect)
	{
		return Effects.ContainsByPredicate([&](const FGatheredEffect &Other) { return SameGearEffect(Other, Effect); });
	};

	int32 Removed = 0;
	for (const FGatheredEffect &Old : OldEffects)
	{
		if (Lists(NewEffects, Old) || !Old.Effect.IsValid())
		{
			continue;
		}
		bool bRemovedAny = false;
		for (const FActiveSkillEffect &Runtime :
			 FActiveSkillEffect::CreateAllFromSkillEffect(Old.Effect.EffectName, Old.DefID, Old.Effect, Old.BundleIndex))
		{
			bRemovedAny |= RemoveEffectByIdentity(Target, Runtime.EffectID, Old.SourceKey);
		}
		Removed += bRemovedAny ? 1 : 0;
	}

	// Q-081
	TArray<FGatheredEffect> Added;
	for (const FGatheredEffect &New : NewEffects)
	{
		if (!Lists(OldEffects, New) && New.Effect.IsLastingPassive())
		{
			Added.Add(New);
		}
	}
	ApplyEquipmentEffects(Target, Added);

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Gear swap on %s: %d gear effect(s) off, %d on"),
		   *Target->GetName(), Removed, Added.Num());
	return Removed + Added.Num();
}

namespace
{
	// Q-042y
	bool PayTickThroughGAS(AActor *Actor, const FActiveSkillEffect &Effect)
	{
		UWoREffectMirrorComponent *Mirror = UWoREffectMirrorComponent::ReadsFromGAS() && Actor
												? Actor->FindComponentByClass<UWoREffectMirrorComponent>()
												: nullptr;
		return Mirror && Mirror->PayTick(Effect);
	}

	bool PayPayoutThroughGAS(AActor *Actor, const FActiveSkillEffect &Effect, const UCharacterDataComponent &Char)
	{
		const int32 HPBefore = Char.CurrentHP;
		const int32 EPBefore = Char.CurrentEP;
		if (!PayTickThroughGAS(Actor, Effect))
		{
			return false;
		}
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: %s %s paid through GAS, HP %d -> %d, EP %d -> %d"),
			   *Actor->GetName(), *UEnum::GetValueAsString(Effect.EffectType), *Effect.EffectName, HPBefore, Char.CurrentHP,
			   EPBefore, Char.CurrentEP);
		return true;
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	static FAutoConsoleCommandWithWorld GStartingEffectsCmd(
		TEXT("wor.Effects.PrintStarting"),
		TEXT("Inspect the active combatant's starting effects per gear source (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
				USkillEffectManager *Mgr = WoRFight::Get<USkillEffectManager>(GI);
				if (Mgr)
				{
					Mgr->WOR_StartingEffects();
				}
				else
				{
					UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] wor.Effects.PrintStarting: no subsystem (no PIE world?)."));
				}
			}));

	static FAutoConsoleCommandWithWorld GPrintAllEffectsCmd(
		TEXT("wor.Effects.PrintAll"),
		TEXT("Print active effects for every tracked actor (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
				USkillEffectManager *Mgr = WoRFight::Get<USkillEffectManager>(GI);
				if (Mgr)
				{
					Mgr->DebugPrintAllEffects();
				}
				else
				{
					UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] wor.Effects.PrintAll: no subsystem (no PIE world?)."));
				}
			}));

	static FAutoConsoleCommandWithWorld GPrintEffectsCmd(
		TEXT("wor.Effects.Print"),
		TEXT("Print active effects for the active combatant (PIE debug)."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
				USkillEffectManager *Mgr = WoRFight::Get<USkillEffectManager>(GI);
				if (!Mgr)
				{
					UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] wor.Effects.Print: no subsystem (no PIE world?)."));
					return;
				}
				UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(GI);
				AActor *Actor = TurnMgr ? TurnMgr->GetCurrentActor() : nullptr;
				if (!Actor)
				{
					UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] wor.Effects.Print: no active combatant (combat not active?)."));
					return;
				}
				Mgr->DebugPrintEffects(Actor);
			}));
}
#endif

void USkillEffectManager::WOR_StartingEffects()
{
	UTurnManager *TurnMgr = WoRFight::Get<UTurnManager>(this);
	if (!TurnMgr)
	{
		UE_LOG(LogWoREffects, Warning, TEXT("[WOR_StartingEffects] No TurnManager subsystem."));
		return;
	}

	AActor *Actor = TurnMgr->GetCurrentActor();
	if (!Actor)
	{
		UE_LOG(LogWoREffects, Warning, TEXT("[WOR_StartingEffects] No active character (combat not active?)."));
		return;
	}

	ULoadoutComponent *LC = Actor->FindComponentByClass<ULoadoutComponent>();
	if (!LC)
	{
		UE_LOG(LogWoREffects, Warning, TEXT("[WOR_StartingEffects] No LoadoutComponent on %s."), *Actor->GetName());
		return;
	}

	UE_LOG(LogWoREffects, Display, TEXT("=== STARTING EFFECTS — %s ==="), *Actor->GetName());

	auto PrintSpecs = [](const TCHAR *SourceLabel, const TArray<FSkillEffect> &Specs) -> int32
	{
		for (const FSkillEffect &E : Specs)
		{
			UE_LOG(LogWoREffects, Display, TEXT("  PRE [%s] %s — %d payload(s), %d condition(s)"),
				   SourceLabel,
				   E.EffectName.IsEmpty() ? TEXT("(unnamed)") : *E.EffectName,
				   E.Payloads.Num(), E.Conditions.Num());
		}
		return Specs.Num();
	};

	int32 Labeled = 0;
	LC->ForEachContributingGear([&Labeled, &PrintSpecs](const FWeaponLoadoutEntry *Weapon, const FRingLoadoutEntry *Adapter)
	{
		Labeled += Weapon ? PrintSpecs(TEXT("ActiveWeapon"), Weapon->WeaponEntry.Weapon->GetStartingEffects())
						  : PrintSpecs(TEXT("ActiveAdapter"), Adapter->RingEntry.Ring->GetStartingEffects());
	});
	if (const UEvolutionItemData *Seat = LC->GetCharacterSlotEvolution().Item)
	{
		Labeled += PrintSpecs(TEXT("InnateEvolution"), Seat->GetStartingEffects());
	}

	const int32 Total = LC->GetActiveEffects(Actor).Num();
	UE_LOG(LogWoREffects, Display, TEXT("  PRE total: %d labeled vs %d from GetActiveEffects%s"),
		   Labeled, Total,
		   Labeled == Total ? TEXT(" — MATCH") : TEXT(" — MISMATCH (coverage drift; fix this tool)"));

	const TArray<FActiveSkillEffect> Active = GetActiveEffects(Actor);
	for (const FActiveSkillEffect &E : Active)
	{
		UE_LOG(LogWoREffects, Display, TEXT("  POST %s — %s (ID=%d)"), *E.EffectName,
			   *UEnum::GetValueAsString(E.EffectType), E.EffectID);
	}
	UE_LOG(LogWoREffects, Display, TEXT("  POST applied: %d"), Active.Num());
	UE_LOG(LogWoREffects, Display, TEXT("======================"));
}

void USkillEffectManager::ApplyPhysicalDamageEffect(
	AActor *Target,
	const FString &WeaponName,
	int32 WeaponID,
	uint8 PhysicalType,
	int32 StatusBuildup,
	float InfusionMultiplier,
	int32 HitCount,
	AActor *Source,
	int32 SourceTeam)
{
	FActiveSkillEffect Effect = FActiveSkillEffect::CreateFromPhysicalDamageType(
		WeaponName,
		WeaponID,
		PhysicalType,
		StatusBuildup,
		InfusionMultiplier,
		HitCount);

	FString TypeName;
	switch (PhysicalType)
	{
	case 0:
		TypeName = TEXT("Bleed");
		break;
	case 1:
		TypeName = TEXT("Armor Break");
		break;
	case 2:
		TypeName = TEXT("Stun");
		break;
	default:
		TypeName = TEXT("Unknown");
		break;
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Applying %s from %s (Buildup: %d × %.1f × %d hits)"),
		   *TypeName, *WeaponName, StatusBuildup, InfusionMultiplier, HitCount);

	ApplyEffect(Target, Effect, Source, WeaponName, SourceTeam);
}

void USkillEffectManager::ApplyWeaponInfusionDOT(
	AActor *Target,
	const FString &AbilityName,
	const FString &WeaponName,
	int32 AbilityID,
	ESpellElement InfusedElement,
	float BaseDOTDamage,
	int32 Duration,
	float WeaponInfusionMultiplier,
	AActor *Source,
	int32 SourceTeam)
{
	FActiveSkillEffect Effect = FActiveSkillEffect::CreateFromWeaponInfusion(
		AbilityName,
		WeaponName,
		AbilityID,
		InfusedElement,
		BaseDOTDamage,
		Duration,
		WeaponInfusionMultiplier);

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Applying weapon-infused DOT: %s (%.1f damage × %.1f multiplier)"),
		   *Effect.EffectName, BaseDOTDamage, WeaponInfusionMultiplier);

	ApplyEffect(Target, Effect, Source, AbilityName + TEXT(" (Weapon Infused)"), SourceTeam);
}

bool USkillEffectManager::RemoveEffectByID(AActor *Target, int32 EffectID)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return false;
	}

	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		if (Effects[i].EffectID == EffectID)
		{
			FActiveSkillEffect RemovedEffect = Effects[i];
			bool bWasSpeedEffect = IsSpeedEffect(RemovedEffect.EffectType);

			Effects.RemoveAt(i);

			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %s from %s (by ID)"),
				   *RemovedEffect.EffectName, *Target->GetName());

			OnEffectRemoved.Broadcast(Target, RemovedEffect);

			if (bWasSpeedEffect)
			{
				NotifySpeedChanged(Target);
			}

			return true;
		}
	}

	return false;
}

int32 USkillEffectManager::RemoveEffectsByName(AActor *Target, const FString &EffectName)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return 0;
	}

	int32 RemovedCount = 0;
	bool bSpeedChanged = false;
	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		if (Effects[i].EffectName == EffectName)
		{
			FActiveSkillEffect RemovedEffect = Effects[i];

			if (IsSpeedEffect(RemovedEffect.EffectType))
			{
				bSpeedChanged = true;
			}

			Effects.RemoveAt(i);
			RemovedCount++;

			OnEffectRemoved.Broadcast(Target, RemovedEffect);
		}
	}

	if (RemovedCount > 0)
	{
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %d effects named '%s' from %s"),
			   RemovedCount, *EffectName, *Target->GetName());
	}

	if (bSpeedChanged)
	{
		NotifySpeedChanged(Target);
	}

	return RemovedCount;
}

bool USkillEffectManager::RemoveEffectByIdentity(AActor *Target, int32 EffectID, int32 SourceKey)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return false;
	}

	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];
	const int32 Index = Effects.IndexOfByPredicate([EffectID, SourceKey](const FActiveSkillEffect &Effect)
	{
		return Effect.EffectID == EffectID && Effect.SourceKey == SourceKey;
	});
	if (Index == INDEX_NONE)
	{
		return false;
	}

	const FActiveSkillEffect RemovedEffect = Effects[Index];
	Effects.RemoveAt(Index);
	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %s from %s (by identity)"),
		   *RemovedEffect.EffectName, *Target->GetName());
	OnEffectRemoved.Broadcast(Target, RemovedEffect);
	if (IsSpeedEffect(RemovedEffect.EffectType))
	{
		NotifySpeedChanged(Target);
	}
	return true;
}

int32 USkillEffectManager::CleanseEffectsByType(AActor *Target, ESkillEffectType EffectType)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return 0;
	}

	int32 RemovedCount = 0;
	for (const FActiveSkillEffect &Effect : TArray<FActiveSkillEffect>(ActiveEffects[Target]))
	{
		if (Effect.EffectType == EffectType && Effect.IsCleansable())
		{
			RemovedCount += RemoveEffectByIdentity(Target, Effect.EffectID, Effect.SourceKey) ? 1 : 0;
		}
	}
	return RemovedCount;
}

int32 USkillEffectManager::RemoveEffectsByType(AActor *Target, ESkillEffectType EffectType)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return 0;
	}

	bool bWasSpeedEffect = IsSpeedEffect(EffectType);
	int32 RemovedCount = 0;
	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		if (Effects[i].EffectType == EffectType)
		{
			FActiveSkillEffect RemovedEffect = Effects[i];
			Effects.RemoveAt(i);
			RemovedCount++;

			OnEffectRemoved.Broadcast(Target, RemovedEffect);
		}
	}

	if (RemovedCount > 0 && bWasSpeedEffect)
	{
		NotifySpeedChanged(Target);
	}

	return RemovedCount;
}

int32 USkillEffectManager::RemoveAllBuffs(AActor *Target)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return 0;
	}

	int32 RemovedCount = 0;
	bool bSpeedChanged = false;
	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		if (Effects[i].IsBuff() && Effects[i].IsCleansable())
		{
			FActiveSkillEffect RemovedEffect = Effects[i];

			if (IsSpeedEffect(RemovedEffect.EffectType))
			{
				bSpeedChanged = true;
			}

			Effects.RemoveAt(i);
			RemovedCount++;

			OnEffectRemoved.Broadcast(Target, RemovedEffect);
		}
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %d buffs from %s"),
		   RemovedCount, *Target->GetName());

	if (bSpeedChanged)
	{
		NotifySpeedChanged(Target);
	}

	return RemovedCount;
}

int32 USkillEffectManager::RemoveAllDebuffs(AActor *Target)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return 0;
	}

	int32 RemovedCount = 0;
	bool bSpeedChanged = false;
	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		if (Effects[i].IsDebuff() && Effects[i].IsCleansable())
		{
			FActiveSkillEffect RemovedEffect = Effects[i];

			if (IsSpeedEffect(RemovedEffect.EffectType))
			{
				bSpeedChanged = true;
			}

			Effects.RemoveAt(i);
			RemovedCount++;

			OnEffectRemoved.Broadcast(Target, RemovedEffect);
		}
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %d debuffs from %s"),
		   RemovedCount, *Target->GetName());

	if (bSpeedChanged)
	{
		NotifySpeedChanged(Target);
	}

	return RemovedCount;
}

int32 USkillEffectManager::RemoveAllDOTs(AActor *Target)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return 0;
	}

	int32 RemovedCount = 0;
	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Target];

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		if (Effects[i].IsDOT())
		{
			FActiveSkillEffect RemovedEffect = Effects[i];
			Effects.RemoveAt(i);
			RemovedCount++;

			OnEffectRemoved.Broadcast(Target, RemovedEffect);
		}
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %d DOTs from %s"),
		   RemovedCount, *Target->GetName());

	return RemovedCount;
}

void USkillEffectManager::RemoveAllEffects(AActor *Target)
{
	if (!Target || !ActiveEffects.Contains(Target))
	{
		return;
	}

	const TArray<FActiveSkillEffect> Removed = MoveTemp(ActiveEffects[Target]);
	ActiveEffects.Remove(Target);
	bool bSpeedChanged = false;

	for (const FActiveSkillEffect &Effect : Removed)
	{
		if (IsSpeedEffect(Effect.EffectType))
		{
			bSpeedChanged = true;
		}
		OnEffectRemoved.Broadcast(Target, Effect);
	}

	const int32 Count = Removed.Num();

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed all %d effects from %s"),
		   Count, *Target->GetName());

	if (bSpeedChanged)
	{
		NotifySpeedChanged(Target);
	}
}

void USkillEffectManager::ResetForNewCombat()
{
	for (const FWoRFiredOnceKey &Key : FiredOnceThisMatch)
	{
		const AActor *Holder = Key.Holder.ResolveObjectPtr();
		if (UWoRTurnEffectTracker *Tracker = Holder ? Holder->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr)
		{
			Tracker->ResetFightRecords();
		}
	}
	for (const TPair<TWeakObjectPtr<AActor>, TArray<FGatheredEffect>> &Armed : ArmedConditionals)
	{
		const AActor *Holder = Armed.Key.Get();
		if (UWoRTurnEffectTracker *Tracker = Holder ? Holder->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr)
		{
			Tracker->ResetFightRecords();
		}
	}
	FiredOnceThisMatch.Empty();
	ArmedConditionals.Empty();
	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] FiredOnceThisMatch + ArmedConditionals reset for new combat"));
}

bool USkillEffectManager::HasFiredOnce(AActor *Holder, const FWoRFiredOnceKey &Key) const
{
	const UWoRTurnEffectTracker *Tracker = Holder ? Holder->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr;
	if (Tracker && UWoREffectMirrorComponent::ReadsFromGAS())
	{
		return Tracker->HasFiredOnce(Key.EffectID, Key.SourceKey);
	}
	return FiredOnceThisMatch.Contains(Key);
}

void USkillEffectManager::RecordFiredOnce(AActor *Holder, const FWoRFiredOnceKey &Key)
{
	FiredOnceThisMatch.Add(Key);
	if (UWoRTurnEffectTracker *Tracker = Holder ? Holder->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr)
	{
		Tracker->RecordFiredOnce(Key.EffectID, Key.SourceKey);
	}
}

const TArray<FGatheredEffect> *USkillEffectManager::FindArmedConditionals(const AActor *Actor) const
{
	const UWoRTurnEffectTracker *Tracker = Actor ? Actor->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr;
	if (Tracker && UWoREffectMirrorComponent::ReadsFromGAS())
	{
		return Tracker->GetArmedConditionals();
	}
	return ArmedConditionals.Find(Actor);
}

void USkillEffectManager::ArmConditionalEffects(AActor *Actor, const TArray<FGatheredEffect> &Conditionals)
{
	if (!Actor)
	{
		return;
	}
	ArmedConditionals.Add(Actor, Conditionals);
	if (UWoRTurnEffectTracker *Tracker = Actor->FindComponentByClass<UWoRTurnEffectTracker>())
	{
		Tracker->ArmConditionals(Conditionals);
	}
	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Armed %d conditional effect(s) on %s"),
		   Conditionals.Num(), *Actor->GetName());
}

void USkillEffectManager::ClearAllEffects()
{
	const auto Removed = MoveTemp(ActiveEffects);
	ActiveEffects.Empty();
	for (const TPair<TWeakObjectPtr<AActor>, TArray<FGatheredEffect>> &Armed : ArmedConditionals)
	{
		const AActor *Holder = Armed.Key.Get();
		if (UWoRTurnEffectTracker *Tracker = Holder ? Holder->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr)
		{
			Tracker->DisarmConditionals();
		}
	}
	ArmedConditionals.Empty();

	int32 TotalCount = 0;
	for (const auto &Pair : Removed)
	{
		TotalCount += Pair.Value.Num();
		if (Pair.Key.IsValid())
		{
			for (const FActiveSkillEffect &Effect : Pair.Value)
			{
				OnEffectRemoved.Broadcast(Pair.Key.Get(), Effect);
			}
		}
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Cleared all effects (%d total)"), TotalCount);
}

int32 USkillEffectManager::RemoveEffectsBySource(AActor *Source)
{
	if (!Source)
	{
		return 0;
	}

	int32 TotalRemoved = 0;
	TArray<TWeakObjectPtr<AActor>> ActorsWithSpeedChanges;

	for (auto &Pair : ActiveEffects)
	{
		if (!Pair.Key.IsValid())
			continue;

		TArray<FActiveSkillEffect> &Effects = Pair.Value;
		bool bSpeedChangedForActor = false;

		for (int32 i = Effects.Num() - 1; i >= 0; --i)
		{
			if (Effects[i].SourceActor == Source)
			{
				FActiveSkillEffect RemovedEffect = Effects[i];

				if (IsSpeedEffect(RemovedEffect.EffectType))
				{
					bSpeedChangedForActor = true;
				}

				Effects.RemoveAt(i);
				TotalRemoved++;

				OnEffectRemoved.Broadcast(Pair.Key.Get(), RemovedEffect);
			}
		}

		if (bSpeedChangedForActor)
		{
			ActorsWithSpeedChanges.Add(Pair.Key);
		}
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Removed %d effects from source %s"),
		   TotalRemoved, *Source->GetName());

	for (const TWeakObjectPtr<AActor> &Actor : ActorsWithSpeedChanges)
	{
		if (Actor.IsValid())
		{
			NotifySpeedChanged(Actor.Get());
		}
	}

	return TotalRemoved;
}

void USkillEffectManager::ProcessStartOfTurnEffects(AActor *Actor)
{
	if (!Actor)
	{
		return;
	}

	ResetTurnFlags(Actor);

	// D-051
	UWoRTurnEffectTracker *Tracker = Actor->FindComponentByClass<UWoRTurnEffectTracker>();
	const bool bGASLifetime = UWoREffectMirrorComponent::OwnsLifetime(Actor);
	if (bGASLifetime)
	{
		Tracker->OnHolderTurnStart();
		Actor->FindComponentByClass<UWoREffectMirrorComponent>()->ReleaseEndedCopies();
	}
	ExpireFinishedHolderTurnSpans(Actor);
	if (Tracker && !bGASLifetime)
	{
		Tracker->OnHolderTurnStart();
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Processing start-of-turn effects for %s"),
		   *Actor->GetName());

	ProcessEffectsWithTiming(Actor, ESkillEffectTiming::StartOfOwnTurn);

	ProcessEffectsWithTiming(Actor, ESkillEffectTiming::Persistent);

	ProcessTriggerEffects(Actor, ESkillTrigger::OnTurnStart);
	WoRCombatEvents::Send(Actor, WoRTags::Event_Combat_TurnStart, Actor);  // Q-044j
}

void USkillEffectManager::ProcessEndOfTurnEffects(AActor *Actor)
{
	if (!Actor)
	{
		return;
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Processing end-of-turn effects for %s"),
		   *Actor->GetName());

	ProcessEffectsWithTiming(Actor, ESkillEffectTiming::EndOfOwnTurn);

	ProcessTriggerEffects(Actor, ESkillTrigger::OnTurnEnd);
	WoRCombatEvents::Send(Actor, WoRTags::Event_Combat_TurnEnd, Actor);  // Q-044j

	UWoRTurnEffectTracker *Tracker = Actor->FindComponentByClass<UWoRTurnEffectTracker>();
	const bool bGASLifetime = UWoREffectMirrorComponent::OwnsLifetime(Actor);
	if (bGASLifetime)
	{
		Tracker->OnHolderTurnEnd();
	}
	CountHolderTurnSpans(Actor);
	if (Tracker && !bGASLifetime)
	{
		Tracker->OnHolderTurnEnd();
	}
	TickDurations(Actor);

	if (ActiveEffects.Contains(Actor))
	{
		TArray<FActiveSkillEffect> &Effects = ActiveEffects[Actor];

		for (int32 i = Effects.Num() - 1; i >= 0; --i)
		{
			if (Effects[i].bPendingRemoval)
			{
				FActiveSkillEffect RemovedEffect = Effects[i];
				Effects.RemoveAt(i);
				OnEffectRemoved.Broadcast(Actor, RemovedEffect);
			}
		}
	}
}

void USkillEffectManager::ProcessTriggerEffects(AActor *Actor, ESkillTrigger Trigger, float TriggerValue)
{
	TArray<FActiveSkillEffect> *Effects = Actor ? ActiveEffects.Find(Actor) : nullptr;
	if (!Effects)
	{
		return;
	}

	TArray<FActiveSkillEffect> ToFire;
	for (FActiveSkillEffect &Effect : *Effects)
	{
		const bool bOnThisTrigger = Effect.TriggerCondition == Trigger ||
									Effect.Conditions.ContainsByPredicate([Trigger](const FSkillCondition &C) { return C.Trigger == Trigger; });
		if (Effect.ProcessTiming != ESkillEffectTiming::OnTrigger || !bOnThisTrigger)
		{
			continue;
		}
		if (!IsTriggerConditionMet(Actor, Effect, TriggerValue))
		{
			Effect.bTriggerActive = false;
			continue;
		}
		if (!Effect.bTriggerActive)
		{
			Effect.bTriggerActive = SkillTriggerUtils::IsThresholdTrigger(Trigger);
			ToFire.Add(Effect);
		}
	}

	for (FActiveSkillEffect &Fired : ToFire)
	{
		const auto IsFired = [&Fired](const FActiveSkillEffect &Candidate)
		{
			return Candidate.EffectID == Fired.EffectID && Candidate.SourceKey == Fired.SourceKey &&
				   Candidate.EffectType == Fired.EffectType && Candidate.EffectName == Fired.EffectName;
		};
		const TArray<FActiveSkillEffect> *Live = ActiveEffects.Find(Actor);
		if (!Live || !Live->ContainsByPredicate(IsFired))
		{
			continue;
		}

		ApplyEffectLogic(Actor, Fired);
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Trigger activated: %s on %s"),
			   *Fired.EffectName, *Actor->GetName());

		if (TArray<FActiveSkillEffect> *After = ActiveEffects.Find(Actor))
		{
			if (FActiveSkillEffect *LiveEffect = After->FindByPredicate(IsFired))
			{
				ConsumeCharge(Actor, *LiveEffect);
			}
		}
	}
}

void USkillEffectManager::ProcessEffectsWithTiming(AActor *Actor, ESkillEffectTiming Timing)
{
	TArray<FActiveSkillEffect> *Effects = ActiveEffects.Find(Actor);
	if (!Effects)
	{
		return;
	}

	TArray<FActiveSkillEffect> Claimed;
	for (FActiveSkillEffect &Effect : *Effects)
	{
		if (Effect.ProcessTiming == Timing && !Effect.bProcessedThisTurn)
		{
			Effect.bProcessedThisTurn = true;
			Claimed.Add(Effect);
		}
	}

	for (FActiveSkillEffect &Pending : Claimed)
	{
		const TArray<FActiveSkillEffect> *Live = ActiveEffects.Find(Actor);
		const bool bStillActive = Live && Live->ContainsByPredicate([&Pending](const FActiveSkillEffect &Candidate)
																	 { return Candidate.EffectID == Pending.EffectID &&
																			  Candidate.SourceKey == Pending.SourceKey &&
																			  Candidate.EffectType == Pending.EffectType &&
																			  Candidate.EffectName == Pending.EffectName; });
		if (!bStillActive)
		{
			continue;
		}

		ApplyEffectLogic(Actor, Pending);
		OnEffectTriggered.Broadcast(Actor, Pending);
	}
}

// TODO: obsolete since B-225: every timed effect ApplyEffect stores counts holder turns (FTurnSpan), so none reaches this plain tick-down.
void USkillEffectManager::TickDurations(AActor *Actor)
{
	if (!ActiveEffects.Contains(Actor))
	{
		return;
	}

	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Actor];
	bool bSpeedChanged = false;

	for (int32 i = Effects.Num() - 1; i >= 0; --i)
	{
		FActiveSkillEffect &Effect = Effects[i];

		if (Effect.bPermanent)
		{
			continue;
		}

		if (Effect.ProcessTiming == ESkillEffectTiming::Immediate || Effect.bCountsHolderTurns)
		{
			continue;
		}

		Effect.RemainingTurns--;

		OnEffectDurationChanged.Broadcast(Actor, Effect, Effect.RemainingTurns);

		if (Effect.RemainingTurns <= 0)
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s expired on %s"),
				   *Effect.EffectName, *Actor->GetName());

			if (IsSpeedEffect(Effect.EffectType))
			{
				bSpeedChanged = true;
			}

			FActiveSkillEffect ExpiredEffect = Effect;
			Effects.RemoveAt(i);

			OnEffectRemoved.Broadcast(Actor, ExpiredEffect);
		}
	}

	if (bSpeedChanged)
	{
		NotifySpeedChanged(Actor);
	}
}

void USkillEffectManager::CountHolderTurnSpans(AActor *Actor)
{
	TArray<FActiveSkillEffect> *Effects = Actor ? ActiveEffects.Find(Actor) : nullptr;
	if (!Effects)
	{
		return;
	}

	const UWoREffectMirrorComponent *GASLifetime =
		UWoREffectMirrorComponent::OwnsLifetime(Actor) ? Actor->FindComponentByClass<UWoREffectMirrorComponent>() : nullptr;
	TArray<FActiveSkillEffect> Counted;
	for (FActiveSkillEffect &Effect : *Effects)
	{
		if (Effect.bCountsHolderTurns && !Effect.bPermanent)
		{
			const int32 TrackedTurnsLeft = GASLifetime ? GASLifetime->GetTrackedTurnsLeft(Effect) : INDEX_NONE;
			if (TrackedTurnsLeft >= 0)
			{
				Effect.HolderTurns.TurnsLeft = TrackedTurnsLeft;
			}
			else
			{
				Effect.HolderTurns.CountHolderTurn();
			}
			Effect.RemainingTurns = Effect.HolderTurns.TurnsLeft;
			Counted.Add(Effect);
		}
	}
	for (const FActiveSkillEffect &Effect : Counted)
	{
		OnEffectDurationChanged.Broadcast(Actor, Effect, Effect.RemainingTurns);
	}
}

void USkillEffectManager::ExpireFinishedHolderTurnSpans(AActor *Actor)
{
	TArray<FActiveSkillEffect> *Effects = Actor ? ActiveEffects.Find(Actor) : nullptr;
	if (!Effects)
	{
		return;
	}

	TArray<FActiveSkillEffect> Expired;
	for (int32 i = Effects->Num() - 1; i >= 0; --i)
	{
		const FActiveSkillEffect &Effect = (*Effects)[i];
		if (Effect.bCountsHolderTurns && !Effect.bPermanent && Effect.HolderTurns.EndsAtHolderTurnStart())
		{
			Expired.Add(Effect);
			Effects->RemoveAt(i);
		}
	}

	bool bSpeedChanged = false;
	for (const FActiveSkillEffect &Effect : Expired)
	{
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s ended on %s as its turn started (holder-turn span)"),
			   *Effect.EffectName, *Actor->GetName());
		bSpeedChanged |= IsSpeedEffect(Effect.EffectType);
		OnEffectRemoved.Broadcast(Actor, Effect);
	}

	if (bSpeedChanged)
	{
		NotifySpeedChanged(Actor);
	}
}

bool USkillEffectManager::ConsumeCharge(AActor *Actor, FActiveSkillEffect &Effect)
{
	if (Effect.Charges <= 0)
	{
		return false;
	}

	--Effect.Charges;

	if (Effect.Charges > 0)
	{
		return false;
	}

	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return false;
	}

	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Actor];

	const int32 Index = static_cast<int32>(&Effect - Effects.GetData());
	if (!Effects.IsValidIndex(Index))
	{
		UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] ConsumeCharge: effect ref not in %s's list — skipping removal"),
			   *Actor->GetName());
		return false;
	}

	const bool bWasSpeed = IsSpeedEffect(Effect.EffectType);
	FActiveSkillEffect RemovedEffect = Effect;
	Effects.RemoveAt(Index);

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s charges exhausted on %s — removed"),
		   *RemovedEffect.EffectName, *Actor->GetName());

	OnEffectRemoved.Broadcast(Actor, RemovedEffect);

	if (bWasSpeed)
	{
		NotifySpeedChanged(Actor);
	}

	return true;
}

namespace
{
	int32 FindBestLastStandIndex(const TArray<FActiveSkillEffect> &Effects)
	{
		int32 BestIndex = INDEX_NONE;
		for (int32 Index = 0; Index < Effects.Num(); ++Index)
		{
			if (Effects[Index].EffectType == ESkillEffectType::LastStand &&
				(BestIndex == INDEX_NONE || Effects[Index].EffectValue > Effects[BestIndex].EffectValue))
			{
				BestIndex = Index;
			}
		}
		return BestIndex;
	}
}

bool USkillEffectManager::DoesNextLastStandTakeEffects(AActor *Owner) const
{
	const TArray<FActiveSkillEffect> *Effects = ActiveEffects.Find(Owner);
	const int32 BestIndex = Effects ? FindBestLastStandIndex(*Effects) : INDEX_NONE;
	return BestIndex != INDEX_NONE && (*Effects)[BestIndex].bDeathSaveTakesEffects;
}

bool USkillEffectManager::SurvivesDeath(const FActiveSkillEffect &Effect)
{
	return Effect.bFromGear && Effect.bPermanent;
}

int32 USkillEffectManager::RemoveEffectsOnDeath(AActor *Target)
{
	if (!Target)
	{
		return 0;
	}
	TArray<FActiveSkillEffect> Removed;
	if (TArray<FActiveSkillEffect> *Effects = ActiveEffects.Find(Target))
	{
		TArray<FActiveSkillEffect> Kept;
		for (FActiveSkillEffect &Effect : *Effects)
		{
			(SurvivesDeath(Effect) ? Kept : Removed).Add(MoveTemp(Effect));
		}
		if (Kept.IsEmpty())
		{
			ActiveEffects.Remove(Target);
		}
		else
		{
			*Effects = MoveTemp(Kept);
		}
	}

	bool bSpeedChanged = false;
	for (const FActiveSkillEffect &Effect : Removed)
	{
		bSpeedChanged |= IsSpeedEffect(Effect.EffectType);
		OnEffectRemoved.Broadcast(Target, Effect);
	}
	if (bSpeedChanged)
	{
		NotifySpeedChanged(Target);
	}

	int32 AbsorbersRemoved = 0;
	if (UWoRTurnEffectTracker *Absorbers = Target->FindComponentByClass<UWoRTurnEffectTracker>())
	{
		AbsorbersRemoved = Absorbers->RemoveAbsorbsOnDeath();
	}
	if (UCharacterDataComponent *Holder = GetCharacterDataComponent(Target))
	{
		Holder->ClearWaitingActionChanges();
	}

	// ET-53, D-253
	if (UStatusBuildupManager *Bars = WoRFight::Get<UStatusBuildupManager>(Target))
	{
		Bars->ResetStatusBar(Target);
	}
	UE_LOG(LogWoREffects, Log, TEXT("[SkillEffectManager] %s lost %d buff(s) and debuff(s) and %d absorber(s) (death, D-253)"), *Target->GetName(),
		   Removed.Num(), AbsorbersRemoved);
	return Removed.Num() + AbsorbersRemoved;
}

float USkillEffectManager::ConsumeLastStandCharge(AActor *Owner)
{
	if (!Owner || !ActiveEffects.Contains(Owner))
	{
		return -1.0f;
	}

	TArray<FActiveSkillEffect> &Effects = ActiveEffects[Owner];

	const int32 BestIndex = FindBestLastStandIndex(Effects);

	if (BestIndex == INDEX_NONE)
	{
		return -1.0f;
	}

	const float LastStandHPPercent = Effects[BestIndex].EffectValue;

	ConsumeCharge(Owner, Effects[BestIndex]);

	return LastStandHPPercent;
}

bool USkillEffectManager::IsPayoutType(ESkillEffectType EffectType)
{
	switch (EffectType)
	{
	case ESkillEffectType::DOT:
	case ESkillEffectType::HealthRestore:
	case ESkillEffectType::RestoreHPPercent:
	case ESkillEffectType::EnergyRestore:
	case ESkillEffectType::RestoreEnergyPercent:
	case ESkillEffectType::EnergyDrain:
	case ESkillEffectType::DrainEnergy:
	case ESkillEffectType::DrainHP:
	case ESkillEffectType::SelfDamage:
		return true;
	default:
		return false;
	}
}

bool USkillEffectManager::IsHoldersOwnTurn(const AActor *Target) const
{
	const UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(this);
	return Target && TurnManager && TurnManager->IsCombatActive() && TurnManager->GetCurrentActor() == Target;
}

void USkillEffectManager::ApplyTimingRule(const AActor *Target, FActiveSkillEffect &Effect) const
{
	if (Effect.bPermanent || Effect.ProcessTiming == ESkillEffectTiming::Immediate)
	{
		return;
	}
	// D-051
	if (!Effect.bCountsHolderTurns)
	{
		Effect.StartHolderTurnSpan(Effect.RemainingTurns);
	}
	// Q-044c, Q-063
	const bool bPaysPerTurn = Effect.ProcessTiming == ESkillEffectTiming::StartOfOwnTurn ||
							  Effect.ProcessTiming == ESkillEffectTiming::EndOfOwnTurn ||
							  Effect.ProcessTiming == ESkillEffectTiming::Persistent;
	if (bPaysPerTurn && IsPayoutType(Effect.EffectType))
	{
		Effect.ProcessTiming = ESkillEffectTiming::StartOfOwnTurn;
		Effect.bDelayFirstExecution = !IsHoldersOwnTurn(Target);
	}
}

int32 USkillEffectManager::GetDotTickDamage(AActor *Actor, const FActiveSkillEffect &Effect)
{
	FTickMathInputs Inputs;
	Inputs.Value = Effect.GetStackedValue();
	Inputs.bShareOfMaxHP = Effect.bShareOfMaxHP;
	if (!Effect.bShareOfMaxHP)
	{
		Inputs.ElementResistance = WoRResistance::GetElementDamageResistance(Actor, Effect.Element);
	}
	return WoRTickMath::GetDotTickDamage(Inputs);
}

void USkillEffectManager::ApplyEffectLogic(AActor *Actor, FActiveSkillEffect &Effect)
{
	UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);

	if (!CharComp)
	{
		UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] No CharacterDataComponent on %s"),
			   *Actor->GetName());
		return;
	}

	float Value = Effect.GetStackedValue();

	switch (Effect.EffectType)
	{
	case ESkillEffectType::DOT:
	{
		int32 DamageToApply = GetDotTickDamage(Actor, Effect);
		// D-092
		int32 Negated = 0;
		if (UWoRTurnEffectTracker *Absorbers = Actor->FindComponentByClass<UWoRTurnEffectTracker>())
		{
			Negated = Absorbers->AbsorbHit(DamageToApply, Effect.Element, EPhysicalDamageType::None);
			DamageToApply -= Negated;
		}

		const int32 HPBeforeTick = CharComp->CurrentHP;
		if (Negated == 0 && PayTickThroughGAS(Actor, Effect))
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: DOT %s paid through GAS, HP %d -> %d"), *Actor->GetName(),
				   *Effect.EffectName, HPBeforeTick, CharComp->CurrentHP);
		}
		else if (DamageToApply > 0)
		{
			CharComp->ServerTakeDamage(DamageToApply);
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s took %d DOT damage from %s (value %.1f, %s; %d negated; can be lethal)"),
				   *Actor->GetName(), DamageToApply, *Effect.EffectName, Effect.GetStackedValue(), *UEnum::GetValueAsString(Effect.Element), Negated);
		}
		else if (Negated > 0)
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s's absorbers stopped the whole %s tick (%d)"), *Actor->GetName(),
				   *Effect.EffectName, Negated);
		}

		if (Effect.BuildupPerTick > 0.0f)
		{
			if (UGameInstance *GI = GetGameInstance())
			{
				if (UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(GI))
				{
					AActor *BuildupSource = Effect.SourceActor.IsValid() ? Effect.SourceActor.Get() : Actor;
					const int32 BuildupAmount = FMath::RoundToInt(Effect.BuildupPerTick);
					SBM->AddStatusBuildup(BuildupSource, Actor, BuildupAmount,
										  Effect.Element, EPhysicalDamageType::None);
					UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s gained %d %s buildup from %s tick"),
						   *Actor->GetName(), BuildupAmount,
						   *UEnum::GetValueAsString(Effect.Element), *Effect.EffectName);
				}
			}
		}
		break;
	}

	case ESkillEffectType::HealthRestore:
		if (IsImmuneToEffectType(Actor, ESkillEffectType::HealthRestore))
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: HoT '%s' suppressed by HealBlock (no heal this tick)"),
				   *Actor->GetName(), *Effect.EffectName);
		}
		else if (const int32 HPBeforeTick = CharComp->CurrentHP; PayTickThroughGAS(Actor, Effect))
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: HoT %s paid through GAS, HP %d -> %d"), *Actor->GetName(),
				   *Effect.EffectName, HPBeforeTick, CharComp->CurrentHP);
			BroadcastHealing(Effect.SourceActor.Get(), Actor, CharComp->CurrentHP - HPBeforeTick);
		}
		else
		{
			FTickMathInputs Inputs;
			Inputs.Value = Value;
			Inputs.HealingReceivedPercent = GetTotalStatModifier(Actor, ESkillEffectType::HealingReceivedBuff);
			const int32 HealAmount = CharComp->ServerHeal(WoRTickMath::GetHotTickHeal(Inputs));  // S-135: after the boss cap
			BroadcastHealing(Effect.SourceActor.Get(), Actor, HealAmount);
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s healed %d from %s"),
				   *Actor->GetName(), HealAmount, *Effect.EffectName);
		}
		break;

	case ESkillEffectType::EnergyRestore:
		if (PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			break;
		}
		CharComp->ServerGainEnergy(FMath::RoundToInt(Value));
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s gained %d energy from %s"),
			   *Actor->GetName(), FMath::RoundToInt(Value), *Effect.EffectName);
		break;

	case ESkillEffectType::EnergyDrain:
		if (PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			break;
		}
		CharComp->ServerSpendEnergy(FMath::RoundToInt(Value));
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s lost %d energy from %s"),
			   *Actor->GetName(), FMath::RoundToInt(Value), *Effect.EffectName);
		break;

	case ESkillEffectType::DamageBuff:
	case ESkillEffectType::DamageDebuff:
	case ESkillEffectType::DefenseBuff:
	case ESkillEffectType::DefenseDebuff:
	case ESkillEffectType::SpeedBuff:
	case ESkillEffectType::SpeedDebuff:
	case ESkillEffectType::MindBuff:
	case ESkillEffectType::MindDebuff:
	case ESkillEffectType::BodyBuff:
	case ESkillEffectType::BodyDebuff:
	case ESkillEffectType::SpiritBuff:
	case ESkillEffectType::SpiritDebuff:
	case ESkillEffectType::CritChanceBuff:
	case ESkillEffectType::CritChanceDebuff:
	case ESkillEffectType::SpellSpeedBuff:
	case ESkillEffectType::SpellSpeedDebuff:
	case ESkillEffectType::ActionSpeedBuff:
	case ESkillEffectType::ActionSpeedDebuff:
	case ESkillEffectType::RawDamageBuff:
	case ESkillEffectType::RawDamageDebuff:
	case ESkillEffectType::SpellDamageBuff:
	case ESkillEffectType::SpellDamageDebuff:
	case ESkillEffectType::StatusMultiplierBuff:
	case ESkillEffectType::StatusMultiplierDebuff:
	case ESkillEffectType::EfficiencyBuff:
	case ESkillEffectType::EfficiencyDebuff:
	case ESkillEffectType::SpellCostBuff:
	case ESkillEffectType::SpellCostDebuff:
	case ESkillEffectType::ResistanceBuff:
	case ESkillEffectType::ResistanceDebuff:
	case ESkillEffectType::SpellSizeBuff:
	case ESkillEffectType::SpellSizeDebuff:
	case ESkillEffectType::MaxEnergyBuff:
	case ESkillEffectType::MaxEnergyDebuff:
	case ESkillEffectType::MaxHPBuff:
	case ESkillEffectType::MaxHPDebuff:
	case ESkillEffectType::TurnSpeedBuff:
	case ESkillEffectType::TurnSpeedDebuff:
	case ESkillEffectType::LuckBuff:
	case ESkillEffectType::LuckDebuff:
	case ESkillEffectType::ReflexBuff:
	case ESkillEffectType::ReflexDebuff:
	case ESkillEffectType::CritDamageDebuff:
	case ESkillEffectType::MaxActionsBuff:
	case ESkillEffectType::MaxActionsDebuff:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Stat modifier %s active on %s (%.1f%%)"),
			   *Effect.EffectName, *Actor->GetName(), Value);
		break;

	// D-015
	case ESkillEffectType::RemoveSpeedDebuff:
		CleanseEffectsByType(Actor, ESkillEffectType::SpeedDebuff);
		break;

	case ESkillEffectType::RemoveDamageDebuff:
		CleanseEffectsByType(Actor, ESkillEffectType::DamageDebuff);
		break;

	case ESkillEffectType::RemoveDefenseDebuff:
		CleanseEffectsByType(Actor, ESkillEffectType::DefenseDebuff);
		break;

	case ESkillEffectType::SelfDamage:
		if (PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			break;
		}
		CharComp->ServerTakeDamage(FMath::RoundToInt(Value));
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s took %d self-damage from %s"),
			   *Actor->GetName(), FMath::RoundToInt(Value), *Effect.EffectName);
		break;

	case ESkillEffectType::Stun:
	case ESkillEffectType::HealBlock:
	case ESkillEffectType::Silenced:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s active on %s (gate effect)"),
			   *Effect.EffectName, *Actor->GetName());
		break;

	case ESkillEffectType::RandomSkill:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s has RandomSkill active - its turn is played at random"),
			   *Actor->GetName());
		break;

	case ESkillEffectType::ModifyDamageDealt:
	case ESkillEffectType::ReduceDamageTaken:
	case ESkillEffectType::IncreaseDamageTaken:
	case ESkillEffectType::ModifyHealing:
	case ESkillEffectType::ModifyCritChance:
	case ESkillEffectType::ModifyCritDamage:
	case ESkillEffectType::ModifyEnergyCost:
	case ESkillEffectType::ModifyTurnSpeed:
	case ESkillEffectType::ModifyStatusResist:
	case ESkillEffectType::HealingReceivedBuff:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Passive stat modifier %s active on %s (%.1f%%)"),
			   *Effect.EffectName, *Actor->GetName(), Value);
		break;

	case ESkillEffectType::RestoreHPPercent:
	{
		if (const int32 HPBefore = CharComp->CurrentHP;
			!IsImmuneToEffectType(Actor, ESkillEffectType::RestoreHPPercent) && PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			BroadcastHealing(Effect.SourceActor.Get(), Actor, CharComp->CurrentHP - HPBefore);
			break;
		}
		if (CharComp->MaxHP > 0)
		{
			const int32 Amount = FMath::RoundToInt(CharComp->MaxHP * Value / CombatConstants::STAT_PERCENT_DIVISOR);
			const int32 Healed = HealActor(Actor, Amount, Effect.SourceActor.Get(), ESkillEffectType::RestoreHPPercent);
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s restored %d HP (%.1f%% of MaxHP) from %s"),
				   *Actor->GetName(), Healed, Value, *Effect.EffectName);
		}
		break;
	}
	case ESkillEffectType::RestoreEnergyPercent:
	{
		if (PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			break;
		}
		if (CharComp->MaxEP > 0)
		{
			const int32 Amount = FMath::RoundToInt(CharComp->MaxEP * Value / CombatConstants::STAT_PERCENT_DIVISOR);
			if (Amount > 0)
			{
				CharComp->ServerGainEnergy(Amount);
				UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s restored %d EP (%.1f%% of MaxEP) from %s"),
					   *Actor->GetName(), Amount, Value, *Effect.EffectName);
			}
		}
		break;
	}
	case ESkillEffectType::DrainHP:
	{
		if (PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			break;
		}
		const int32 Amount = FMath::RoundToInt(Value);
		if (Amount > 0)
		{
			CharComp->ServerTakeDamage(Amount);
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s drained %d HP from %s (lethal)"),
				   *Actor->GetName(), Amount, *Effect.EffectName);
		}
		break;
	}
	case ESkillEffectType::DrainEnergy:
	{
		if (PayPayoutThroughGAS(Actor, Effect, *CharComp))
		{
			break;
		}
		const int32 Amount = FMath::RoundToInt(Value);
		if (Amount > 0)
		{
			CharComp->ServerSpendEnergy(Amount);
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s drained %d EP from %s"),
				   *Actor->GetName(), Amount, *Effect.EffectName);
		}
		break;
	}

	case ESkillEffectType::DamageReflect:
	case ESkillEffectType::ReflectPhysicalDamage:
	case ESkillEffectType::ReflectSpellDamage:
	case ESkillEffectType::Lifesteal:
	case ESkillEffectType::AbsorbDamage:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Passive defensive %s active on %s"),
			   *Effect.EffectName, *Actor->GetName());
		break;

	case ESkillEffectType::GrantDOTImmunity:
	case ESkillEffectType::GrantStunImmunity:
	case ESkillEffectType::GrantSilenceImmunity:
	case ESkillEffectType::GrantAllStatusImmunity:
	case ESkillEffectType::GrantFireImmunity:
	case ESkillEffectType::GrantWaterImmunity:
	case ESkillEffectType::GrantEarthImmunity:
	case ESkillEffectType::GrantWindImmunity:
	case ESkillEffectType::GrantLightImmunity:
	case ESkillEffectType::GrantDarknessImmunity:
	case ESkillEffectType::GrantLightningImmunity:
	case ESkillEffectType::GrantVoidImmunity:
	case ESkillEffectType::GrantRealityImmunity:
	case ESkillEffectType::GrantElementImmunity:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Immunity %s active on %s"),
			   *Effect.EffectName, *Actor->GetName());
		break;

	case ESkillEffectType::ApplyBurnToTarget:
	case ESkillEffectType::ApplyChillToTarget:
	case ESkillEffectType::ApplyStunToTarget:
	case ESkillEffectType::ApplyDOTOnHit:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s armed on %s — fires on hit (Phase B hook pending)"),
			   *Effect.EffectName, *Actor->GetName());
		break;

	case ESkillEffectType::Cleanse:  // ET-47 (S-60): every debuff off the one it lands on, as its effect text says
	case ESkillEffectType::CleanseSelf:
	{
		const int32 Removed = RemoveAllDebuffs(Actor);
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s cleansed %d debuff(s) via %s"),
			   *Actor->GetName(), Removed, *Effect.EffectName);
		break;
	}
	case ESkillEffectType::CleanseAllies:
	{
		UTurnManager *TM = WoRFight::Get<UTurnManager>(this);
		if (TM)
		{
			const int32 TeamIndex = TM->GetActorTeam(Actor);
			const TArray<AActor *> Allies = TM->GetTeamMembers(TeamIndex);
			int32 CleansedCount = 0;
			for (AActor *Ally : Allies)
			{
				if (Ally && Ally != Actor)
				{
					RemoveAllDebuffs(Ally);
					++CleansedCount;
				}
			}
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] CleanseAllies on %s cleansed %d ally(ies)"),
				   *Actor->GetName(), CleansedCount);
		}
		break;
	}

	case ESkillEffectType::ExtraAction:
	{
		UTurnManager *TM = WoRFight::Get<UTurnManager>(this);
		if (TM)
		{
			// D-133
			// OBSOLETE (B-341): RequestExtraTurn (an owed turn in the speed pick) retired.
			TM->GrantBonusTurn(Actor);
		}
		break;
	}
	// Q-170g
	case ESkillEffectType::GainActions:
		CharComp->GainActions(FMath::RoundToInt(Value), /*bMayPassMax=*/true);
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: +%d action(s) via %s, %d now"), *Actor->GetName(),
			   FMath::RoundToInt(Value), *Effect.EffectName, CharComp->CurrentActions);
		break;
	case ESkillEffectType::LoseActions:
		CharComp->LoseActions(FMath::RoundToInt(Value));
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s: -%d action(s) via %s, %d now"), *Actor->GetName(),
			   FMath::RoundToInt(Value), *Effect.EffectName, CharComp->CurrentActions);
		break;
	case ESkillEffectType::GuaranteedCrit:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] GuaranteedCrit active on %s"), *Actor->GetName());
		break;
	case ESkillEffectType::IgnoreDefense:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] IgnoreDefense active on %s"), *Actor->GetName());
		break;
	case ESkillEffectType::DoubleHit:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] DoubleHit active on %s"), *Actor->GetName());
		break;
	case ESkillEffectType::LastStand:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] LastStand armed on %s"), *Actor->GetName());
		break;

	// D-096, D-134
	case ESkillEffectType::PushBack:
	case ESkillEffectType::PullForward:
	{
		if (!Effect.IsInstant())
		{
			UE_LOG(LogWoREffects, Warning, TEXT("[SkillEffectManager] %s on %s has a duration; row moves must be authored with Duration 0 - ignored"),
				   *Effect.EffectName, *Actor->GetName());
			break;
		}
		UGameInstance *GI = GetGameInstance();
		UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(GI);
		const UActionExecutor *AE = WoRFight::Get<UActionExecutor>(GI);
		if (Grid && AE)
		{
			const bool bPush = Effect.EffectType == ESkillEffectType::PushBack;
			const bool bMoved = bPush ? Grid->PushActorBack(Actor, AE->GetArenaCenter())
									  : Grid->PullActorForward(Actor, AE->GetArenaCenter());
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] %s %s %s via %s"), *Actor->GetName(),
				   bMoved ? TEXT("was") : TEXT("could not be"), bPush ? TEXT("pushed back") : TEXT("pulled forward"),
				   *Effect.EffectName);
		}
		break;
	}

	case ESkillEffectType::StatusIncrease:
	{
		if (Value > 0.0f)
		{
			if (UGameInstance *GI = GetGameInstance())
			{
				if (UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(GI))
				{
					AActor *BuildupSource = Effect.SourceActor.IsValid() ? Effect.SourceActor.Get() : Actor;
					SBM->AddStatusBuildup(BuildupSource, Actor, Value,
										  Effect.Element, EPhysicalDamageType::None);
					UE_LOG(LogWoREffects, Verbose,
						   TEXT("[SkillEffectManager] %s built %.1f %s status on %s via %s"),
						   *(BuildupSource ? BuildupSource->GetName() : FString(TEXT("?"))),
						   Value, *UEnum::GetValueAsString(Effect.Element),
						   *Actor->GetName(), *Effect.EffectName);
				}
			}
		}
		break;
	}
	case ESkillEffectType::StatusDecrease:
	{
		if (Value > 0.0f)
		{
			if (UGameInstance *GI = GetGameInstance())
			{
				if (UStatusBuildupManager *SBM = WoRFight::Get<UStatusBuildupManager>(GI))
				{
					SBM->ReduceStatusBuildupByAmount(Actor, Value);
					UE_LOG(LogWoREffects, Verbose,
						   TEXT("[SkillEffectManager] %s status buildup reduced by %.1f via %s"),
						   *Actor->GetName(), Value, *Effect.EffectName);
				}
			}
		}
		break;
	}

	default:
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Unhandled effect type for %s"),
			   *Effect.EffectName);
		break;
	}
}

void USkillEffectManager::OnDamageDealtHandler(AActor *Attacker, AActor *Target, int32 Damage, bool bCritical)
{
	if (!Attacker || !Target || Damage <= 0)
	{
		return;
	}
	// TODO: B-043 - an attacker-side event and the crit flag (WoRCombatEvents.h).
	WoRCombatEvents::Send(Target, WoRTags::Event_Combat_Hit, Attacker, Damage);  // Q-044j

	if (HasEffectOfType(Attacker, ESkillEffectType::Lifesteal))
	{
		const float LifestealPct = GetTotalStatModifier(Attacker, ESkillEffectType::Lifesteal) / CombatConstants::STAT_PERCENT_DIVISOR;
		const int32 HealAmount = FMath::Max(1, FMath::RoundToInt(Damage * LifestealPct));
		const int32 Healed = HealActor(Attacker, HealAmount, Attacker);
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Lifesteal: %s healed %d from hit on %s"), *Attacker->GetName(), Healed,
			   *Target->GetName());
	}

	if (HasEffectOfType(Attacker, ESkillEffectType::ApplyBurnToTarget))
	{
		const float Magnitude = GetTotalStatModifier(Attacker, ESkillEffectType::ApplyBurnToTarget);
		const float Damage_ApplyBurn = Magnitude > 0 ? Magnitude : ON_HIT_DOT_DEFAULT_DAMAGE;
		const int32 BurnID = GetTypeHash(Attacker) ^ static_cast<uint32>(ESkillEffectType::ApplyBurnToTarget);
		const FString BurnName = SkillEffectDisplayNames::GetDisplayName(ESkillEffectType::DOT, ESpellElement::Fire);
		FActiveSkillEffect Burn = FActiveSkillEffect::CreateDOT(BurnName, BurnID, Damage_ApplyBurn, ON_HIT_DOT_TURNS, ESpellElement::Fire);
		ApplyEffect(Target, Burn, Attacker, BurnName, -1);
	}

	if (HasEffectOfType(Attacker, ESkillEffectType::ApplyChillToTarget))
	{
		const float Magnitude = GetTotalStatModifier(Attacker, ESkillEffectType::ApplyChillToTarget);
		const float Damage_ApplyChill = Magnitude > 0 ? Magnitude : ON_HIT_DOT_DEFAULT_DAMAGE;
		const int32 ChillID = GetTypeHash(Attacker) ^ static_cast<uint32>(ESkillEffectType::ApplyChillToTarget);
		const FString ChillName = SkillEffectDisplayNames::GetDisplayName(ESkillEffectType::DOT, ESpellElement::Water);
		FActiveSkillEffect Chill = FActiveSkillEffect::CreateDOT(ChillName, ChillID, Damage_ApplyChill, ON_HIT_DOT_TURNS, ESpellElement::Water);
		ApplyEffect(Target, Chill, Attacker, ChillName, -1);
	}

	for (const FActiveSkillEffect &OnHitDOT : GetEffectsByType(Attacker, ESkillEffectType::ApplyDOTOnHit))
	{
		if (OnHitDOT.Element == ESpellElement::None || OnHitDOT.Element == ESpellElement::Generic)
		{
			continue;
		}
		const float DOTDamage = OnHitDOT.EffectValue > 0 ? OnHitDOT.EffectValue : ON_HIT_DOT_DEFAULT_DAMAGE;
		const int32 DOTID = GetTypeHash(Attacker) ^ static_cast<uint32>(ESkillEffectType::ApplyDOTOnHit) ^
							(static_cast<uint32>(OnHitDOT.Element) << 8);
		const FString DOTName = SkillEffectDisplayNames::GetDisplayName(ESkillEffectType::DOT, OnHitDOT.Element);
		FActiveSkillEffect DOT = FActiveSkillEffect::CreateDOT(DOTName, DOTID, DOTDamage, ON_HIT_DOT_TURNS, OnHitDOT.Element);
		ApplyEffect(Target, DOT, Attacker, DOTName, -1);
	}

	if (bCritical && HasEffectOfType(Attacker, ESkillEffectType::ApplyStunToTarget))
	{
		const int32 StunID = GetTypeHash(Attacker) ^ static_cast<uint32>(ESkillEffectType::ApplyStunToTarget);
		FActiveSkillEffect Stun = FActiveSkillEffect::CreateBuff(
			TEXT("Stun"), StunID, ESkillEffectType::Stun, 0.0f, 1);
		ApplyEffect(Target, Stun, Attacker, TEXT("Stun"), -1);
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] ApplyStunToTarget fired on crit: %s stunned %s"),
			   *Attacker->GetName(), *Target->GetName());
	}
}

void USkillEffectManager::OnDefenseResolvedHandler(AActor *Defender, AActor *Attacker,
												   EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex,
												   float AttackEnergyCost)
{

	if (!Defender || !Attacker)
	{
		return;
	}
	// TODO: B-043 - the defense type and perfect flag as event tags when an ability needs them.
	WoRCombatEvents::Send(Defender, WoRTags::Event_Combat_DefenseResolved, Attacker, AttackEnergyCost);

	TArray<ESkillTrigger> OutcomeTriggers;
	SkillTriggerUtils::DefenseOutcomeToTriggers(DefenseType, bPerfect, OutcomeTriggers);
	FireDefenseTriggerEffects(Defender, Attacker, OutcomeTriggers, DefenseType, bPerfect, AttackEnergyCost);
}

void USkillEffectManager::OnFlawlessParryHandler(AActor *Defender, AActor *Attacker)
{
	if (!Defender || !Attacker)
	{
		return;
	}
	FireDefenseTriggerEffects(Defender, Attacker, {ESkillTrigger::OnFlawlessParry}, EDefenseType::None, /*bPerfect=*/true,
							  /*AttackEnergyCost=*/0.0f);
}

void USkillEffectManager::FireDefenseTriggerEffects(AActor *Defender, AActor *Attacker, const TArray<ESkillTrigger> &OutcomeTriggers,
													EDefenseType DefenseType, bool bPerfect, float AttackEnergyCost)
{
	if (!Defender || !Attacker)
	{
		return;
	}

	UActionExecutor *AE = WoRFight::Get<UActionExecutor>(this);
	UTurnManager *TM = WoRFight::Get<UTurnManager>(this);

	struct FPerspective { AActor *Owner; AActor *Target; };
	const FPerspective Perspectives[] = { { Defender, Attacker }, { Attacker, Defender } };

	for (const FPerspective &P : Perspectives)
	{
		AActor *Owner = P.Owner;
		AActor *Target = P.Target;

		const TArray<FGatheredEffect> *FoundArmed = FindArmedConditionals(Owner);
		if (!FoundArmed)
		{
			continue;
		}
		const TArray<FGatheredEffect> Armed = *FoundArmed;

		for (const FGatheredEffect &G : Armed)
		{
			const FSkillEffect &E = G.Effect;

			const FSkillConditionGroup Group = SkillConditions::GroupOf(E);
			if (!Group.ContainsByPredicate([](const FWoRCondition &C) { return SkillConditions::IsDefenseOutcome(C.Trigger); }))
			{
				continue;
			}

			const bool bFires = IsSkillGroupMet(Group, ESkillCheck::Defense, Owner, Target, Defender, OutcomeTriggers);

			if (bFires && AE)
			{
				const int32 OwnerTeam = TM ? TM->GetActorTeam(Owner) : -1;

				for (int32 PayloadIndex = 0; PayloadIndex < E.Payloads.Num(); ++PayloadIndex)
				{
					const FSkillEffectPayload &Payload = E.Payloads[PayloadIndex];
					if (Payload.EffectType == ESkillEffectType::None)
					{
						continue;
					}

					TArray<AActor *> AppTargets;
					AE->GetEffectTargets(Owner, { Target }, Payload.Target, Payload.TargetCount, OwnerTeam, AppTargets);
					if (AppTargets.Num() == 0)
					{
						continue;
					}

					const int32 PayloadEffectID =
						EffectIdentity::PackEffectID(G.DefID, G.BundleIndex, PayloadIndex);

					const int32 RuntimeValue =
						(Payload.EffectType == ESkillEffectType::StatusIncrease ||
						 Payload.EffectType == ESkillEffectType::StatusDecrease ||
						 Payload.EffectType == ESkillEffectType::DOT ||
						 SkillEffectClassification::IsNegate(Payload.EffectType) ||
						 Payload.Magnitude <= 0.0f) // S-8: Magnitude 0 reads Value, as the cast path and card text do
							? Payload.Value
							: FMath::RoundToInt(Payload.Magnitude * 100.0f);

					for (AActor *AppTarget : AppTargets)
					{
						FActiveSkillEffect Runtime = FActiveSkillEffect::BuildRuntimeFromPayload(
							E.EffectName,
							PayloadEffectID,
							Payload,
							TArray<FSkillCondition>{},
							E.bStackable,
							E.MaxStacks,
							E.bFiresOncePerMatch,
							Payload.Element,
							/*bAutoDetectTimingByType*/ true);

						Runtime.EffectValue = (Payload.AttackCostScale > 0.0f)
							? static_cast<float>(FMath::RoundToInt(Payload.AttackCostScale * AttackEnergyCost))
							: ((RuntimeValue != 0) ? static_cast<float>(RuntimeValue) : (Payload.Magnitude * 100.0f));

						// D-053, D-011
						Runtime.bDoesNotStack = E.bDoesNotStack;
						if (G.SourceKey != 0)
						{
							Runtime.SourceKey = static_cast<int32>(HashCombine(static_cast<uint32>(G.SourceKey), GetTypeHash(Owner->GetUniqueID())));
						}

						// D-015
						Runtime.bFromGear = (AppTarget == Owner);
						ApplyEffect(AppTarget, Runtime, Owner, E.EffectName, OwnerTeam);

						UE_LOG(LogWoREffects, Verbose, TEXT("[DefenseTrigger] FIRE: %s (ID=%d) %s -> %s outcome=%s perfect=%d"),
							   *E.EffectName, PayloadEffectID, *GetNameSafe(Owner),
							   *GetNameSafe(AppTarget), *UEnum::GetValueAsString(DefenseType), bPerfect);
					}
				}
			}
		}
	}
}

TArray<FActiveSkillEffect> USkillEffectManager::GetActiveEffects(AActor *Actor) const
{
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return TArray<FActiveSkillEffect>();
	}

	return ActiveEffects[Actor];
}

TArray<FActiveSkillEffect> USkillEffectManager::GetHeldEffects(AActor *Actor) const
{
	UWoREffectMirrorComponent *Mirror = Actor && (UWoREffectMirrorComponent::ReadsFromGAS() || !Actor->HasAuthority())
											? Actor->FindComponentByClass<UWoREffectMirrorComponent>()
											: nullptr;
	return Mirror ? Mirror->ReadHeldEffects(GetActiveEffects(Actor)) : GetActiveEffects(Actor);
}

int32 USkillEffectManager::PreviewDotTickDamage(AActor *Actor, const FActiveSkillEffect &Effect, bool bAfterAbsorbers) const
{
	UWoREffectMirrorComponent *Mirror = Actor && (UWoREffectMirrorComponent::ReadsFromGAS() || !Actor->HasAuthority())
											? Actor->FindComponentByClass<UWoREffectMirrorComponent>()
											: nullptr;
	const int32 FromGAS = Mirror ? Mirror->PreviewDotTick(Effect) : INDEX_NONE;
	const int32 Tick = FromGAS != INDEX_NONE ? FromGAS : GetDotTickDamage(Actor, Effect);
	// D-092
	const UWoRTurnEffectTracker *Absorbers = Actor && bAfterAbsorbers ? Actor->FindComponentByClass<UWoRTurnEffectTracker>() : nullptr;
	return FMath::Max(0, Tick - (Absorbers ? Absorbers->PreviewAbsorb(Tick, Effect.Element, EPhysicalDamageType::None) : 0));
}

TArray<FActiveSkillEffect> USkillEffectManager::GetEffectsByType(AActor *Actor, ESkillEffectType EffectType) const
{
	TArray<FActiveSkillEffect> Result;

	if (const UAbilitySystemComponent *ASC = UWoREffectMirrorComponent::GetGASReadSource(Actor, EffectType))
	{
		for (const FWoRActiveEffectView &View : FWoREffectSpecBuilder::GetEffectsOfType(*ASC, EffectType))
		{
			FActiveSkillEffect &Effect = Result.AddDefaulted_GetRef();
			Effect.EffectType = View.Identity.EffectType;
			Effect.Element = View.Identity.Element;
			Effect.PhysicalType = View.Identity.PhysicalType;
			Effect.bKeyedIce = View.Identity.bKeyedIce;
			Effect.DamageScope = View.Identity.DamageScope;
			Effect.EffectID = View.Identity.EffectID;
			Effect.SourceKey = View.Identity.SourceKey;
			Effect.bFromGear = View.Identity.bFromGear;
			const bool bHasValue = !FMath::IsNearlyZero(View.Identity.EffectValue);
			Effect.EffectValue = bHasValue ? View.Identity.EffectValue : View.Magnitude;
			Effect.CurrentStacks = bHasValue ? FMath::Max(1, FMath::RoundToInt(View.Magnitude / View.Identity.EffectValue)) : 1;
		}
		return Result;
	}

	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return Result;
	}

	for (const FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectType == EffectType)
		{
			Result.Add(Effect);
		}
	}

	return Result;
}

bool USkillEffectManager::HasEffectByID(AActor *Actor, int32 EffectID) const
{
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return false;
	}

	for (const FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectID == EffectID)
		{
			return true;
		}
	}

	return false;
}

bool USkillEffectManager::HasEffectOfType(AActor *Actor, ESkillEffectType EffectType) const
{
	if (const UAbilitySystemComponent *ASC = UWoREffectMirrorComponent::GetGASReadSource(Actor, EffectType))
	{
		return UWoREffectMirrorComponent::HasEffectOfType(*ASC, EffectType);
	}
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return false;
	}

	for (const FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectType == EffectType)
		{
			return true;
		}
	}

	return false;
}

bool USkillEffectManager::HasCleansableEffectOfType(AActor *Actor, ESkillEffectType EffectType) const
{
	if (const UAbilitySystemComponent *ASC = UWoREffectMirrorComponent::GetGASReadSource(Actor, EffectType))
	{
		return UWoREffectMirrorComponent::HasCleansableEffectOfType(*ASC, EffectType);
	}
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return false;
	}
	return ActiveEffects[Actor].ContainsByPredicate([EffectType](const FActiveSkillEffect &Effect)
	{
		return Effect.EffectType == EffectType && Effect.IsCleansable();
	});
}

bool USkillEffectManager::IsConditionHeld(const FSkillCondition &Condition, AActor *Owner, AActor *Target) const
{
	return IsSkillGroupMet(TArray<FSkillCondition>{Condition}, ESkillCheck::State, Owner, Target);
}

bool USkillEffectManager::IsSkillGroupMet(const TArray<FSkillCondition> &Conditions, ESkillCheck Check, AActor *Owner, AActor *Target,
										  AActor *Defender, const TArray<ESkillTrigger> &Fired) const
{
	return IsSkillGroupMet(SkillConditions::ToAuthored(Conditions), Check, Owner, Target, Defender, Fired);
}

bool USkillEffectManager::IsSkillGroupMet(const FSkillConditionGroup &Group, ESkillCheck Check, AActor *Owner, AActor *Target,
										  AActor *Defender, const TArray<ESkillTrigger> &Fired) const
{
	const auto ReadFighter = [this, Defender](AActor *Actor, FWoRFighterState &Out)
	{
		const UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);
		if (!CharComp)
		{
			return false;
		}
		Out.CurrentHP = CharComp->CurrentHP;
		Out.MaxHP = CharComp->MaxHP;
		Out.CurrentEP = CharComp->CurrentEP;
		Out.MaxEP = CharComp->MaxEP;
		Out.bDefender = Actor == Defender;
		return true;
	};
	const auto ReadTeam = [&](ECondSubject Team, EWoRConditionWho TeamWho, TArray<FWoRFighterState> &Out)
	{
		if (!Group.ContainsByPredicate([TeamWho](const FWoRCondition &C) { return C.Who == TeamWho; }))
		{
			return;
		}
		for (AActor *Member : ResolveSubjectActors(Team, Owner, Target))
		{
			FWoRFighterState State;
			if (ReadFighter(Member, State))
			{
				Out.Add(State);
			}
		}
	};

	FWoRFighterState SelfState;
	FWoRFighterState TargetState;
	FWoRConditionContext Context;
	SkillConditions::PrepareContext(Context, Check, Fired);
	Context.Self = Owner && ReadFighter(Owner, SelfState) ? &SelfState : nullptr;
	Context.Target = Target && ReadFighter(Target, TargetState) ? &TargetState : nullptr;
	ReadTeam(ECondSubject::SelfTeam, EWoRConditionWho::SelfTeam, Context.SelfTeam);
	ReadTeam(ECondSubject::TargetTeam, EWoRConditionWho::TargetTeam, Context.TargetTeam);
	return SkillConditions::IsGroupMet(Group, Check, Context, Target != nullptr);
}

FGameplayTagContainer USkillEffectManager::GetEffectTags(AActor *Actor) const
{
	FGameplayTagContainer Tags;
	for (const ESkillEffectType Type : WoRTags::TaggedEffectTypes())
	{
		if (HasEffectOfType(Actor, Type))
		{
			Tags.AddTag(WoRTags::EffectTypeToTag(Type));
		}
	}
	return Tags;
}

float USkillEffectManager::GetTotalStatModifier(AActor *Actor, ESkillEffectType ModifierType) const
{
	if (const UAbilitySystemComponent *ASC = UWoREffectMirrorComponent::GetGASReadSource(Actor, ModifierType))
	{
		return FWoREffectSpecBuilder::SumMagnitude(*ASC, ModifierType);
	}
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return 0.0f;
	}

	float Total = 0.0f;

	for (const FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectType == ModifierType)
		{
			Total += Effect.GetStackedValue();
		}
	}

	return Total;
}

float USkillEffectManager::GetTotalStatModifierForElement(AActor *Actor, ESkillEffectType ModifierType, ESpellElement BuildupElement) const
{
	if (const UAbilitySystemComponent *ASC = UWoREffectMirrorComponent::GetGASReadSource(Actor, ModifierType))
	{
		return FWoREffectSpecBuilder::SumMagnitudeForElement(*ASC, ModifierType, BuildupElement);
	}
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return 0.0f;
	}

	float Total = 0.0f;

	for (const FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectType == ModifierType && Effect.Element == BuildupElement)
		{
			Total += Effect.GetStackedValue();
		}
	}

	return Total;
}

float USkillEffectManager::GetTotalStatModifierForHit(AActor *Actor, ESkillEffectType ModifierType, ESpellElement HitElement,
													  bool bHitIsSpell) const
{
	if (const UAbilitySystemComponent *ASC = UWoREffectMirrorComponent::GetGASReadSource(Actor, ModifierType))
	{
		return FWoREffectSpecBuilder::SumMagnitudeForHit(*ASC, ModifierType, HitElement, bHitIsSpell);
	}
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return 0.0f;
	}
	float Total = 0.0f;
	for (const FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectType == ModifierType && WoRDamageScope::Matches(Effect.DamageScope, Effect.Element, HitElement, bHitIsSpell))
		{
			Total += Effect.GetStackedValue();
		}
	}
	return Total;
}

float USkillEffectManager::GetNetStatModifier(AActor *Actor, ESubStat Stat) const
{
	const FStatModifierRow Row = StatModifierTable::Find(Stat);
	auto Sum = [this, Actor, &Row](ESkillEffectType Type) -> float
	{
		if (Type == ESkillEffectType::None)
		{
			return 0.0f;
		}
		return Row.bGenericElementOnly ? GetTotalStatModifierForElement(Actor, Type, ESpellElement::None)
									   : GetTotalStatModifier(Actor, Type);
	};
	const float Buff = Row.bBuffNeverNegative ? FMath::Max(0.0f, Sum(Row.Buff)) : Sum(Row.Buff);
	return Sum(Row.Modify) + Buff - Sum(Row.Debuff);
}

int32 USkillEffectManager::GetEffectCount(AActor *Actor) const
{
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return 0;
	}

	return ActiveEffects[Actor].Num();
}

int32 USkillEffectManager::GetBuffCount(AActor *Actor) const
{
	int32 Count = 0;
	for (const FActiveSkillEffect &Effect : GetHeldEffects(Actor))
	{
		if (Effect.IsBuff())
		{
			Count++;
		}
	}

	return Count;
}

int32 USkillEffectManager::GetDebuffCount(AActor *Actor) const
{
	int32 Count = 0;
	for (const FActiveSkillEffect &Effect : GetHeldEffects(Actor))
	{
		if (Effect.IsDebuff())
		{
			Count++;
		}
	}

	return Count;
}

bool USkillEffectManager::IsStunned(AActor *Actor) const
{
	return HasEffectOfType(Actor, ESkillEffectType::Stun);
}

bool USkillEffectManager::IsSilenced(AActor *Actor) const
{
	return HasEffectOfType(Actor, ESkillEffectType::Silenced);
}

int32 USkillEffectManager::GetSealedEP(AActor *Actor) const
{
	const UCharacterDataComponent *Comp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!Comp || !IsSilenced(Actor))
	{
		return 0;
	}
	return FMath::RoundToInt(Comp->MaxEP * CombatConstants::SILENCE_SEALED_EP_FRACTION);
}

int32 USkillEffectManager::GetSpendableEP(AActor *Actor) const
{
	const UCharacterDataComponent *Comp = Actor ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!Comp)
	{
		return 0;
	}
	return FMath::Max(0, Comp->CurrentEP - GetSealedEP(Actor));
}

bool USkillEffectManager::HasActiveDOT(AActor *Actor) const
{
	return HasEffectOfType(Actor, ESkillEffectType::DOT);
}

int32 USkillEffectManager::HealActor(AActor *Recipient, int32 Amount, AActor *Healer, ESkillEffectType GateType)
{
	UCharacterDataComponent *Comp = Recipient ? Recipient->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (!Comp || Amount <= 0)
	{
		return 0;
	}
	if (IsImmuneToEffectType(Recipient, GateType))
	{
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Heal of %d on %s blocked by HealBlock"), Amount, *Recipient->GetName());
		return 0;
	}
	const int32 Healed = WoRTickMath::AmplifyHeal(Amount, GetTotalStatModifier(Recipient, ESkillEffectType::HealingReceivedBuff));
	if (Healed <= 0)
	{
		return 0;
	}
	const int32 Landed = Comp->ServerHeal(Healed);  // S-135: the popup and OnHealingDone show the heal after the boss cap
	BroadcastHealing(Healer, Recipient, Landed);
	return Landed;
}

void USkillEffectManager::BroadcastHealing(AActor *Healer, AActor *Recipient, int32 Amount) const
{
	UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(this);
	if (Executor && Amount > 0)
	{
		Executor->OnHealingDone.Broadcast(Healer, Recipient, Amount);
	}
	UCombatPresentationComponent *Presentation = Amount > 0 ? UCombatPresentationComponent::Find(Recipient) : nullptr;
	if (Presentation)
	{
		Presentation->SendHeal(Amount);
	}
}

bool USkillEffectManager::IsImmuneToEffectType(AActor *Actor, ESkillEffectType EffectType) const
{
	if (HasEffectOfType(Actor, ESkillEffectType::GrantAllStatusImmunity))
	{
		return true;
	}

	switch (EffectType)
	{
	case ESkillEffectType::Stun:
		return HasEffectOfType(Actor, ESkillEffectType::GrantStunImmunity);
	case ESkillEffectType::Silenced:
		return HasEffectOfType(Actor, ESkillEffectType::GrantSilenceImmunity);
	case ESkillEffectType::DOT:
		return HasEffectOfType(Actor, ESkillEffectType::GrantDOTImmunity);
	case ESkillEffectType::HealthRestore:
	case ESkillEffectType::RestoreHPPercent:
		return HasEffectOfType(Actor, ESkillEffectType::HealBlock);
	default:
		return false;
	}
}

void USkillEffectManager::DebugPrintEffects(AActor *Actor) const
{
	if (!Actor)
	{
		UE_LOG(LogWoREffects, Display, TEXT("[SkillEffectManager] DEBUG: Actor is null"));
		return;
	}

	if (!ActiveEffects.Contains(Actor))
	{
		UE_LOG(LogWoREffects, Display, TEXT("[SkillEffectManager] DEBUG: %s has no active effects"),
			   *Actor->GetName());
		return;
	}

	const TArray<FActiveSkillEffect> &Effects = ActiveEffects[Actor];

	UE_LOG(LogWoREffects, Display, TEXT("[SkillEffectManager] DEBUG: %s has %d effects:"),
		   *Actor->GetName(), Effects.Num());

	for (int32 i = 0; i < Effects.Num(); ++i)
	{
		const FActiveSkillEffect &Effect = Effects[i];
		UE_LOG(LogWoREffects, Display, TEXT("  [%d] %s (ID:%d, Source:%s/%s key %d%s%s%s) - %s, Value:%.1f, Duration:%s, Stacks:%d"),
			   i, *Effect.EffectName, Effect.EffectID,
			   *GetNameSafe(Effect.SourceActor.Get()), *Effect.SourceAbilityName, Effect.SourceKey,
			   Effect.bDoesNotStack ? TEXT(", doesn't stack") : TEXT(""), Effect.bFromGear ? TEXT(", from gear") : TEXT(""),
			   SurvivesDeath(Effect) ? TEXT(", stays at death") : TEXT(", goes at death"),  // D-253
			   *UEnum::GetValueAsString(Effect.EffectType),
			   Effect.EffectValue, *Effect.GetDurationString(), Effect.CurrentStacks);
	}

	int32 FiredOnceUses = 0;
	for (const FWoRFiredOnceKey &Key : FiredOnceThisMatch)
	{
		FiredOnceUses += (Key.Holder == TObjectKey<AActor>(Actor)) ? 1 : 0;
	}
	if (const UWoRTurnEffectTracker *Tracker = Actor->FindComponentByClass<UWoRTurnEffectTracker>())
	{
		UE_LOG(LogWoREffects, Display, TEXT("  Fight records on the tracker (B-042z): %d fires-once use(s), gear %s"),
			   Tracker->NumFiredOnce(), Tracker->GetArmedConditionals() ? TEXT("armed") : TEXT("not armed"));
	}
	UE_LOG(LogWoREffects, Display, TEXT("  Once-per-match uses spent on %s: %d"), *Actor->GetName(), FiredOnceUses);
	UE_LOG(LogWoREffects, Display, TEXT("  EP sealed by Silenced: %d, spendable: %d"), GetSealedEP(Actor), GetSpendableEP(Actor));
}

void USkillEffectManager::DebugPrintAllEffects() const
{
	UE_LOG(LogWoREffects, Display, TEXT("[SkillEffectManager] DEBUG: === ALL ACTIVE EFFECTS ==="));

	int32 TotalEffects = 0;

	for (const auto &Pair : ActiveEffects)
	{
		if (Pair.Key.IsValid())
		{
			DebugPrintEffects(Pair.Key.Get());
			TotalEffects += Pair.Value.Num();
		}
	}

	UE_LOG(LogWoREffects, Display, TEXT("[SkillEffectManager] DEBUG: Total: %d effects on %d actors"),
		   TotalEffects, ActiveEffects.Num());
}

FString USkillEffectManager::GetEffectsSummary(AActor *Actor) const
{
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return TEXT("No effects");
	}

	const TArray<FActiveSkillEffect> &Effects = ActiveEffects[Actor];

	if (Effects.Num() == 0)
	{
		return TEXT("No effects");
	}

	FString Summary;
	for (int32 i = 0; i < Effects.Num(); ++i)
	{
		const FActiveSkillEffect &Effect = Effects[i];
		if (i > 0)
			Summary += TEXT("\n");
		Summary += FString::Printf(TEXT("%s %s (%s)"),
								   *Effect.EffectName, *Effect.GetStackString(), *Effect.GetDurationString());
	}

	return Summary;
}

bool USkillEffectManager::IsTriggerConditionMet(AActor *Actor, const FActiveSkillEffect &Effect, float TriggerValue, AActor *Target) const
{
	(void)TriggerValue;

	if (Effect.Conditions.Num() > 0)
	{
		return IsSkillGroupMet(Effect.Conditions, ESkillCheck::State, Actor, Target);
	}

	return IsSkillGroupMet(SkillConditions::FromLegacy(Effect.TriggerCondition, Effect.TriggerThreshold, Effect.SecondaryTriggerCondition,
														Effect.SecondaryTriggerThreshold, Effect.bRequireBothTriggers),
						   ESkillCheck::State, Actor, nullptr);
}

bool USkillEffectManager::IsSingleTriggerMet(AActor *Actor, ESkillTrigger Trigger, float Threshold) const
{
	UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);
	if (!CharComp)
	{
		return false;
	}

	switch (Trigger)
	{
	case ESkillTrigger::OnHPBelowThreshold:
	{
		float HPPercent = (CharComp->MaxHP > 0)
							  ? (static_cast<float>(CharComp->CurrentHP) / static_cast<float>(CharComp->MaxHP)) * 100.0f
							  : 0.0f;
		return HPPercent < Threshold;
	}

	case ESkillTrigger::OnHPAboveThreshold:
	{
		float HPPercent = (CharComp->MaxHP > 0)
							  ? (static_cast<float>(CharComp->CurrentHP) / static_cast<float>(CharComp->MaxHP)) * 100.0f
							  : 0.0f;
		return HPPercent > Threshold;
	}

	case ESkillTrigger::OnEnergyBelowThreshold:
	{
		float EPPercent = (CharComp->MaxEP > 0)
							  ? (static_cast<float>(CharComp->CurrentEP) / static_cast<float>(CharComp->MaxEP)) * 100.0f
							  : 0.0f;
		return EPPercent < Threshold;
	}

	case ESkillTrigger::OnEnergyAboveThreshold:
	{
		float EPPercent = (CharComp->MaxEP > 0)
							  ? (static_cast<float>(CharComp->CurrentEP) / static_cast<float>(CharComp->MaxEP)) * 100.0f
							  : 0.0f;
		return EPPercent > Threshold;
	}

	case ESkillTrigger::Always:
		return true;

	case ESkillTrigger::OnCrit:
	case ESkillTrigger::OnHit:
	case ESkillTrigger::OnTakeDamage:
	case ESkillTrigger::OnKill:
	case ESkillTrigger::OnDodge:
	case ESkillTrigger::OnBlock:
	case ESkillTrigger::OnGuard:
	case ESkillTrigger::OnTurnStart:
	case ESkillTrigger::OnTurnEnd:
	case ESkillTrigger::OnSpellCast:
	case ESkillTrigger::OnAbilityUsed:
	case ESkillTrigger::OnBattleStart:
	case ESkillTrigger::OnStatusApplied:
	case ESkillTrigger::OnStatusReceived:
		return true;

	default:
		return false;
	}
}

TArray<AActor *> USkillEffectManager::ResolveSubjectActors(ECondSubject Subject, AActor *Owner, AActor *Target) const
{
	TArray<AActor *> Out;
	UTurnManager *TM = WoRFight::Get<UTurnManager>(this);

	switch (Subject)
	{
	case ECondSubject::Self:
		if (Owner) { Out.Add(Owner); }
		break;
	case ECondSubject::Target:
		if (Target) { Out.Add(Target); }
		break;
	case ECondSubject::SelfTeam:
		if (Owner && TM) { Out = TM->GetTeamMembers(TM->GetActorTeam(Owner)); }
		break;
	case ECondSubject::TargetTeam:
		if (Target && TM) { Out = TM->GetTeamMembers(TM->GetActorTeam(Target)); }
		break;
	}

	return Out;
}

FActiveSkillEffect *USkillEffectManager::FindEffectByID(AActor *Actor, int32 EffectID)
{
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return nullptr;
	}

	for (FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		if (Effect.EffectID == EffectID)
		{
			return &Effect;
		}
	}

	return nullptr;
}

FActiveSkillEffect *USkillEffectManager::FindEffectByIdentity(AActor *Actor, int32 EffectID, int32 SourceKey)
{
	TArray<FActiveSkillEffect> *Effects = Actor ? ActiveEffects.Find(Actor) : nullptr;
	if (!Effects)
	{
		return nullptr;
	}

	return Effects->FindByPredicate([EffectID, SourceKey](const FActiveSkillEffect &Effect)
	{
		return Effect.EffectID == EffectID && Effect.SourceKey == SourceKey;
	});
}

UCharacterDataComponent *USkillEffectManager::GetCharacterDataComponent(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	return Actor->FindComponentByClass<UCharacterDataComponent>();
}

void USkillEffectManager::ResetTurnFlags(AActor *Actor)
{
	if (!Actor || !ActiveEffects.Contains(Actor))
	{
		return;
	}

	for (FActiveSkillEffect &Effect : ActiveEffects[Actor])
	{
		Effect.ResetTurnFlags();
	}
}

bool USkillEffectManager::IsSpeedEffect(ESkillEffectType EffectType) const
{
	switch (EffectType)
	{
	case ESkillEffectType::SpeedBuff:
	case ESkillEffectType::SpeedDebuff:
	case ESkillEffectType::ActionSpeedBuff:
	case ESkillEffectType::ActionSpeedDebuff:
	case ESkillEffectType::TurnSpeedBuff:
	case ESkillEffectType::TurnSpeedDebuff:
	case ESkillEffectType::ModifyTurnSpeed:
	case ESkillEffectType::SpiritBuff:
	case ESkillEffectType::SpiritDebuff:
		return true;
	default:
		return false;
	}
}

void USkillEffectManager::NotifySpeedChanged(AActor *Actor)
{
	if (!Actor)
	{
		return;
	}

	UGameInstance *GI = GetGameInstance();
	if (!GI)
	{
		return;
	}

	UTurnManager *TurnManager = WoRFight::Get<UTurnManager>(GI);
	if (TurnManager)
	{
		TurnManager->OnActorSpeedChanged(Actor);
		UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Notified TurnManager of speed change for %s"),
			   *Actor->GetName());
	}
}

void USkillEffectManager::ApplyTriggeredSkillEffect(AActor *Source, AActor *Target, ESkillEffectType StatusType, ESpellElement Element)
{
	if (!Target || StatusType == ESkillEffectType::None)
	{
		return;
	}

	// D-012
	FActiveSkillEffect Effect;
	Effect.Element = Element;

	Effect.EffectName = SkillEffectDisplayNames::GetBreakDisplayName(StatusType, Element);

	// Q-170e
	const FBreakRow *Row = BreakTable::For(StatusType);
	UCharacterDataComponent *TargetComp = Target->FindComponentByClass<UCharacterDataComponent>();
	if (Row && Row->SizeKind == EBreakSize::OneShotShareOfMaxHP)
	{
		DealBreakShareOfMaxHP(TargetComp, Row->Size, TEXT("Reality Burst"));
		return;
	}
	if (Row)
	{
		Effect.EffectType = Row->Applied;
		Effect.ProcessTiming = Row->Timing;
		Effect.bDelayFirstExecution = Row->bDelayFirstExecution;
		switch (Row->SizeKind)
		{
		case EBreakSize::ShareOfMaxHP:
			// TODO: long-term, DOT processing reads Value as a share of MaxHP directly.
			if (TargetComp)
			{
				Effect.EffectValue = TargetComp->MaxHP * Row->Size;
				Effect.bShareOfMaxHP = true;  // Q-064
			}
			else
			{
				Effect.EffectValue = BreakTable::BREAK_DOT_FALLBACK_DAMAGE;
			}
			break;
		case EBreakSize::ShareOfMaxEP:
			if (TargetComp)
			{
				Effect.EffectValue = FMath::RoundToFloat(TargetComp->MaxEP * Row->Size);
			}
			break;
		default:
			Effect.EffectValue = Row->Size;
			break;
		}
	}
	else
	{
		switch (StatusType)
		{
		// OBSOLETE (B-268): the four cases below are unreachable.
		case ESkillEffectType::SpeedDebuff:
			Effect.EffectType = ESkillEffectType::SpeedDebuff;
			Effect.EffectValue = 50.0f;
			Effect.ProcessTiming = ESkillEffectTiming::Persistent;
			break;

		case ESkillEffectType::CritDebuff:
			Effect.EffectType = ESkillEffectType::CritChanceDebuff;
			Effect.EffectValue = CombatConstants::LIGHT_BREAK_CRIT_CHANCE_DOWN_PERCENT;
			Effect.ProcessTiming = ESkillEffectTiming::Persistent;
			break;

		case ESkillEffectType::EnergyDebuff:
			Effect.EffectType = ESkillEffectType::EnergyDrain;
			Effect.EffectValue = 100.0f;
			Effect.ProcessTiming = ESkillEffectTiming::Persistent;
			break;

		case ESkillEffectType::RandomDebuff:
		{
			TArray<ESkillEffectType> Debuffs = {
				ESkillEffectType::DamageDebuff,
				ESkillEffectType::DefenseDebuff,
				ESkillEffectType::SpeedDebuff,
				ESkillEffectType::CritChanceDebuff};
			Effect.EffectType = Debuffs[UBattleRandomSubsystem::RandRange(this, 0, Debuffs.Num() - 1)];
			Effect.EffectValue = 30.0f;
			Effect.ProcessTiming = ESkillEffectTiming::Persistent;
		}
		break;

		default:
			return;
		}
	}

	// D-030, D-090, D-051, Q-063
	Effect.StartHolderTurnSpan(CombatConstants::STATUS_CAP_TURNS);
	// Q-164b
	if (Effect.EffectType == ESkillEffectType::DamageBuff || Effect.EffectType == ESkillEffectType::DamageDebuff)
	{
		Effect.Element = ESpellElement::None;
	}
	Effect.EffectID = EffectIdentity::MakeStatusCapEffectID(static_cast<uint8>(Effect.EffectType), static_cast<uint8>(Element));
	const EEffectApplicationResult Result = ApplyEffect(Target, Effect, Source, TEXT("Status Bar Trigger"), -1);

	if (Row && Row->AlsoApplied != ESkillEffectType::None)
	{
		FActiveSkillEffect SpellSlow = Effect;
		SpellSlow.EffectType = Row->AlsoApplied;
		SpellSlow.EffectName = SkillEffectDisplayNames::GetDisplayName(Row->AlsoApplied, Element);
		SpellSlow.EffectID = EffectIdentity::MakeStatusCapEffectID(static_cast<uint8>(SpellSlow.EffectType), static_cast<uint8>(Element));
		if (ApplyEffect(Target, SpellSlow, Source, TEXT("Status Bar Trigger"), -1) == EEffectApplicationResult::Rejected)
		{
			UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Break's second effect %s refused on %s"), *SpellSlow.EffectName, *Target->GetName());
		}
	}

	// D-090
	if (Row && Row->DamageShareOfMaxHP > 0.0f)
	{
		DealBreakShareOfMaxHP(TargetComp, Row->DamageShareOfMaxHP, *Effect.EffectName);
	}

	// Q-170e, D-012
	// Never below 0.
	if (Row && TargetComp && Row->ActionsLostNow > 0)
	{
		TargetComp->LoseActions(Row->ActionsLostNow);
	}
	if (Row && TargetComp && Row->ActionsLostNextTurn > 0 && Result == EEffectApplicationResult::Applied)
	{
		TargetComp->AddWaitingActionChange(-Row->ActionsLostNextTurn, ActionPipsConstants::ACTION_CHANGE_NEXT_TURN, /*bMayPassMax=*/false);
	}

	UE_LOG(LogWoREffects, Verbose, TEXT("[SkillEffectManager] Applied triggered %s to %s for %d holder turn(s)"),
		   *Effect.EffectName, *Target->GetName(), CombatConstants::STATUS_CAP_TURNS);
}