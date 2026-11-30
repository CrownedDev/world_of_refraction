
#pragma once

#include "CoreMinimal.h"

class UWorld;
class UInfusionLookData;

namespace WoRInfusionLookDebug
{
	WORLD_OF_REFRACTION_API TArray<UInfusionLookData *> FindCosmeticLooks();

	WORLD_OF_REFRACTION_API FString GiveLook(UWorld *World, FName AssetName);

	WORLD_OF_REFRACTION_API FString GiveAllLooks(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetInfusionLooksString(UWorld *World);
}
