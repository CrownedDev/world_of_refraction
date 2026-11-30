
#include "Combat/Actions/ActionExecutor.h"
#include "ActionExecutorInternal.h"
#include "MotionWarpingComponent.h"
#include "WoRLog.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "AI/AIDecisionManager.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/ESpellSource.h"
#include "Combat/CombatConstants.h"
#include "Infusion/InfusionConstants.h"
#include "Inventory/ItemExecutor.h"
#include "Equipment/Crystals/CrystalManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/GuardRules.h"
#include "Combat/Defense/LuckDodge.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Infusion/HybridSpellColors.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Equipment/Rings/RingData.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Combat/Damage/TierGapConstants.h"
#include "Combat/Damage/TierPowerConstants.h"
#include "Debug/Combat/TierGapDamageDebug.h"

#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Combat/CombatAnimInstance.h"
#include "Combat/CombatNotify.h"
#include "Animation/AnimMontage.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Combat/TurnManager.h"
#include "Combat/Mechanics/RealityBoost.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "GameFramework/Character.h"
#include "Combat/CombatControl.h"
#include "Combat/Tuning/CombatTuningData.h"
#include "GAS/WoRActionCosts.h"

int32 UActionExecutor::CalculateActionEnergyCost(AActor *Actor, const FAction &Action) const
{
	// D-174
	const TArray<EInfusionSourceOption> Stack = GetSameElementInfusionSources(Actor, Action);
	if (Action.ActionType == EActionType::Spell && Stack.Num() > 0)
	{
		int32 SpellCost = 0;
		for (const EInfusionSourceOption Source : Stack)
		{
			SpellCost += CalculateSpellSourceEnergyCost(Actor, Action, Source);
		}
		return SpellCost;
	}
	int32 Cost = CalculateSourceEnergyCost(Actor, Action);
	for (int32 Index = 1; Index < Stack.Num(); ++Index)
	{
		Cost += CalculateStackedSourceEnergyCost(Actor, Action, Stack[Index]);
	}
	return Cost;
}

int32 UActionExecutor::CalculateSpellSourceEnergyCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source) const
{
	FAction AsSource = Action;
	AsSource.SelectedSource = Source;
	switch (Source)
	{
	case EInfusionSourceOption::Innate:
		AsSource.SpellSource = ESpellSource::Innate;
		break;
	case EInfusionSourceOption::Evolution:
		AsSource.SpellSource = ESpellSource::Evolution;
		break;
	case EInfusionSourceOption::ActiveRing:
	case EInfusionSourceOption::PrimaryRing:
		AsSource.SpellSource = ESpellSource::RingCrystal;
		break;
	case EInfusionSourceOption::WeaponCrystal:
		AsSource.SpellSource = ESpellSource::WeaponCrystal;
		break;
	default:
		break;
	}
	return CalculateSourceEnergyCost(Actor, AsSource);
}

int32 UActionExecutor::CalculateStackedSourceEnergyCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source) const
{
	if (Source != EInfusionSourceOption::Innate && Source != EInfusionSourceOption::Evolution)
	{
		return 0;
	}
	FAction AsSource = Action;
	AsSource.SelectedSource = Source;
	return CalculateSourceEnergyCost(Actor, AsSource);
}

