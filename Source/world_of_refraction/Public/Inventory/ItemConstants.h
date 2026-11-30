
#pragma once

#include "CoreMinimal.h"

namespace ItemConstants
{
    constexpr int32 MAX_ITEM_SLOTS = 6;
    constexpr int32 MAX_STACKS_PER_SLOT = 3;
    constexpr int32 MAX_TOTAL_ITEMS = MAX_ITEM_SLOTS * MAX_STACKS_PER_SLOT;

    constexpr float REVIVE_HP_PERCENT = 0.3f;

    constexpr float LAST_STAND_HP_PERCENT = 50.0f;

    // D-253
    constexpr float HEALTH_POTION_HP_PERCENT = 25.0f;
    constexpr float ENERGY_POTION_EP_PERCENT = 25.0f;
    // Q-579
    constexpr int32 POTION_PRICE_DIVISOR = 2;

    constexpr float QUARTZ_RESIST_PERCENT = 30.0f;

    constexpr int32 IOLITE_REMOVE_ALL = 99;

    constexpr float BD_ENERGY_PERCENT_F = 0.10f;
    constexpr float BD_ENERGY_PERCENT_E = 0.20f;
    constexpr float BD_ENERGY_PERCENT_D = 0.30f;
    constexpr float BD_ENERGY_PERCENT_C = 0.40f;
    constexpr float BD_ENERGY_PERCENT_B = 0.50f;
    constexpr float BD_ENERGY_PERCENT_A = 0.60f;
    constexpr float BD_ENERGY_PERCENT_S = 0.70f;
}