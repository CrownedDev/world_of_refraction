
#include "Combat/Damage/DamageCalculator.h"
#include "HAL/IConsoleManager.h"
#include "Combat/Damage/DamageMath.h"
#include "GAS/WoRAttributeSets.h"
#include "GAS/WoRAttributeSyncComponent.h"
#include "Combat/Resistance/ResistanceQuery.h"
#include "Combat/CombatConstants.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Engine/GameInstance.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/Crystals/CrystalEffectTable.h"

// D-167
// OBSOLETE multiplied channels, for Crown's before / after PIE check only.
// TODO: delete with the old path after that pass.
static TAutoConsoleVariable<int32> CVarFoldAllDamage(TEXT("wor.Damage.FoldAllDamage"), 1,
	TEXT("B-384: 1 = DamageBuff, ModifyDamageDealt and Raw / SpellDamageBuff add into one All-damage percent (default); "
		 "0 = the old multiplied channels (before / after check only)."));

namespace
{
	ESpellElement GetDamageScopeElementForHit(const FDamageCalculationInput &Input)
	{
		return Input.DealtTypeOverride == EWoRDamageType::Ice ? ESpellElement::None : Input.Element;
	}
}

void UDamageCalculator::Initialize(FSubsystemCollectionBase &Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Log, TEXT("[DamageCalculator] Initialized"));
}

FDamageCalculationResult UDamageCalculator::CalculateDamage(
	AActor *Attacker,
	AActor *Defender,
	const FDamageCalculationInput &Input)
{
	if (Input.BaseDamage <= 0)
	{
		FDamageCalculationResult Result;
		Result.EffectiveElement = Input.Element;
		return Result;
	}
	return WoRDamageMath::Compute(GatherDamageMathInputs(Attacker, Defender, Input));
}

