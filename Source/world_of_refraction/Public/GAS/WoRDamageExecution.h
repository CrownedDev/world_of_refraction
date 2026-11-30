// WoRDamageExecution.h
// GAS stage 3 (B-042e, StatMathsRedesign.md §4 step 5): the damage execution wraps B-219's core
// (WoRDamageMath::Compute). The inputs that are attributes come from the ability system components:
// the attacker's CritChance (unless the action overrides it) and CritDamage, the defender's Defense
// and its resistance to the hit's kind (Resist_<type>; Ice also resists Water, an Ice hit reads Resist_Ice alone,
// Q-145b, B-273b). The rest
// (base damage, action mods, scaling, grid, status, the crit roll and flags) travel in the effect
// context as an FWoRDamageRequest, gathered by UDamageCalculator as today. The output is Health -=
// the final damage. Nothing in play applies it yet: UDamageCalculator stays the damage path until
// the getters read attributes (B-042h); the spec proves both give the same number.
// Debug: GetRequestString; WoRDamageMath::GetInputsString.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "Combat/Damage/DamageMath.h"
#include "GAS/WoRGameplayEffects.h"
#include "WoRDamageExecution.generated.h"

class AActor;
class UAbilitySystemComponent;

struct FWoRDamageRequest
{
	FDamageMathInputs Inputs;
	bool bCritChanceOverridden = false;
	bool bIgnoreResistance = false;
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters &ExecutionParams,
										FGameplayEffectCustomExecutionOutput &OutExecutionOutput) const override;

	static FDamageMathInputs ReadAttributes(const FWoRDamageRequest &Request, const UAbilitySystemComponent *Source,
											const UAbilitySystemComponent *Target);

	// Q-145b, Q-145
	static bool ReadElementResistance(const UAbilitySystemComponent *Target, ESpellElement Element, float &OutResistance);

	static bool ReadHitDamageResistance(const UAbilitySystemComponent *Target, const FWoRHitKind &Hit, float &OutResistance);

	static FWoRDamageRequest MakeRequest(const UDamageCalculator &Calculator, AActor *Attacker, AActor *Defender,
										 const FDamageCalculationInput &Input);

	static FGameplayEffectSpecHandle MakeDamageSpec(UAbilitySystemComponent &Source, const FWoRDamageRequest &Request);

	static FString GetRequestString(const FWoRDamageRequest &Request);
};

/** One hit: Instant, runs UWoRDamageExecution. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Damage : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Damage();
};
