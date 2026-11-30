
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "Equipment/FAmpBonus.h"
#include "FEquipmentStatBonus.generated.h"

/**
 * FEquipmentStatBonus
 * Bag of bonus fields populated by tier-budgeted reroll.
 *
 * Substat budgets (capacity points): F=6, E=10, D=15, C=21, B=28, A=36, S=45.
 * Pillar budgets (percent magnitude): F=3, E=5, D=8, C=12, B=18, A=25, S=33.
 *
 * Roll model (OBSOLETE (B-335, D-127; delete in the D-124 sweep): per-instance random rolls retire; gear keeps
 * tier + quality. The fields stay: BaseStatBonus and the instance StatBonus are real stats):
 *  - RerollSubstats wipes the 13 substat fields and redistributes one full
 *    tier budget using zero-sum broken-stick: net signed sum of changes
 *    equals the budget; some fields land negative.
 *  - RerollPillars mirrors the above for the 3 pillar percent fields.
 *
 * The pending-pool / cap-gate lives on the caller (UEquipmentDataBase) — the
 * struct itself just wipes and redistributes when asked.
 *
 * Per-stat caps and field clamps live in CombatConstants — see
 * SUBSTAT_CAP_FRACTION / PILLAR_CAP_FRACTION / CRYSTAL_BONUS_MIN/MAX.
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEquipmentStatBonus
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusRawDamage = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusSpellDamage = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusEfficiency = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusStatusMultiplier = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21.0", ClampMax = "21.0"))
    float BonusCritDamage = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusSpellSpeed = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusDefense = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusActionSpeed = 0;

    // Body substat (Cluster B-2). Gearable defense-window stat — Body slot 4.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusReflex = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusMaxHP = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusMaxEnergy = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusResistance = 0;

    /** OBSOLETE (B-170h): Turn Speed is retired with action pips (B-170g, Q-170h); read only at wor.Turns.ActionPips 0.
     *  Gear and evolution validation warn on an authored value; kept so saved assets load. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21", DisplayName = "Bonus Turn Speed (retired)"))
    int32 BonusTurnSpeed = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses", meta = (ClampMin = "-21", ClampMax = "21"))
    int32 BonusLuck = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses|Pillar", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
    float BonusMindModifierPercent = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses|Pillar", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
    float BonusBodyModifierPercent = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses|Pillar", meta = (ClampMin = "-15.0", ClampMax = "15.0"))
    float BonusSpiritModifierPercent = 0.0f;

    // Q-164b

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonuses|Amp")
    FAmpBonus Amp;

    static int32 GetSubstatBudget(EItemTier Tier);

    int32 RerollSubstats(EItemTier Tier, const struct FPillarWeights &Weights); // OBSOLETE (B-335, D-127; delete in the D-124 sweep)

    int32 RerollSubstats(int32 Budget, const struct FPillarWeights &Weights); // OBSOLETE (B-335, D-127; delete in the D-124 sweep)

    void Accumulate(const FEquipmentStatBonus &Other);

    float RerollPillars(EItemTier Tier); // OBSOLETE (B-335, D-127; delete in the D-124 sweep)
};
