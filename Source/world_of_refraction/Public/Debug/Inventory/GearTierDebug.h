
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"

class UInventoryComponent;

namespace WoRGearTier
{
	WORLD_OF_REFRACTION_API TArray<FString> SetOwnedGearTier(UInventoryComponent &Inventory, const FString &NamePart, EItemTier Tier);
}