FDamageMathInputs UDamageCalculator::GatherDamageMathInputs(AActor *Attacker, AActor *Defender,
															const FDamageCalculationInput &Input) const
{
	// D-167
	const bool bFoldAllDamage = CVarFoldAllDamage.GetValueOnAnyThread() != 0;
	const ESpellElement ScopeElement = GetDamageScopeElementForHit(Input);
	FDamageMathInputs Inputs;
	Inputs.BaseDamage = Input.BaseDamage;
	Inputs.bIsSpell = Input.ActionType == EActionType::Spell;
	Inputs.Element = Input.Element;
	Inputs.DealtTypeOverride = Input.DealtTypeOverride;
	Inputs.ActionMods = Input.ActionMods;

	Inputs.AttackerStatMultiplier = GetAttackerDamageMultiplier(Attacker, Input.ActionType);
	UCharacterDataComponent *AttackerComp = Attacker ? Attacker->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	if (AttackerComp)
	{
		Inputs.bHasAttackerStats = true;
		Inputs.EquipmentTerm = Inputs.bIsSpell ? AttackerComp->GetEquipmentSpellDamageTerm() : AttackerComp->GetEquipmentRawDamageTerm();
		Inputs.StoneFactor = Inputs.bIsSpell ? AttackerComp->GetStoneSpellDamageFactor() : AttackerComp->GetStoneRawDamageFactor();
		// D-167
		// OBSOLETE unfolded path: the same scoped net the status factor applies (B-383 review), cancelled below the caps and capped at them.
		Inputs.TransientFactor = bFoldAllDamage ? 1.0f : GetScopedTransientDamageFactor(Attacker, Inputs.bIsSpell, ScopeElement);
		Inputs.EvolutionModifiedStat = Inputs.bIsSpell ? AttackerComp->GetEvolutionModifiedSpellDamage() : AttackerComp->GetEvolutionModifiedRawDamage();
		if (Attacker->FindComponentByClass<ULoadoutComponent>())
		{
			Inputs.EquipmentTermInMultiplier = Inputs.EquipmentTerm;
		}
	}

	for (const FStatScaling &Entry : Input.StatScaling)
	{
		if (Entry.Stat == ESubStat::None)
		{
			continue;
		}
		FDamageMathScalingTerm Term;
		Term.Coefficient = GetScalingTierCoefficient(Entry.Tier);
		Term.StatFraction = GetScalingFraction(Entry.Stat, GetEffectiveStatForScaling(Attacker, Entry.Stat));
		Inputs.ScalingTerms.Add(Term);
	}

	UCombatGridSubsystem *Grid = GetCombatGridSubsystem();
	if (Grid)
	{
		Inputs.GridDamageModifier = Grid->GetDamageModifier(Attacker);
	}
	Inputs.StatusEffectModifier = GetStatusEffectDamageModifier(Attacker, Defender, Input.ActionType, ScopeElement, bFoldAllDamage);
	Inputs.GuardFactor = Input.GuardFactor;
	if (const USkillEffectManager *StatusManager = Defender ? GetSkillEffectManager() : nullptr)
	{
		const bool bHitIsSpell = Input.ActionType == EActionType::Spell;
		Inputs.DamageTakenFactor = GetDamageTakenFactor(
			StatusManager->GetTotalStatModifierForHit(Defender, ESkillEffectType::ReduceDamageTaken, ScopeElement, bHitIsSpell),
			StatusManager->GetTotalStatModifierForHit(Defender, ESkillEffectType::IncreaseDamageTaken, ScopeElement, bHitIsSpell));
	}

	Inputs.bCanCrit = Input.bCanCrit;
	if (Input.bCanCrit)
	{
		Inputs.CritChance = Input.OverrideCritChance >= 0.0f ? Input.OverrideCritChance : GetCriticalChance(Attacker);
		if (USkillEffectManager *CritMgr = GetSkillEffectManager())
		{
			Inputs.bForceCrit = CritMgr->HasEffectOfType(Attacker, ESkillEffectType::GuaranteedCrit);
		}
		if (!Inputs.bForceCrit)
		{
			Inputs.CritRoll = UBattleRandomSubsystem::FRand(this);
		}
		Inputs.CritDamageMultiplier = GetCritDamageMultiplier(Attacker);
	}

	// D-086
	Inputs.IgnoreDefense = GetIgnoreDefenseFraction(Attacker, Input);
	const bool bSkipDefense = Inputs.IgnoreDefense >= 1.0f;

	// D-005, D-036, Q-145b, Q-145
	if (!Input.bIgnoreResistance)
	{
		Inputs.ElementResistance = WoRResistance::GetHitDamageResistance(Defender, Input.GetHitKind());
		// D-168
		Inputs.ResistanceScopeLine = WoRResistance::GetScopeLineResistance(Defender, Input.ActionType == EActionType::Spell);
	}

	if (!bSkipDefense && Defender)
	{
		Inputs.bApplyDefense = true;
		Inputs.DefenderDefense =
			GetDefenderDefenseForHit(Defender, ScopeElement, Input.ActionType == EActionType::Spell, &Inputs.DefenseScopeDelta);
	}
	if (Grid && Defender)
	{
		Inputs.GridDefenseModifier = Grid->GetDefenseModifier(Defender);
	}
	return Inputs;
}

FDamageCalculationResult UDamageCalculator::CalculateAttackDamage(
	AActor *Attacker,
	AActor *Target,
	USkillDataBase *Attack,
	bool bIsInfused)
{
	FDamageCalculationResult Result;

	if (!Attack)
	{
		return Result;
	}

	UCharacterData *AttackerData = GetCharacterData(Attacker);
	if (!AttackerData)
	{
		return Result;
	}

	FDamageCalculationInput Input;

	Input.BaseDamage = Attack->BaseDamage;
	Input.ActionType = EActionType::Ability;

	// TODO: B-080 — Blueprint-only (no C++ caller); still gives an infused attack the innate element, not the selected source's (D-007).
	Input.Element = bIsInfused ? AttackerData->InnateElement : ESpellElement::None;

	Input.bCanCrit = true;
	Input.bWasInfused = bIsInfused;
	Input.HitCount = Attack->HitCount;

	Result = CalculateDamage(Attacker, Target, Input);

	return Result;
}

