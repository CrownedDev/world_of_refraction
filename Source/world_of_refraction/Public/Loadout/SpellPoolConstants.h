
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"

namespace SpellPoolConstants
{
    constexpr int32 MAX_EQUIPPED_SLOT_POOL = 6;

    constexpr int32 BD_SPELL_BUDGET = 48;

    constexpr int32 INNATE_SPELL_BUDGET = BD_SPELL_BUDGET / 2;

    constexpr int32 SPELL_SLOT_COST[7] = {1, 2, 3, 4, 5, 6, 7};

    constexpr int32 SPELL_DISCOUNT_PER_PILLAR = 1;

    constexpr int32 SPELL_DISCOUNT_MIND_THRESHOLD = 4;
    constexpr int32 SPELL_DISCOUNT_BODY_THRESHOLD = 7;
    constexpr int32 SPELL_DISCOUNT_SPIRIT_THRESHOLD = 5;

    constexpr int32 SPELL_SLOT_COST_FLOOR = 1;

    static_assert(sizeof(SPELL_SLOT_COST) / sizeof(int32) == 7,
                  "SPELL_SLOT_COST must have one entry per tier (F..S)");
    static_assert(SPELL_SLOT_COST[0] == 1 && SPELL_SLOT_COST[6] == 7,
                  "SPELL_SLOT_COST endpoints drifted from 1..7");
    static_assert(INNATE_SPELL_BUDGET == BD_SPELL_BUDGET / 2,
                  "INNATE_SPELL_BUDGET must stay locked at half of BD_SPELL_BUDGET");

    inline int32 SpellSlotBaseCost(EItemTier Tier)
    {
        const int32 i = TierHelpers::GetTierValue(Tier);
        return (i >= 0 && i < 7) ? SPELL_SLOT_COST[i] : SPELL_SLOT_COST_FLOOR;
    }

    inline int32 SpellSlotEffectiveCost(EItemTier Tier, int32 Discount)
    {
        return FMath::Max(SPELL_SLOT_COST_FLOOR, SpellSlotBaseCost(Tier) - Discount);
    }

    inline int32 SpellSlotDiscount(int32 WorldMind, int32 WorldBody, int32 WorldSpirit)
    {
        int32 D = 0;
        if (WorldMind >= SPELL_DISCOUNT_MIND_THRESHOLD)     D += SPELL_DISCOUNT_PER_PILLAR;
        if (WorldBody >= SPELL_DISCOUNT_BODY_THRESHOLD)     D += SPELL_DISCOUNT_PER_PILLAR;
        if (WorldSpirit >= SPELL_DISCOUNT_SPIRIT_THRESHOLD) D += SPELL_DISCOUNT_PER_PILLAR;
        return D;
    }
}