int32 UActionExecutor::CalculateSourceEnergyCost(AActor *Actor, const FAction &Action) const
{
	if (Action.bIsDeferredFire)
	{
		return 0;
	}

	UCharacterData *CharData = GetCharacterData(Actor);

	switch (Action.ActionType)
	{
	case EActionType::Spell:
		if (Action.SpellData)
		{
			if (Action.SpellSource == ESpellSource::RingCrystal ||
				Action.SpellSource == ESpellSource::WeaponCrystal)
			{
				return 0;
			}

			if (Action.SpellSource == ESpellSource::Evolution)
			{
				UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);
				if (CharComp && CharComp->IsBrokenDarkness())
				{
					const bool bInnateDarknessInfusion =
						Action.SpellInfusionLevel >= 1 &&
						Action.SelectedSource == EInfusionSourceOption::Innate;
					if (!bInnateDarknessInfusion)
					{
						return 0;
					}
				}
			}

			int32 BaseCost = Action.SpellData->CalculateEnergyCost(CharData);
			// D-126
			const UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
			const float CostMultiplier = ComputeInfusionCostMultiplier(Action.SpellInfusionLevel, /*bIsSpell*/ true, Comp);
			const float EfficiencyMult = GetEffectiveEnergyCostEfficiencyMultiplier(Actor);
			const float PowerMult = TierPowerScaling::GetTierPowerMultiplier(UInventoryComponent::ResolveSpellTier(Actor, Action.SpellData));
			// D-271
			const float IceMult = GetIceInfusionCostMultiplier(Action, GetActionHitElement(Actor, Action));
			return FMath::RoundToInt(BaseCost * CostMultiplier * IceMult * EfficiencyMult * PowerMult * GetTierGapCostMultiplier(Actor, Action));
		}
		break;

	case EActionType::Ability:
		// D-126
		if (USkillDataBase *Skill = ResolveActionSkill(Action))
		{
			const bool bCrystalSource =
				Action.SelectedSource == EInfusionSourceOption::ActiveRing ||
				Action.SelectedSource == EInfusionSourceOption::PrimaryRing ||
				Action.SelectedSource == EInfusionSourceOption::WeaponCrystal;
			if (bCrystalSource)
			{
				return 0;
			}

			const bool bIsInfused = (Action.SelectedSource != EInfusionSourceOption::None);
			int32 BaseCost = Skill->CalculateEnergyCost(CharData, bIsInfused);
			const UCharacterDataComponent *Comp = GetCharacterDataComponent(Actor);
			const float CostMultiplier = ComputeInfusionCostMultiplier(Action.AbilityInfusionLevel, /*bIsSpell*/ false, Comp);
			const float EfficiencyMult = GetEffectiveEnergyCostEfficiencyMultiplier(Actor);
			const float PowerMult = TierPowerScaling::GetTierPowerMultiplier(UInventoryComponent::ResolveAbilityTier(Actor, Skill));
			const float IceMult = GetIceInfusionCostMultiplier(Action, GetActionHitElement(Actor, Action));  // D-271
			return FMath::RoundToInt(BaseCost * CostMultiplier * IceMult * EfficiencyMult * PowerMult * GetTierGapCostMultiplier(Actor, Action));
		}
		break;

	case EActionType::Item:
		return 0;

	case EActionType::Defend:
		return 0;

	default:
		break;
	}

	return 0;
}

static float ChargeBand(int32 Level, float L1Value, float L2Value)
{
	return (Level == 1) ? L1Value : L2Value;
}

float UActionExecutor::GetChargeDamageMultiplier(int32 Level, EInfusionMode Mode, bool bIsSpell, const UCharacterDataComponent *Comp) const
{
	if (Level <= 0 || !Comp)
	{
		return 1.0f;
	}

	const UCombatTuningData &Tuning = WoRTuning::Get();
	float Base;
	switch (Mode)
	{
	case EInfusionMode::Physical:
		Base = ChargeBand(Level, Tuning.ChargeFocusL1, Tuning.ChargeFocusL2);
		break;
	case EInfusionMode::Status:
		Base = ChargeBand(Level, Tuning.ChargeOffFocusL1, Tuning.ChargeOffFocusL2);
		break;
	case EInfusionMode::Balanced:
	default:
		Base = ChargeBand(Level, Tuning.ChargeBalancedL1, Tuning.ChargeBalancedL2);
		break;
	}

	const float Stat = bIsSpell ? Comp->GetEffectiveStats().SpellDamage
								 : Comp->GetEffectiveRawDamage();
	return Base * (1.0f + StatFraction(Stat));
}

float UActionExecutor::GetChargeStatusMultiplier(int32 Level, EInfusionMode Mode, const UCharacterDataComponent *Comp) const
{
	if (Level <= 0 || !Comp)
	{
		return 1.0f;
	}

	const UCombatTuningData &Tuning = WoRTuning::Get();
	float Base;
	switch (Mode)
	{
	case EInfusionMode::Physical:
		Base = ChargeBand(Level, Tuning.ChargeOffFocusL1, Tuning.ChargeOffFocusL2);
		break;
	case EInfusionMode::Status:
		Base = ChargeBand(Level, Tuning.ChargeFocusL1, Tuning.ChargeFocusL2);
		break;
	case EInfusionMode::Balanced:
	default:
		Base = ChargeBand(Level, Tuning.ChargeBalancedL1, Tuning.ChargeBalancedL2);
		break;
	}

	return Base * (1.0f + StatFraction(Comp->GetEffectiveStatusMultiplier()));
}

EInfusionMode UActionExecutor::ResolveInfusionMode(EInfusionSourceOption Source, AActor *Actor) const
{
	return ResolveInfusionSource(Actor, Source).Mode;
}

