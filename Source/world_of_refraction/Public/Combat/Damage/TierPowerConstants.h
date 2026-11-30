
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "Combat/Tuning/CombatTuning.h"

namespace TierPowerScaling
{
    constexpr float TIER_POWER[7] = {1.00f, 1.30f, 1.70f, 2.20f, 2.85f, 3.70f, 4.80f};

    static_assert(sizeof(TIER_POWER) / sizeof(TIER_POWER[0]) == 7,
                  "TIER_POWER must cover all 7 tiers (F..S).");
    static_assert(TIER_POWER[0] == 1.0f, "F is the floor anchor — TIER_POWER[0] must be 1.0.");

    inline float CodeTierPower(int32 TierIndex)
    {
        return (TierIndex >= 0 && TierIndex < 7) ? TIER_POWER[TierIndex] : 1.0f;
    }

    inline float GetTierPowerMultiplier(EItemTier Tier)
    {
        const int32 TierIndex = TierHelpers::GetTierValue(Tier);
        return WoRTuning::GetLadderValue(ECombatLadder::TierPower, TierIndex, CodeTierPower(TierIndex));
    }
}
