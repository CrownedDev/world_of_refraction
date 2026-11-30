
#pragma once

#include "CoreMinimal.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Inventory/ItemTier.h"
#include "Character/FPillarWeights.h"
#include "IEquipmentGenerator.generated.h"

UINTERFACE(MinimalAPI, BlueprintType,
    meta = (CannotImplementInterfaceInBlueprint))
class UEquipmentGenerator : public UInterface
{
    GENERATED_BODY()
};

// OBSOLETE (B-335, D-127; delete in the D-124 sweep): the preview-roll interface (per-instance random rolls retire; gear keeps tier + quality).
class IEquipmentGenerator
{
    GENERATED_BODY()
public:
    virtual void RollSubstatPoints() = 0;

    virtual void RollPillarPoints() = 0;

    virtual void ClearAllBonuses() = 0;

    virtual FEquipmentStatBonus& GetEditableStatBonus() = 0;

    virtual void RollResistance() = 0;

    virtual FResistanceBonus& GetEditableResistance() = 0;

    virtual EItemTier GetGeneratorTier() const = 0;
};
