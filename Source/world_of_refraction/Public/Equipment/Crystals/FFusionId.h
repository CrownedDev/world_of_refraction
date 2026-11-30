
#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "FFusionId.generated.h"

namespace FusionRules
{
    // D-141, D-124
    constexpr bool RETIRED = true;
}

/** OBSOLETE (B-352, D-141; delete in the D-124 sweep): fusions retire (with their bonus formula and wear); nothing makes, buys or attaches one. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FFusionId
{
    GENERATED_BODY()

    /** First fusion half — a crystal identity (Type + Tier). Authoring convention: a
     *  stat-stone. Validated as part of the pair (order-agnostic). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fusion")
    FCrystalId HalfA;

    /** Second fusion half — a crystal identity. Stat-stone or a gem
     *  crystal (the at-most-one-crystal rule is enforced in validation). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fusion")
    FCrystalId HalfB;

    /** The wired sub-stat the fusion bonus targets. None is rejected by validation. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fusion")
    ESubStat BonusStat = ESubStat::None;

    bool operator==(const FFusionId &Other) const
    {
        return BonusStat == Other.BonusStat &&
               ((HalfA == Other.HalfA && HalfB == Other.HalfB) ||
                (HalfA == Other.HalfB && HalfB == Other.HalfA));
    }

    bool operator!=(const FFusionId &Other) const { return !(*this == Other); }
};

FORCEINLINE uint32 GetTypeHash(const FFusionId &Id)
{
    const uint32 HashA = GetTypeHash(Id.HalfA);
    const uint32 HashB = GetTypeHash(Id.HalfB);
    return HashCombine(
        HashCombine(FMath::Min(HashA, HashB), FMath::Max(HashA, HashB)),
        ::GetTypeHash(static_cast<uint8>(Id.BonusStat)));
}
