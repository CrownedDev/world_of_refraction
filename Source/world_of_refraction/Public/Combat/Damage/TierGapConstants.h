
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "Combat/Tuning/CombatTuning.h"

namespace TierGapDamage
{
    constexpr float BOOST_GAP_NEG4_PLUS = 1.30f;
    constexpr float BOOST_GAP_NEG3 = 1.20f;
    constexpr float BOOST_GAP_NEG2 = 1.13f;
    constexpr float BOOST_GAP_NEG1 = 1.06f;
    constexpr float MATCHED_TIER = 1.00f;
    constexpr float PENALTY_GAP_1 = 0.90f;
    constexpr float PENALTY_GAP_2 = 0.78f;
    constexpr float PENALTY_GAP_3 = 0.64f;
    constexpr float PENALTY_GAP_4_PLUS = 0.50f;

    constexpr int32 GAP_CLAMP = 6;

    inline float CodeTierGapDamage(int32 Gap)
    {
        Gap = FMath::Clamp(Gap, -GAP_CLAMP, GAP_CLAMP);

        if (Gap <= -4)
        {
            return BOOST_GAP_NEG4_PLUS;
        }
        if (Gap >= 4)
        {
            return PENALTY_GAP_4_PLUS;
        }

        switch (Gap)
        {
        case -3:
            return BOOST_GAP_NEG3;
        case -2:
            return BOOST_GAP_NEG2;
        case -1:
            return BOOST_GAP_NEG1;
        case 0:
            return MATCHED_TIER;
        case 1:
            return PENALTY_GAP_1;
        case 2:
            return PENALTY_GAP_2;
        case 3:
            return PENALTY_GAP_3;
        default:
            return MATCHED_TIER;
        }
    }

    inline float GetTierGapDamageMultiplier(EItemTier ActionTier, EItemTier ChannelTier)
    {
        const int32 Gap = TierHelpers::GetTierGap(ChannelTier, ActionTier);
        return WoRTuning::GetLadderValue(ECombatLadder::TierGapDamage, Gap, CodeTierGapDamage(Gap));
    }

    constexpr float COST_GAP_NEG4_PLUS = 0.77f;
    constexpr float COST_GAP_NEG3 = 0.83f;
    constexpr float COST_GAP_NEG2 = 0.88f;
    constexpr float COST_GAP_NEG1 = 0.94f;
    constexpr float MATCHED_COST = 1.00f;
    constexpr float COST_GAP_1 = 1.11f;
    constexpr float COST_GAP_2 = 1.28f;
    constexpr float COST_GAP_3 = 1.56f;
    constexpr float COST_GAP_4_PLUS = 2.00f;

    inline float CodeTierGapCost(int32 Gap)
    {
        Gap = FMath::Clamp(Gap, -GAP_CLAMP, GAP_CLAMP);

        if (Gap <= -4)
        {
            return COST_GAP_NEG4_PLUS;
        }
        if (Gap >= 4)
        {
            return COST_GAP_4_PLUS;
        }

        switch (Gap)
        {
        case -3:
            return COST_GAP_NEG3;
        case -2:
            return COST_GAP_NEG2;
        case -1:
            return COST_GAP_NEG1;
        case 0:
            return MATCHED_COST;
        case 1:
            return COST_GAP_1;
        case 2:
            return COST_GAP_2;
        case 3:
            return COST_GAP_3;
        default:
            return MATCHED_COST;
        }
    }

    inline float GetTierGapCostMultiplier(EItemTier ActionTier, EItemTier ChannelTier)
    {
        const int32 Gap = TierHelpers::GetTierGap(ChannelTier, ActionTier);
        return WoRTuning::GetLadderValue(ECombatLadder::TierGapCost, Gap, CodeTierGapCost(Gap));
    }

    constexpr float REQ_GAP_NEG5 = 1.40f;
    constexpr float REQ_GAP_5 = 0.32f;

    inline float CodeRequirementGap(int32 Gap)
    {
        Gap = FMath::Clamp(Gap, -5, 5);

        if (Gap <= -5)
        {
            return REQ_GAP_NEG5;
        }
        if (Gap >= 5)
        {
            return REQ_GAP_5;
        }

        switch (Gap)
        {
        case -4:
            return BOOST_GAP_NEG4_PLUS;
        case -3:
            return BOOST_GAP_NEG3;
        case -2:
            return BOOST_GAP_NEG2;
        case -1:
            return BOOST_GAP_NEG1;
        case 0:
            return MATCHED_TIER;
        case 1:
            return PENALTY_GAP_1;
        case 2:
            return PENALTY_GAP_2;
        case 3:
            return PENALTY_GAP_3;
        case 4:
            return PENALTY_GAP_4_PLUS;
        default:
            return MATCHED_TIER;
        }
    }

    inline float GetRequirementGapMultiplier(int32 Gap)
    {
        return WoRTuning::GetLadderValue(ECombatLadder::RequirementGap, Gap, CodeRequirementGap(Gap));
    }
}