// OBSOLETE (B-334, D-126; delete in the D-124 sweep): the x1.5 / x2.0 ability charge tax; no caller since ComputeInfusionCostMultiplier reads InfusionConstants::ChargeLevelCostMultiplier.
float UActionExecutor::GetAbilityChargeCostMultiplier(int32 Level) const
{
	switch (Level)
	{
	case 1:
		return InfusionConstants::L1_ENERGY_MULT;  // D-035
	case 2:
		return InfusionConstants::L2_ENERGY_MULT;
	default:
		return 1.0f;
	}
}

float UActionExecutor::ComputeInfusionCostMultiplier(int32 Level, bool bIsSpell, const UCharacterDataComponent *Comp) const
{
	// D-126, Q-334
	return InfusionConstants::ChargeLevelCostMultiplier(Level);
}

void UActionExecutor::ApplyCommitCosts(AActor *Actor, const FAction &Action)
{
	if (!Actor)
	{
		return;
	}

	if (Action.bIsDeferredFire)
	{
		return;
	}

	int32 Level = 0;
	if (Action.ActionType == EActionType::Spell)
	{
		Level = Action.SpellInfusionLevel;
	}
	else if (Action.ActionType == EActionType::Ability)
	{
		Level = Action.AbilityInfusionLevel;
	}

	if (Level <= 0)
	{
		return;
	}

	const int32 PreEffInfusedEP = ComputePreEffInfusedEP(Actor, Action, Level);

	// D-174
	const TArray<EInfusionSourceOption> Stack = ResolveSameElementInfusionSources(Actor, Action);
	if (CurrentExecutionContext.IsSet())
	{
		CurrentExecutionContext->InfusionStack = Stack;
		CurrentExecutionContext->bInfusionStackResolved = true;
	}
	int32 PendingHP = ApplySourceCommitCost(Actor, Action, Action.SelectedSource, Level, PreEffInfusedEP);
	for (int32 Index = 1; Index < Stack.Num(); ++Index)
	{
		PendingHP += ApplySourceCommitCost(Actor, Action, Stack[Index], Level, PreEffInfusedEP);
	}
	if (CurrentExecutionContext.IsSet() && PendingHP > 0)
	{
		CurrentExecutionContext->PendingInfusionHPCost = PendingHP;
	}
}

int32 UActionExecutor::ComputePreEffInfusedEP(AActor *Actor, const FAction &Action, int32 Level) const
{
	// D-126
	const bool bIsSpellAction = (Action.ActionType == EActionType::Spell);
	UCharacterData *CommitCharData = GetCharacterData(Actor);
	const UCharacterDataComponent *CommitComp = GetCharacterDataComponent(Actor);
	int32 BaseCost = 0;
	float PowerMult = 1.0f;
	if (bIsSpellAction)
	{
		if (Action.SpellData)
		{
			BaseCost = Action.SpellData->CalculateEnergyCost(CommitCharData);
			PowerMult = TierPowerScaling::GetTierPowerMultiplier(UInventoryComponent::ResolveSpellTier(Actor, Action.SpellData));
		}
	}
	else if (USkillDataBase *Skill = ResolveActionSkill(Action))
	{
		const bool bIsInfused = (Action.SelectedSource != EInfusionSourceOption::None);
		BaseCost = Skill->CalculateEnergyCost(CommitCharData, bIsInfused);
		PowerMult = TierPowerScaling::GetTierPowerMultiplier(UInventoryComponent::ResolveAbilityTier(Actor, Skill));
	}
	// D-271
	const float IceMult = GetIceInfusionCostMultiplier(Action, GetActionHitElement(Actor, Action));
	return FMath::RoundToInt(BaseCost * ComputeInfusionCostMultiplier(Level, bIsSpellAction, CommitComp) * IceMult * PowerMult *
							 GetTierGapCostMultiplier(Actor, Action));
}

int32 UActionExecutor::ComputeSourceHPCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source, int32 Level,
										   int32 PreEffInfusedEP) const
{
	// D-126
	if (!InfusionConstants::LevelPaysHP(Level))
	{
		return 0;
	}
	const bool bIsSpellAction = (Action.ActionType == EActionType::Spell);
	bool bPaysHP = false;
	switch (Source)
	{
	case EInfusionSourceOption::Raw:
		bPaysHP = true;
		break;
	case EInfusionSourceOption::Innate:
		bPaysHP = bIsSpellAction;
		break;
	case EInfusionSourceOption::Evolution:
	{
		const ULoadoutComponent *LC = GetLoadoutComponent(Actor);
		bPaysHP = LC && LC->GetCharacterSlotEvolution().Item != nullptr;
		break;
	}
	default:
		break;
	}
	return bPaysHP ? UInfusionCostHelper::CalculateHPCost(Actor, PreEffInfusedEP) : 0;
}

