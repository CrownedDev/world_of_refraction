
#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

class UWorld;

namespace WoRGameInputDebug
{
	WORLD_OF_REFRACTION_API FString GetStateString(const UWorld *World);
}

#endif