float UDamageCalculator::GetAttackerDamageMultiplier(AActor *Attacker, EActionType ActionType) const
{
	if (!Attacker)
	{
		return 1.0f;
	}

	UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
	if (!AttackerComp || !AttackerComp->CharacterData)
	{
		return 1.0f;
	}

	if (ActionType == EActionType::Spell)
	{
		return AttackerComp->GetEvolutionModifiedSpellDamage();
	}
	else
	{
		return AttackerComp->GetEvolutionModifiedRawDamage();
	}
}

float UDamageCalculator::GetEffectiveStatForScaling(AActor *Attacker, ESubStat Stat) const
{
	if (!Attacker)
	{
		return 0.0f;
	}

	UCharacterDataComponent *Comp = Attacker->FindComponentByClass<UCharacterDataComponent>();
	if (!Comp || !Comp->CharacterData)
	{
		return 0.0f;
	}

	switch (Stat)
	{
	case ESubStat::RawDamage:        return Comp->GetEvolutionModifiedRawDamage();
	case ESubStat::SpellDamage:      return Comp->GetEvolutionModifiedSpellDamage();
	case ESubStat::ActionSpeed:      return Comp->GetEffectiveActionSpeed();
	case ESubStat::SpellSpeed:       return Comp->GetEffectiveSpellSpeed();
	case ESubStat::StatusMultiplier: return Comp->GetEffectiveStatusMultiplier();
	case ESubStat::CritDamage:       return GetCritDamageMultiplier(Attacker);
	case ESubStat::Resistance:       return Comp->GetCrystalResistanceStatCapped();
	case ESubStat::Efficiency:       return Comp->GetEffectiveEfficiencyMultiplier();
	case ESubStat::Luck:             return Comp->GetEquipmentModifiedLuck();
	case ESubStat::Defense:          return Comp->GetEvolutionModifiedFlatDefense();
	case ESubStat::TurnSpeed:        return Comp->CharacterData->CalculateTurnSpeed();
	case ESubStat::Reflex:           return Comp->CharacterData->CalculateReflexWindowBonus();
	case ESubStat::None:
	default:                         return 0.0f;
	}
}

float UDamageCalculator::GetIgnoreDefenseFraction(AActor *Attacker, const FDamageCalculationInput &Input) const
{
	float Percent = Input.bIgnoreDefense ? CombatConstants::STAT_PERCENT_DIVISOR : Input.IgnoreDefensePercent;
	if (const USkillEffectManager *EffectMgr = Attacker ? GetSkillEffectManager() : nullptr)
	{
		for (const FActiveSkillEffect &Effect : EffectMgr->GetEffectsByType(Attacker, ESkillEffectType::IgnoreDefense))
		{
			// D-086
			Percent += Effect.EffectValue > CombatConstants::IGNORE_DEFENSE_FLAG_VALUE ? Effect.GetStackedValue()
																					   : CombatConstants::STAT_PERCENT_DIVISOR;
		}
	}
	return FMath::Clamp(Percent / CombatConstants::STAT_PERCENT_DIVISOR, 0.0f, 1.0f);
}

float UDamageCalculator::GetDefenderFlatDefense(AActor *Defender) const
{
	if (!Defender)
	{
		return 0.0f;
	}

	UCharacterDataComponent *DefenderComp = Defender->FindComponentByClass<UCharacterDataComponent>();
	if (!DefenderComp || !DefenderComp->CharacterData)
	{
		return 0.0f;
	}

	float OnGAS = 0.0f;
	if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Defender, UWoRAttributeSet_Stats::GetDefenseAttribute(), OnGAS))
	{
		return OnGAS;
	}
	FWoRStatLayers Layers;
	DefenderComp->GetStatLayers(ESubStat::Defense, Layers);
	return Layers.Compose();
}