FInfusionCostPreview UActionExecutor::PreviewActionCost(AActor *Actor, const FAction &Action) const
{
	FInfusionCostPreview Preview;
	if (!Actor)
	{
		return Preview;
	}
	Preview.EP = CalculateActionEnergyCost(Actor, Action);
	const int32 Level = Action.GetChargeLevel();
	if (Level <= 0 || Action.bIsDeferredFire)
	{
		return Preview;
	}
	const int32 PreEffInfusedEP = ComputePreEffInfusedEP(Actor, Action, Level);
	const TArray<EInfusionSourceOption> Stack = GetSameElementInfusionSources(Actor, Action);
	Preview.HP = ComputeSourceHPCost(Actor, Action, Action.SelectedSource, Level, PreEffInfusedEP);
	for (int32 Index = 1; Index < Stack.Num(); ++Index)
	{
		Preview.HP += ComputeSourceHPCost(Actor, Action, Stack[Index], Level, PreEffInfusedEP);
	}
	const UCharacterDataComponent *CharComp = GetCharacterDataComponent(Actor);
	Preview.bWouldKill = CharComp && Preview.HP > 0 && Preview.HP >= CharComp->CurrentHP;
	return Preview;
}

int32 UActionExecutor::ApplySourceCommitCost(AActor *Actor, const FAction &Action, EInfusionSourceOption Source, int32 Level,
											 int32 PreEffInfusedEP)
{
	const bool bIsSpellAction = (Action.ActionType == EActionType::Spell);
	int32 HPCost = 0;

	switch (Source)
	{
	case EInfusionSourceOption::None:
		UE_LOG(LogTemp, Verbose,
			   TEXT("[ActionExecutor] %s: SelectedSource=None but InfusionLevel=%d — no cost applied"),
			   *Actor->GetName(), Level);
		break;

	case EInfusionSourceOption::Raw:
	case EInfusionSourceOption::Innate:
		// D-126
		HPCost = ComputeSourceHPCost(Actor, Action, Source, Level, PreEffInfusedEP);
		break;

	case EInfusionSourceOption::ActiveRing:
	case EInfusionSourceOption::PrimaryRing:
	{
		const bool bActiveRing = Source == EInfusionSourceOption::ActiveRing;
		ULoadoutComponent *RingLoadout = GetLoadoutComponent(Actor);
		URingData *Ring = RingLoadout ? (bActiveRing ? RingLoadout->GetActiveRing() : RingLoadout->GetPrimaryRing()) : nullptr;
		if (!Ring)
		{
			if (RingLoadout)
			{
				UE_LOG(LogTemp, Warning, TEXT("[ActionExecutor] %s: %s infusion but no %s ring resolved"), *Actor->GetName(),
					   bActiveRing ? TEXT("ActiveRing") : TEXT("PrimaryRing"), bActiveRing ? TEXT("active") : TEXT("primary"));
			}
			break;
		}
		ApplyCrystalWearOn(Actor, Ring, Action, Level);
		break;
	}

	case EInfusionSourceOption::WeaponCrystal:
	{
		// Q-245
		ULoadoutComponent *WeaponLoadout = GetLoadoutComponent(Actor);
		if (!WeaponLoadout)
		{
			UE_LOG(LogTemp, Warning,
				   TEXT("[ActionExecutor] %s: WeaponCrystal infusion but no LoadoutComponent"),
				   *Actor->GetName());
			break;
		}

		UWeaponData *Weapon = WeaponLoadout->GetActiveWeapon();
		if (!Weapon)
		{
			UE_LOG(LogTemp, Warning,
				   TEXT("[ActionExecutor] %s: WeaponCrystal infusion but no active weapon"),
				   *Actor->GetName());
			break;
		}

		ULoadoutComponent *LC = GetLoadoutComponent(Actor);
		FRuntimeAttachedItem *Attachment = LC ? LC->FindAttachedItemByHolder(Weapon) : nullptr;
		if (!Attachment || Attachment->IsEmpty())
		{
			break;
		}

		UCrystalManager *CrystalMgr = GetGameInstance()
										  ? GetGameInstance()->GetSubsystem<UCrystalManager>()
										  : nullptr;
		if (!CrystalMgr)
		{
			UE_LOG(LogTemp, Warning,
				   TEXT("[ActionExecutor] %s: WeaponCrystal infusion but CrystalManager unavailable"),
				   *Actor->GetName());
			break;
		}

		const bool bIsSpell = (Action.ActionType == EActionType::Spell);
		// Q-245
		const EItemTier ActionTier = ResolveActionTier(Actor, Action);
		const float IceWearMult = GetIceInfusionCostMultiplier(Action, GetActionHitElement(Actor, Action));

		if (Attachment->IsEvolution())
		{
			CrystalMgr->ProcessPostCastGearEvolutionWear(
				Actor, *Attachment, ActionTier, Level, bIsSpell, IceWearMult);
		}
		else
		{
			CrystalMgr->ProcessPostCastWear(
				Actor, Weapon, *Attachment, ActionTier, Level, bIsSpell, TOptional<EItemTier>(), IceWearMult);
		}

		break;
	}

	case EInfusionSourceOption::Evolution:
	{
		// ED-32

		ULoadoutComponent *LC = GetLoadoutComponent(Actor);
		const FEvolutionAttachment Seat = LC ? LC->GetCharacterSlotEvolution() : FEvolutionAttachment();
		if (!Seat.Item)
		{
			UE_LOG(LogTemp, Warning,
				   TEXT("[ActionExecutor] %s: Evolution infusion but no evolution in the character seat"),
				   *Actor->GetName());
			break;
		}

		const ESpellElement EvolutionElement = Seat.Item->GetAssociatedElement();

		HPCost = ComputeSourceHPCost(Actor, Action, Source, Level, PreEffInfusedEP);

		const float SelfStatusAmount = (Level == 1)
										   ? InfusionConstants::EVOLUTION_L1_SELF_STATUS_BUILD
										   : InfusionConstants::EVOLUTION_L2_SELF_STATUS_BUILD;
		UE_LOG(LogTemp, Log,
			   TEXT("[ActionExecutor] %s Evolution L%d backlash: HP cost from L2 only. Would apply %.0f %s self-status build (pending mapping system)"),
			   *Actor->GetName(), Level, SelfStatusAmount,
			   *UEnum::GetValueAsString(EvolutionElement));

		// Q-245
		if (!bIsSpellAction)
		{
			// Q-245
			const EItemTier ActionTier = ResolveActionTier(Actor, Action);

			if (UCrystalManager *CrystalMgr = GetGameInstance()
												  ? GetGameInstance()->GetSubsystem<UCrystalManager>()
												  : nullptr)
			{
				CrystalMgr->ProcessPostCastEvolutionWear(
					Actor, LC, ActionTier, Level, /*bIsSpell=*/false,
					GetIceInfusionCostMultiplier(Action, GetActionHitElement(Actor, Action)));
			}
		}

		break;
	}

	default:
		UE_LOG(LogTemp, Warning,
			   TEXT("[ActionExecutor] %s: Unknown infusion source %d at L%d"),
			   *Actor->GetName(), static_cast<int32>(Source), Level);
		break;
	}
	return HPCost;
}

