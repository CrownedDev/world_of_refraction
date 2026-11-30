// D-061

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/StatStone.h"
#include "Inventory/ItemTier.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Combat/CombatConstants.h"

namespace CrystalDescription
{
    WORLD_OF_REFRACTION_API FText GetTierDescriptor(EItemTier Tier);

    WORLD_OF_REFRACTION_API FText GetCrystalText(const FCrystalId &InId);

    WORLD_OF_REFRACTION_API FText GetItemEffectText(const FCrystalId &InId);
}
