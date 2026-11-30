
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Inventory/InventoryConstants.h"
#include "FEquippedItemSlot.generated.h"

/** FEquippedItemSlot One designer-authored item slot. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEquippedItemSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipped Item")
    FCrystalId CrystalId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipped Item",
              meta = (ClampMin = "0", ClampMax = "3"))
    int32 Quantity = 0;

    FEquippedItemSlot() = default;

    FEquippedItemSlot(const FCrystalId &InId, int32 InQuantity)
        : CrystalId(InId), Quantity(InQuantity) {}

    bool IsEmpty() const { return CrystalId.Type == ECrystalType::None || Quantity <= 0; }
};
