// D-118, Q-325

#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"

class AActor;

namespace WoRCombatTier
{
	// Q-325
	WORLD_OF_REFRACTION_API EItemTier GetAverageTier(TConstArrayView<EItemTier> Tiers, EItemTier Fallback);

	WORLD_OF_REFRACTION_API void GatherTiers(const AActor *Actor, TArray<EItemTier> &OutTiers);

	WORLD_OF_REFRACTION_API EItemTier GetCombatTier(const AActor *Actor);

	WORLD_OF_REFRACTION_API FText GetCombatTierText(EItemTier Tier);
}
