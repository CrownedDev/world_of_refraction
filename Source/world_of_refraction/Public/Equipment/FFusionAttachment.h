
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "FFusionAttachment.generated.h"

/** OBSOLETE (B-352, D-141; delete in the D-124 sweep): fusions retire (with their bonus formula and wear); nothing makes, buys or attaches one. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FFusionAttachment
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Fusion")
    FFusionId Id;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Fusion")
    int32 CurrentDurability = 0;

    FFusionAttachment() = default;

    FFusionAttachment(const FFusionId &InId, int32 InDurability)
        : Id(InId), CurrentDurability(InDurability) {}

    bool HasGemHalf() const
    {
        return CrystalTypeHelpers::IsGemType(Id.HalfA.Type) ||
               CrystalTypeHelpers::IsGemType(Id.HalfB.Type);
    }

    FCrystalId GemHalf() const
    {
        if (CrystalTypeHelpers::IsGemType(Id.HalfA.Type))
        {
            return Id.HalfA;
        }
        if (CrystalTypeHelpers::IsGemType(Id.HalfB.Type))
        {
            return Id.HalfB;
        }
        return FCrystalId();
    }

    int32 GetMaxDurability() const
    {
        if (!HasGemHalf())
        {
            return 0;
        }
        return ItemIdentity::GetMaxDurability(GemHalf()) +
               ItemIdentity::GetFusionBonusDurability(Id.HalfA.Tier, Id.HalfB.Tier) +
               (Id.HalfA.Type == ECrystalType::DurabilityStone
                    ? ItemIdentity::GetDurabilityStoneBonus(Id.HalfA.Tier)
                    : 0) +
               (Id.HalfB.Type == ECrystalType::DurabilityStone
                    ? ItemIdentity::GetDurabilityStoneBonus(Id.HalfB.Tier)
                    : 0);
    }

    bool IsBroken() const
    {
        return HasGemHalf() && CurrentDurability <= 0;
    }

    bool ApplyWear(int32 Amount)
    {
        if (!HasGemHalf() || Amount <= 0 || CurrentDurability <= 0)
        {
            return false;
        }

        const int32 Before = CurrentDurability;
        CurrentDurability = FMath::Max(0, CurrentDurability - Amount);

        return Before > 0 && CurrentDurability == 0;
    }

    int32 RepairBetweenCombats(int32 Amount)
    {
        if (!HasGemHalf() || Amount <= 0)
        {
            return 0;
        }

        const int32 MaxDur = GetMaxDurability();
        const int32 Before = CurrentDurability;
        CurrentDurability = FMath::Min(MaxDur, CurrentDurability + Amount);

        return CurrentDurability - Before;
    }
};
