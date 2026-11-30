
#pragma once

#include "CoreMinimal.h"

struct WORLD_OF_REFRACTION_API FBuildupMathInputs
{
	float Amount = 0.0f;

	float SourceStatusMultiplier = 1.0f;
	float ElementStatusMultiplier = 1.0f;
	float StackMultiplier = 1.0f;

	float GeneralStatusResistance = 0.0f;
	float HitTypeResistance = 0.0f;
	float StatusResistBonus = 0.0f;
};

namespace WoRBuildupMath
{
	WORLD_OF_REFRACTION_API float GetTotalStatusResistance(const FBuildupMathInputs &Inputs);

	WORLD_OF_REFRACTION_API float Compute(const FBuildupMathInputs &Inputs);

	WORLD_OF_REFRACTION_API FString GetInputsString(const FBuildupMathInputs &Inputs);
}
