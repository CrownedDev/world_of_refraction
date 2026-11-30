
#pragma once

#include "CoreMinimal.h"
#include "Combat/Damage/DamageCalculator.h"

struct FDamageMathScalingTerm
{
	float Coefficient = 0.0f;
	float StatFraction = 0.0f;
};

struct WORLD_OF_REFRACTION_API FDamageMathInputs
{
	int32 BaseDamage = 0;
	bool bIsSpell = false;
	ESpellElement Element = ESpellElement::None;
	EWoRDamageType DealtTypeOverride = EWoRDamageType::None;
	FActionStatModifiers ActionMods;

	FWoRHitKind GetHitKind() const { return FWoRHitKind::FromPair(Element, EPhysicalDamageType::None, DealtTypeOverride); }

	float AttackerStatMultiplier = 1.0f;
	float EquipmentTermInMultiplier = 0.0f;
	TArray<FDamageMathScalingTerm> ScalingTerms;
	bool bHasAttackerStats = false;
	float EquipmentTerm = 0.0f;
	float StoneFactor = 1.0f;
	float TransientFactor = 1.0f;
	float EvolutionModifiedStat = 1.0f;
	float GridDamageModifier = 1.0f;
	float StatusEffectModifier = 1.0f;

	bool bCanCrit = true;
	float CritChance = 0.0f;
	bool bForceCrit = false;
	float CritRoll = 1.0f;
	float CritDamageMultiplier = 1.0f;

	// Q-145b, D-005, D-036, Q-145
	float ElementResistance = 0.0f;
	// D-168, Q-389
	float ResistanceScopeLine = 0.0f;
	// D-086, Q-146b
	float IgnoreDefense = 0.0f;
	bool bApplyDefense = false;
	float DefenderDefense = 0.0f;
	float DefenseScopeDelta = 0.0f;
	float GridDefenseModifier = 0.0f;
	float DamageTakenFactor = 1.0f;
	float GuardFactor = 1.0f;
};

namespace WoRDamageMath
{
	// D-036
	constexpr float ELEMENT_DAMAGE_RESIST_CAP = 0.5f;

	// Q-146b
	WORLD_OF_REFRACTION_API float GetElementMultiplier(float ElementResistance, float IgnoreDefense);

	// D-086
	WORLD_OF_REFRACTION_API float GetIgnoredDefense(float DefenderDefense, float IgnoreDefense);

	WORLD_OF_REFRACTION_API FDamageCalculationResult Compute(const FDamageMathInputs &Inputs);

	WORLD_OF_REFRACTION_API FString GetInputsString(const FDamageMathInputs &Inputs);
}
