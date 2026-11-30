// D-170

#pragma once

#include "CoreMinimal.h"

class ULoadoutComponent;
class UWorld;

namespace WoRGuardDebug
{
	WORLD_OF_REFRACTION_API FString GetGuardString(const ULoadoutComponent *Loadout);

	WORLD_OF_REFRACTION_API void PrintGuardState(UWorld *World);
}