void UActionExecutor::ApplyPendingInfusionHPCost(AActor *Actor)
{
	if (!Actor || !CurrentExecutionContext.IsSet())
	{
		return;
	}

	const int32 Cost = CurrentExecutionContext->PendingInfusionHPCost;
	if (Cost <= 0)
	{
		return;
	}

	UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
	if (!CharComp)
	{
		UE_LOG(LogTemp, Warning,
			   TEXT("[ActionExecutor] %s: deferred infusion HP cost %d but no CharacterDataComponent — cost lost"),
			   *Actor->GetName(), Cost);
		return;
	}

	const int32 Before = CharComp->CurrentHP;

	if (!WoRCosts::TryPayBacklash(Actor, Cost))
	{
		CharComp->ServerTakeDamage(Cost);
	}

	UE_LOG(LogTemp, Log,
		   TEXT("[ActionExecutor] %s paid %d HP for infusion at finalize (HP: %d -> %d)%s"),
		   *Actor->GetName(), Cost, Before, CharComp->CurrentHP,
		   CharComp->bIsAlive ? TEXT("") : TEXT(" — LETHAL"));
}

void UActionExecutor::ApplyCrystalWearOn(AActor *Actor, URingData *Ring, const FAction &Action, int32 Level)
{
	ULoadoutComponent *LC = GetLoadoutComponent(Actor);
	FRuntimeAttachedItem *Attachment = LC ? LC->FindAttachedItemByHolder(Ring) : nullptr;
	UCrystalManager *CrystalMgr = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCrystalManager>() : nullptr;
	if (!Attachment || Attachment->IsEmpty() || !CrystalMgr)
	{
		return;
	}
	// Q-245, D-224, Q-519
	CrystalMgr->ProcessPostCastWear(Actor, Ring, *Attachment, ResolveActionTier(Actor, Action), Level,
									Action.ActionType == EActionType::Spell, LC->GetBuiltTierOfSocket(Attachment),
									GetIceInfusionCostMultiplier(Action, GetActionHitElement(Actor, Action)));
}