float UDamageCalculator::GetScopedTransientDamageFactor(AActor *Attacker, bool bIsSpell, ESpellElement HitElement) const
{
	const USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (!Attacker || !StatusManager)
	{
		return 1.0f;
	}
	const ESkillEffectType Buff = bIsSpell ? ESkillEffectType::SpellDamageBuff : ESkillEffectType::RawDamageBuff;
	const ESkillEffectType Debuff = bIsSpell ? ESkillEffectType::SpellDamageDebuff : ESkillEffectType::RawDamageDebuff;
	return 1.0f + (StatusManager->GetTotalStatModifierForHit(Attacker, Buff, HitElement, bIsSpell) -
				   StatusManager->GetTotalStatModifierForHit(Attacker, Debuff, HitElement, bIsSpell)) /
					  CombatConstants::STAT_PERCENT_DIVISOR;
}

bool UDamageCalculator::GetDefenseLayersForHit(AActor *Defender, ESpellElement HitElement, bool bHitIsSpell, float &OutAll,
												 float &OutForHit) const
{
	UCharacterDataComponent *DefenderComp = Defender ? Defender->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	const USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (!DefenderComp || !DefenderComp->CharacterData || !StatusManager)
	{
		return false;
	}
	// D-166
	FWoRStatLayers Layers;
	DefenderComp->GetStatLayers(ESubStat::Defense, Layers);
	OutAll = Layers.Compose();
	const float Net = StatusManager->GetTotalStatModifierForHit(Defender, ESkillEffectType::DefenseBuff, HitElement, bHitIsSpell) -
					  StatusManager->GetTotalStatModifierForHit(Defender, ESkillEffectType::DefenseDebuff, HitElement, bHitIsSpell);
	Layers.TransientFactor = FMath::Max(0.0f, 1.0f + Net / CombatConstants::STAT_PERCENT_DIVISOR);
	OutForHit = Layers.Compose();
	return true;
}

float UDamageCalculator::GetDefenderDefenseForHit(AActor *Defender, ESpellElement HitElement, bool bHitIsSpell, float *OutScopeDelta) const
{
	if (OutScopeDelta)
	{
		*OutScopeDelta = 0.0f;
	}
	float All = 0.0f;
	float ForHit = 0.0f;
	if (!GetDefenseLayersForHit(Defender, HitElement, bHitIsSpell, All, ForHit))
	{
		return GetDefenderFlatDefense(Defender);
	}
	const float ScopeDelta = ForHit - All;
	if (OutScopeDelta)
	{
		*OutScopeDelta = ScopeDelta;
	}
	float OnGAS = 0.0f;
	if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Defender, UWoRAttributeSet_Stats::GetDefenseAttribute(), OnGAS))
	{
		return FMath::Clamp(OnGAS + ScopeDelta, 0.0f, CombatConstants::DEFENSE_REDUCTION_CEILING);
	}
	return ForHit;
}

float UDamageCalculator::GetCritChanceTransientFactor(AActor *Attacker) const
{
	const USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (!StatusManager || !Attacker)
	{
		return 1.0f;
	}
	const float CritBuff = StatusManager->GetTotalStatModifier(Attacker, ESkillEffectType::CritChanceBuff);
	const float CritDebuff = StatusManager->GetTotalStatModifier(Attacker, ESkillEffectType::CritChanceDebuff);
	const float ModifyCrit = StatusManager->GetTotalStatModifier(Attacker, ESkillEffectType::ModifyCritChance);
	return (1.0f + CritBuff / CombatConstants::STAT_PERCENT_DIVISOR) * (1.0f - CritDebuff / CombatConstants::STAT_PERCENT_DIVISOR) *
		   (1.0f + ModifyCrit / CombatConstants::STAT_PERCENT_DIVISOR);
}

