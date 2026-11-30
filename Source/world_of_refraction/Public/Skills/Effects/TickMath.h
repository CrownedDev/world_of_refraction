
#pragma once

#include "CoreMinimal.h"

struct WORLD_OF_REFRACTION_API FTickMathInputs
{
	float Value = 0.0f;

	// Q-064
	bool bShareOfMaxHP = false;
	float ElementResistance = 0.0f;

	float HealingReceivedPercent = 0.0f;
};

namespace WoRTickMath
{
	WORLD_OF_REFRACTION_API int32 GetDotTickDamage(const FTickMathInputs &Inputs);

	WORLD_OF_REFRACTION_API int32 AmplifyHeal(float Amount, float HealingReceivedPercent);

	WORLD_OF_REFRACTION_API int32 GetHotTickHeal(const FTickMathInputs &Inputs);

	WORLD_OF_REFRACTION_API FString GetInputsString(const FTickMathInputs &Inputs);
}
