
#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace WoRRunEndDebug
{
	WORLD_OF_REFRACTION_API FString EndRun(UWorld *World, const FString &How);

	WORLD_OF_REFRACTION_API FString GrantFoundWeapon(UWorld *World, const FString &AssetPath);
}
