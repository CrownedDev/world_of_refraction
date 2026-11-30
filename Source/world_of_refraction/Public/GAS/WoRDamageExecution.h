// Q-145b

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
