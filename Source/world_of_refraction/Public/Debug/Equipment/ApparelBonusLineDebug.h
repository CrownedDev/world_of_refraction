// D-208

#pragma once

#include "CoreMinimal.h"

struct FApparelEntry;
class UWorld;

namespace ApparelBonusLineDebug
{
	WORLD_OF_REFRACTION_API FString GetBonusLineString(const FApparelEntry &Entry);

	WORLD_OF_REFRACTION_API void PrintBonusLines(UWorld *World);
}
