
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "FCrystalAttachment.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FCrystalAttachment
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crystal")
    FCrystalId Id;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Crystal")
    int32 CurrentDurability = 0;

    FCrystalAttachment() = default;

    FCrystalAttachment(const FCrystalId &InId, int32 InDurability)
        : Id(InId), CurrentDurability(InDurability) {}

    bool IsBroken() const
    {
        return CurrentDurability <= 0;
    }

    bool ApplyWear(int32 Amount)
    {
        if (Amount <= 0 || CurrentDurability <= 0)
        {
            return false;
        }

        const int32 Before = CurrentDurability;
        CurrentDurability = FMath::Max(0, CurrentDurability - Amount);

        return Before > 0 && CurrentDurability == 0;
    }

    int32 RepairBetweenCombats(int32 Amount)
    {
        if (Amount <= 0)
        {
            return 0;
        }

        const int32 MaxDur = ItemIdentity::GetMaxDurability(Id);
        const int32 Before = CurrentDurability;
        CurrentDurability = FMath::Min(MaxDur, CurrentDurability + Amount);

        return CurrentDurability - Before;
    }
};
