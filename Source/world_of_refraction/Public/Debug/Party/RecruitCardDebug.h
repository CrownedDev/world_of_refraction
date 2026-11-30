// D-179

#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace RecruitCardDebug
{
	WORLD_OF_REFRACTION_API void PrintNearestRecruitCard(UWorld *World);
	WORLD_OF_REFRACTION_API bool RecruitNearestInPlaceOf(UWorld *World, int32 StepOutSlot);
}
