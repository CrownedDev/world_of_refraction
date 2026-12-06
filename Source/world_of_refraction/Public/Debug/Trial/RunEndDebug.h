
#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace WoRRunEndDebug
{
	WORLD_OF_REFRACTION_API FString EndRun(UWorld *World, const FString &How);

	WORLD_OF_REFRACTION_API FString GrantFoundWeapon(UWorld *World, const FString &AssetPath);

	// S-78: the played character finds an apparel piece through the real drop grant (TrialLoot::GrantTo)
	WORLD_OF_REFRACTION_API FString GrantFoundApparel(UWorld *World, const FString &AssetPath);
}