float UDamageCalculator::GetCriticalChance(AActor *Attacker) const
{
	if (!Attacker)
	{
		return DamageConstants::BASE_CRIT_CHANCE;
	}

	UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
	if (!AttackerComp || !AttackerComp->CharacterData)
	{
		return DamageConstants::BASE_CRIT_CHANCE;
	}

	float OnGAS = 0.0f;
	if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Attacker, UWoRAttributeSet_Stats::GetCritChanceAttribute(), OnGAS))
	{
		return OnGAS;
	}

	float BaseCrit = AttackerComp->GetEvolutionModifiedCritChance();

	BaseCrit *= GetCritChanceTransientFactor(Attacker);

	return FMath::Clamp(BaseCrit, 0.0f, 1.0f);
}

bool UDamageCalculator::RollCriticalHit(AActor *Attacker, float OverrideChance) const
{
	float Chance = OverrideChance >= 0.0f ? OverrideChance : GetCriticalChance(Attacker);
	return UBattleRandomSubsystem::FRand(this) < Chance;
}

void UDamageCalculator::DebugPrintCalculation(const FDamageCalculationResult &Result) const
{
	UE_LOG(LogTemp, Display, TEXT("=== DAMAGE CALCULATION ==="));
	UE_LOG(LogTemp, Display, TEXT("Damage Before Defense: %d"), Result.DamageBeforeDefense);
	UE_LOG(LogTemp, Display, TEXT("Attacker Multiplier: %.2fx"), Result.AttackerDamageMultiplier);
	UE_LOG(LogTemp, Display, TEXT("Element Multiplier: %.2fx"), Result.ElementMultiplier);
	UE_LOG(LogTemp, Display, TEXT("Critical: %s (%.2fx)"), Result.bWasCritical ? TEXT("YES") : TEXT("NO"), Result.CritMultiplier);
	UE_LOG(LogTemp, Display, TEXT("Defense Reduction: %.2f (blocked %d)"), Result.DefenderFlatDefense, Result.DamageBlockedByDefense);
	UE_LOG(LogTemp, Display, TEXT("FINAL DAMAGE: %d"), Result.FinalDamage);
	UE_LOG(LogTemp, Display, TEXT("Status Buildup: %d"), Result.StatusBuildup);
	UE_LOG(LogTemp, Display, TEXT("=========================="));
}

UCharacterData *UDamageCalculator::GetCharacterData(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	UCharacterDataComponent *Comp = Actor->FindComponentByClass<UCharacterDataComponent>();
	return Comp ? Comp->CharacterData : nullptr;
}

USkillEffectManager *UDamageCalculator::GetSkillEffectManager() const
{
	return WoRFight::Get<USkillEffectManager>(this);
}

UBrokenDarknessManager *UDamageCalculator::GetBrokenDarknessManager(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}
	return Actor->FindComponentByClass<UBrokenDarknessManager>();
}

float UDamageCalculator::GetCritDamageMultiplier(AActor *Attacker) const
{
	// D-034
	if (!Attacker)
	{
		return CombatConstants::CRIT_DMG_BASE;
	}

	const UCharacterDataComponent *AttackerComp = Attacker->FindComponentByClass<UCharacterDataComponent>();
	if (!AttackerComp)
	{
		return CombatConstants::CRIT_DMG_BASE;
	}
	float OnGAS = 0.0f;
	if (UWoRAttributeSyncComponent::ReadComposedOnGAS(Attacker, UWoRAttributeSet_Stats::GetCritDamageAttribute(), OnGAS))
	{
		return OnGAS;
	}
	FWoRStatLayers Layers;
	AttackerComp->GetStatLayers(ESubStat::CritDamage, Layers);
	return Layers.Compose();
}

