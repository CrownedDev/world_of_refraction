// InfusionCostHelper.cpp
// Implementations of pure cost calculations for the infusion system.

#include "Infusion/InfusionCostHelper.h"
#include "Infusion/InfusionConstants.h"
#include "Equipment/Durability/BreakCalculator.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatConstants.h"

namespace
{
    // D-271
    float ComputeRawInfusionHPCost(const UCharacterDataComponent *CharComp, int32 InfusedEnergyCost)
    {
        if (!CharComp || InfusedEnergyCost <= 0 || CharComp->MaxEP <= 0)
        {
            return 0.0f;
        }

        const float EPFraction = static_cast<float>(InfusedEnergyCost) / static_cast<float>(CharComp->MaxEP);
        const float BaseHP = EPFraction * static_cast<float>(CharComp->MaxHP);
        return UInfusionCostHelper::ScaleHPBacklash(BaseHP, CharComp->GetEffectiveEfficiencyReduction(),
                                                    CharComp->GetEffectiveStats().Resistance);
    }
}

float UInfusionCostHelper::ScaleHPBacklash(float BaseHP, float EfficiencyReduction, float Resistance)
{
    // D-271
    const float EfficiencyCut = FMath::Clamp(EfficiencyReduction, 0.0f, CombatConstants::EFFICIENCY_MAX);
    return BaseHP * InfusionConstants::HP_BACKLASH_MULTIPLIER * (1.0f - EfficiencyCut) * FMath::Max(0.0f, 1.0f - Resistance);
}

int32 UInfusionCostHelper::CalculateHPCost(AActor *Actor, int32 InfusedEnergyCost)
{
    if (!Actor || InfusedEnergyCost <= 0)
    {
        return 0;
    }

    const UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();

    return FMath::RoundToInt(ComputeRawInfusionHPCost(CharComp, InfusedEnergyCost));
}

bool UInfusionCostHelper::WouldKill(AActor *Actor, int32 InfusedEnergyCost)
{
    if (!Actor || InfusedEnergyCost <= 0)
    {
        return false;
    }

    const UCharacterDataComponent *CharComp = Actor->FindComponentByClass<UCharacterDataComponent>();
    if (!CharComp)
    {
        return false;
    }

    return ComputeRawInfusionHPCost(CharComp, InfusedEnergyCost) >= static_cast<float>(CharComp->CurrentHP);
}

int32 UInfusionCostHelper::CalculateDurabilityCost(
    EItemTier CrystalTier,
    EItemTier ActionTier,
    int32 Level,
    bool bIsSpell)
{
    return UBreakCalculator::CalculateDurabilityWear(CrystalTier, ActionTier, Level, bIsSpell);
}