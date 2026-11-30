
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "FItemLoadoutSlot.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FItemLoadoutSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Slot")
    FCrystalId CrystalId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item Slot")
    int32 Quantity = 0;

    bool IsEmpty() const { return CrystalId.Type == ECrystalType::None || Quantity <= 0; }
};
