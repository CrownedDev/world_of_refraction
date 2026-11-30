
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Inventory/ItemTier.h"
#include "Combat/CombatConstants.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Character/FPillarWeights.h"
#include "EquipmentBonusGenerator.generated.h"

namespace EquipmentBonusGen
{
    inline int32 GetSubstatBudget(EItemTier Tier)
    {
        (void)Tier;
        return CombatConstants::FIXED_SUBSTAT_BUDGET;
    }

    inline float GetPillarBudget(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier: return CombatConstants::PILLAR_BUDGET_F;
        case EItemTier::E_Tier: return CombatConstants::PILLAR_BUDGET_E;
        case EItemTier::D_Tier: return CombatConstants::PILLAR_BUDGET_D;
        case EItemTier::C_Tier: return CombatConstants::PILLAR_BUDGET_C;
        case EItemTier::B_Tier: return CombatConstants::PILLAR_BUDGET_B;
        case EItemTier::A_Tier: return CombatConstants::PILLAR_BUDGET_A;
        case EItemTier::S_Tier: return CombatConstants::PILLAR_BUDGET_S;
        default:                return 0.0f;
        }
    }
}

/** OBSOLETE (B-335, D-127; delete in the D-124 sweep): the random stat-bonus generator (per-instance
 *  rolls retire; gear keeps tier + quality). No gameplay caller; Blueprint check before deleting. */
UCLASS()
class WORLD_OF_REFRACTION_API UEquipmentBonusGenerator : public UObject
{
    GENERATED_BODY()

public:
    /** Roll a fresh FEquipmentStatBonus for the given tier — distributes one
     *  full substat budget AND one full pillar budget. Equal pillar weights. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Generator")
    static FEquipmentStatBonus Generate(EItemTier Tier);

    /** Generate with explicit pillar weights driving substat distribution.
     *  Pillar modifier distribution is unaffected by weights (signs random). */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Generator")
    static FEquipmentStatBonus GenerateWeighted(EItemTier Tier, FPillarWeights Weights);

    /** Wipe and reroll the substat fields only — preserves pillar modifiers
     *  and lock flags. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Generator")
    static void RerollSubstats(UPARAM(ref) FEquipmentStatBonus &Bonus, EItemTier Tier);

    /** Wipe and reroll the pillar modifier fields only — preserves substats
     *  and lock flags. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Generator")
    static void RerollPillars(UPARAM(ref) FEquipmentStatBonus &Bonus, EItemTier Tier);

    /** Reroll everything — substat + pillar — preserving lock flags. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Generator")
    static FEquipmentStatBonus Reroll(const FEquipmentStatBonus &Current, EItemTier Tier);

    /** Roll a fresh FResistanceBonus for the given tier — own zero-sum pool,
     *  separate from the stat substats. Runtime loot-path mirror of Generate. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Generator")
    static FResistanceBonus GenerateResistance(EItemTier Tier);

    /** Tier → substat budget delegate. */
    UFUNCTION(BlueprintPure, Category = "Equipment|Generator")
    static int32 GetSubstatBudgetForTier(EItemTier Tier);

    /** Tier → pillar budget delegate. */
    UFUNCTION(BlueprintPure, Category = "Equipment|Generator")
    static float GetPillarBudgetForTier(EItemTier Tier);
};