float UDamageCalculator::GetAllDamagePercent(AActor *Attacker, EActionType ActionType, ESpellElement HitElement) const
{
	const USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (!Attacker || !StatusManager)
	{
		return 0.0f;
	}
	const bool bHitIsSpell = ActionType == EActionType::Spell;
	auto ForHit = [StatusManager, Attacker, HitElement, bHitIsSpell](ESkillEffectType Type)
	{
		return StatusManager->GetTotalStatModifierForHit(Attacker, Type, HitElement, bHitIsSpell);
	};
	const float Generic = ForHit(ESkillEffectType::DamageBuff) - ForHit(ESkillEffectType::DamageDebuff);
	const float Dealt = ForHit(ESkillEffectType::ModifyDamageDealt);
	const float Axis = bHitIsSpell ? ForHit(ESkillEffectType::SpellDamageBuff) - ForHit(ESkillEffectType::SpellDamageDebuff)
								   : ForHit(ESkillEffectType::RawDamageBuff) - ForHit(ESkillEffectType::RawDamageDebuff);
	return Generic + Dealt + Axis;
}

float UDamageCalculator::GetStatusEffectDamageModifier(AActor *Attacker, AActor *Defender, EActionType ActionType, ESpellElement HitElement,
														bool bFoldAllDamage) const
{
	float Modifier = 1.0f;

	USkillEffectManager *StatusManager = GetSkillEffectManager();
	if (!StatusManager)
	{
		return Modifier;
	}
	// D-166
	const bool bHitIsSpell = ActionType == EActionType::Spell;
	auto ForHit = [StatusManager, HitElement, bHitIsSpell](AActor *Actor, ESkillEffectType Type)
	{
		return StatusManager->GetTotalStatModifierForHit(Actor, Type, HitElement, bHitIsSpell);
	};

	if (Attacker)
	{
		if (bFoldAllDamage)
		{
			// D-167
			Modifier *= FMath::Max(0.0f, 1.0f + GetAllDamagePercent(Attacker, ActionType, HitElement) / CombatConstants::STAT_PERCENT_DIVISOR);
		}
		else
		{
			// D-166
			// OBSOLETE (B-384, D-167): the four channels multiplied each other.
			float DamageBuff = ForHit(Attacker, ESkillEffectType::DamageBuff);
			float DamageDebuff = ForHit(Attacker, ESkillEffectType::DamageDebuff);
			Modifier *= (1.0f + (DamageBuff - DamageDebuff) / CombatConstants::STAT_PERCENT_DIVISOR);

			float ModifyDealt = ForHit(Attacker, ESkillEffectType::ModifyDamageDealt);
			Modifier *= (1.0f + ModifyDealt / CombatConstants::STAT_PERCENT_DIVISOR);

			if (ActionType != EActionType::Spell)
			{
				Modifier *= GetScopedTransientDamageFactor(Attacker, false, HitElement);
			}

			if (ActionType == EActionType::Spell)
			{
				Modifier *= GetScopedTransientDamageFactor(Attacker, true, HitElement);
			}
		}
	}

	if (Defender)
	{
		const float Reduction = ForHit(Defender, ESkillEffectType::ReduceDamageTaken);
		const float Increase = ForHit(Defender, ESkillEffectType::IncreaseDamageTaken);
		Modifier *= GetDamageTakenFactor(Reduction, Increase);
	}

	return FMath::Max(0.0f, Modifier);
}

float UDamageCalculator::GetDamageTakenFactor(float ReduceDamageTakenPercent, float IncreaseDamageTakenPercent)
{
	// ED-17
	const float Reduction = FMath::Min(ReduceDamageTakenPercent, CombatConstants::DAMAGE_TAKEN_DOWN_CAP_PERCENT);
	return (1.0f - Reduction / CombatConstants::STAT_PERCENT_DIVISOR) * (1.0f + IncreaseDamageTakenPercent / CombatConstants::STAT_PERCENT_DIVISOR);
}

UCombatGridSubsystem *UDamageCalculator::GetCombatGridSubsystem() const
{
	return WoRFight::Get<UCombatGridSubsystem>(this);
}