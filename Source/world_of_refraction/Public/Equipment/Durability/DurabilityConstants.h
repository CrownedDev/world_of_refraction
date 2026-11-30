
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"

namespace DurabilityConstants
{

    constexpr int32 MAX_DURABILITY_F_TIER = 30;
    constexpr int32 MAX_DURABILITY_E_TIER = 40;
    constexpr int32 MAX_DURABILITY_D_TIER = 50;
    constexpr int32 MAX_DURABILITY_C_TIER = 60;
    constexpr int32 MAX_DURABILITY_B_TIER = 70;
    constexpr int32 MAX_DURABILITY_A_TIER = 80;
    constexpr int32 MAX_DURABILITY_S_TIER = 100;

    constexpr float SPELL_WEAR_PCT_PER_GAP = 0.07f;

    constexpr float ABILITY_WEAR_PCT_PER_GAP = 0.03f;

    constexpr float SPELL_L1_INFUSION_PCT = 0.05f;

    constexpr float SPELL_L2_INFUSION_PCT = 0.10f;

    constexpr float ABILITY_L1_INFUSION_PCT = 0.0f;

    constexpr float ABILITY_L2_INFUSION_PCT = 0.0f;

    constexpr int32 CUSTOM_SPELL_WEAR = 2;

    constexpr float SUBSTAT_AMP = 5.0f;

    constexpr float SUBSTAT_POWER_FACTOR_MIN = 0.4f;

    constexpr float SUBSTAT_POWER_FACTOR_MAX = 3.0f;

    constexpr float SUBSTAT_CONTROL_FACTOR_MIN = 0.5f;

    constexpr float SUBSTAT_CONTROL_FACTOR_MAX = 3.0f;

    constexpr float SUBSTAT_FLOOR_FRAC = 0.25f;

    constexpr float SUBSTAT_CEIL_FRAC = 0.45f;

    constexpr int32 SUBSTAT_ONE_SHOT_GAP = 4;

    constexpr int32 REPAIR_PER_BATTLE = 10;

    constexpr float LOW_DURABILITY_WARNING_THRESHOLD = 0.25f;

    inline int32 GetMaxDurabilityForTier(EItemTier Tier)
    {
        switch (Tier)
        {
        case EItemTier::F_Tier:
            return MAX_DURABILITY_F_TIER;
        case EItemTier::E_Tier:
            return MAX_DURABILITY_E_TIER;
        case EItemTier::D_Tier:
            return MAX_DURABILITY_D_TIER;
        case EItemTier::C_Tier:
            return MAX_DURABILITY_C_TIER;
        case EItemTier::B_Tier:
            return MAX_DURABILITY_B_TIER;
        case EItemTier::A_Tier:
            return MAX_DURABILITY_A_TIER;
        case EItemTier::S_Tier:
            return MAX_DURABILITY_S_TIER;
        default:
            return 0;
        }
    }
}