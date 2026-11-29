// InfusionLookDebug.h
// B-626c: inspect and grant infusion looks without a shop. wor.Debug.InfusionLooks prints the defaults, the owned looks
// and the played character's picks; wor.Debug.GiveInfusionLook <AssetName> and wor.Debug.GiveAllInfusionLooks grant
// cosmetic looks (never a default). Dev builds only.

#pragma once

#include "CoreMinimal.h"

class UWorld;
class UInfusionLookData;

namespace WoRInfusionLookDebug
{
	/** Every UInfusionLookData in the asset registry that is not one of the defaults (the cosmetics there are). */
	WORLD_OF_REFRACTION_API TArray<UInfusionLookData *> FindCosmeticLooks();

	/** Gives the look named AssetName; the report line. */
	WORLD_OF_REFRACTION_API FString GiveLook(UWorld *World, FName AssetName);

	/** Gives every cosmetic look; the report line. */
	WORLD_OF_REFRACTION_API FString GiveAllLooks(UWorld *World);

	/** The defaults, the owned looks and the played character's picks. */
	WORLD_OF_REFRACTION_API FString GetInfusionLooksString(UWorld *World);
}
