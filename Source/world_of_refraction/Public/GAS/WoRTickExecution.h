// Q-042n, Q-042y

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "GameplayEffectExecutionCalculation.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Effects/TickMath.h"
#include "WoRTickExecution.generated.h"

class AActor;
class UAbilitySystemComponent;
struct FActiveSkillEffect;

struct FWoRTickRequest
{
	// Q-042n
	FTickMathInputs Inputs;
	ESpellElement Element = ESpellElement::None;
	ESkillEffectType PayoutType = ESkillEffectType::DOT;

	bool IsHeal() const
	{
		return PayoutType == ESkillEffectType::HealthRestore || PayoutType == ESkillEffectType::RestoreHPPercent;
	}
};

struct FWoRTickPools
{
	int32 MaxHP = 0;
	int32 MaxEP = 0;
};

struct FWoRTickPayout
{
	FGameplayAttribute Attribute;
	float Change = 0.0f;
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRTickExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters &ExecutionParams,
										FGameplayEffectCustomExecutionOutput &OutExecutionOutput) const override;

	static bool IsPaidByTick(ESkillEffectType Type);

	static FTickMathInputs ReadAttributes(const FWoRTickRequest &Request, const UAbilitySystemComponent *Holder);

	static FWoRTickPools ReadPools(const UAbilitySystemComponent *Holder);

	static FWoRTickRequest MakeRequest(const FActiveSkillEffect &Effect, AActor *Holder);

	static float GetHealthChange(const FWoRTickRequest &Request, const FTickMathInputs &Inputs);

	static FWoRTickPayout GetPayout(const FWoRTickRequest &Request, const FTickMathInputs &Inputs, const FWoRTickPools &Pools);

	static FString GetRequestString(const FWoRTickRequest &Request);
};
