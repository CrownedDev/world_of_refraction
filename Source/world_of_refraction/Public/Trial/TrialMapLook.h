// TODO: tune with Crown).

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"

class UWorld;

struct WORLD_OF_REFRACTION_API FTrialMapLook
{
	bool bApplies = false;
	FLinearColor SkyTint = FLinearColor::White;
	FLinearColor FogColour = FLinearColor::White;
	float FogDensity = 0.0f;
	FLinearColor SunColour = FLinearColor::White;
	float SunIntensityScale = 1.0f;
};

struct WORLD_OF_REFRACTION_API FTrialMapLookResult
{
	int32 Suns = 0;
	int32 Fogs = 0;
	int32 Skies = 0;
};

namespace TrialMapLook
{
	WORLD_OF_REFRACTION_API FTrialMapLook ForElement(ESpellElement Element);

	WORLD_OF_REFRACTION_API FTrialMapLookResult ApplyTo(UWorld *World, ESpellElement Element);

	WORLD_OF_REFRACTION_API FString GetLookString(TOptional<ESpellElement> Element = {});
}
