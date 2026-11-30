// Q-042s

#pragma once

#include "CoreMinimal.h"
#include "GameplayModMagnitudeCalculation.h"
#include "WoRDerivedStatMagnitudes.generated.h"

enum class ESubStat : uint8;

UCLASS(Abstract)
class WORLD_OF_REFRACTION_API UWoRMMC_ClampedStatTerm : public UGameplayModMagnitudeCalculation
{
	GENERATED_BODY()

public:
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec &Spec) const override;

protected:
	void Init(const FGameplayAttribute &From, ESubStat Stat, float Coefficient);

private:
	FGameplayEffectAttributeCaptureDefinition FromCapture;
	ESubStat SourceStat = ESubStat(0);
	float TermCoefficient = 0.0f;
};

/** Crit chance's Luck term: clamped Luck x CRIT_CHANCE_LUCK_BONUS. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRMMC_CritChanceLuckTerm : public UWoRMMC_ClampedStatTerm
{
	GENERATED_BODY()

public:
	UWoRMMC_CritChanceLuckTerm();
};

/** Efficiency's term: minus the clamped EfficiencyReduction. */
UCLASS()
class WORLD_OF_REFRACTION_API UWoRMMC_EfficiencyReductionTerm : public UWoRMMC_ClampedStatTerm
{
	GENERATED_BODY()

public:
	UWoRMMC_EfficiencyReductionTerm();
};
