
#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/Damage/WoRHitKind.h"
#include "GAS/WoRGameplayEffects.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Effects/BuildupMath.h"
#include "WoRBuildupExecution.generated.h"

class AActor;
class UAbilitySystemComponent;
class UStatusBuildupManager;

struct FWoRBuildupRequest
{
	FBuildupMathInputs Inputs;
	ESpellElement Element = ESpellElement::None;
	EPhysicalDamageType PhysicalType = EPhysicalDamageType::None;
	EWoRDamageType DealtTypeOverride = EWoRDamageType::None;
	bool bHasSource = false;
	bool bSkipBaseStatAmp = false;

	FWoRHitKind GetHitKind() const { return FWoRHitKind::FromPair(Element, PhysicalType, DealtTypeOverride); }
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRBuildupExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters &ExecutionParams,
										FGameplayEffectCustomExecutionOutput &OutExecutionOutput) const override;

	static FBuildupMathInputs ReadAttributes(const FWoRBuildupRequest &Request, const UAbilitySystemComponent *Source,
											 const UAbilitySystemComponent *Target);

	static FWoRBuildupRequest MakeRequest(const UStatusBuildupManager &Buildup, AActor *Source, AActor *Target, float Amount,
										  const FWoRHitKind &Hit, bool bSkipBaseStatAmp = false);

	// OBSOLETE (B-273b): the pair form; forwards as FWoRHitKind::FromPair.
	static FWoRBuildupRequest MakeRequest(const UStatusBuildupManager &Buildup, AActor *Source, AActor *Target, float Amount,
										  ESpellElement Element, EPhysicalDamageType PhysicalType, bool bSkipBaseStatAmp = false);

	static FGameplayEffectSpecHandle MakeBuildupSpec(UAbilitySystemComponent &Source, const FWoRBuildupRequest &Request);

	static FString GetRequestString(const FWoRBuildupRequest &Request);
};

/** One buildup hit: Instant, runs UWoRBuildupExecution. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRGE_Buildup : public UWoRGameplayEffect
{
	GENERATED_BODY()

public:
	UWoRGE_Buildup();
};
