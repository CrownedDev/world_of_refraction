
#pragma once

#include "CoreMinimal.h"
#include "Equipment/EAttachedItemKind.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Inventory/ItemTier.h"
#include "Equipment/Crystals/FFusionId.h"
#include "FAttachedItem.generated.h"

class UEvolutionItemData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FAttachedItem
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item")
    EAttachedItemKind Kind = EAttachedItemKind::None;

    /** Crystal sub-type. Visible for Crystal (Garnet…Quartz) and AugmentStone
     *  (DamageStone, StatStone, ...) — lets the designer pick the stone variant. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Crystal || Kind == EAttachedItemKind::AugmentStone", EditConditionHides,
                      GetRestrictedEnumValues = "GetRestrictedCrystalTypes"))
    ECrystalType CrystalType = ECrystalType::Garnet;

    /** Tier of the attachment's crystal identity. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Crystal || Kind == EAttachedItemKind::AugmentStone", EditConditionHides))
    EItemTier CrystalTier = EItemTier::F_Tier;

    /** Evolution item asset. Only visible when Kind == Evolution.
     *  Retargets to UEvolutionItemData* in commit 3. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Evolution", EditConditionHides))
    UEvolutionItemData *Evolution = nullptr;

    /** Fusion Half A — augment-stone only. Its Type dropdown greys gems (only stones
     *  selectable). Authoring convention: the stat-stone half. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides,
                      GetRestrictedEnumValues = "GetRestrictedFusionHalfATypes"))
    ECrystalType FusionHalfAType = ECrystalType::DamageStone;

    /** Tier of Fusion Half A. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides))
    EItemTier FusionHalfATier = EItemTier::F_Tier;

    /** Fusion Half B kind selector — true = crystal (gem) half, false = augment stone.
     *  Drives Half B's Type grey-out below. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides))
    bool bFusionHalfBIsCrystal = true;

    /** Fusion Half B — crystal OR augment stone, per bFusionHalfBIsCrystal. Its Type
     *  dropdown greys the other category (stones when crystal, gems when stone). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides,
                      GetRestrictedEnumValues = "GetRestrictedFusionHalfBTypes"))
    ECrystalType FusionHalfBType = ECrystalType::Garnet;

    /** Tier of Fusion Half B. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides))
    EItemTier FusionHalfBTier = EItemTier::F_Tier;

    /** The wired sub-stat the fusion bonus targets. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides,
                      GetRestrictedEnumValues = "GetRestrictedFusionBonusStats"))
    ESubStat FusionBonusStat = ESubStat::None;
};
