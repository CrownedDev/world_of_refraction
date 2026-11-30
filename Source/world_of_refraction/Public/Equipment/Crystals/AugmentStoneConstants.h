
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"

namespace AugmentStoneConstants
{

    constexpr float STONE_BASE_PERCENT[7] = {3, 5, 7, 9, 11, 13, 15};

    constexpr float STAT_CRYSTAL_BUFF_PERCENT[7] = {6, 10, 14, 18, 22, 26, 30};

    // D-175
    constexpr int32 ATTACHMENT_SLOTS[7] = {1, 2, 3, 4, 5, 6, 6};

    constexpr int32 DURABILITY_STONE_BONUS[7] = {8, 15, 22, 29, 36, 43, 50};

    // OBSOLETE (B-341): not read since D-133 (every Emerald's bonus turn lands next, through TurnManager::GrantBonusTurn); kept until PIE.
    constexpr int32 EMERALD_BONUS_TURN_DELAY[7] = {6, 5, 4, 3, 2, 1, 0};

    // D-133, Q-341b
    constexpr int32 EMERALD_BONUS_TURNS = 1;
    constexpr int32 EMERALD_S_BONUS_TURNS = 2;

    // Q-170f
    constexpr int32 EMERALD_ALLY_ACTIONS_GAINED[7] = {1, 1, 1, 2, 2, 2, 3};    // TODO: tune
    constexpr int32 EMERALD_ALLY_GAIN_DELAY_TURNS[7] = {2, 1, 0, 2, 1, 0, 0}; // TODO: tune
    static_assert(sizeof(EMERALD_ALLY_ACTIONS_GAINED) / sizeof(int32) == 7,
                  "EMERALD_ALLY_ACTIONS_GAINED must have one entry per tier (F..S)");
    static_assert(sizeof(EMERALD_ALLY_GAIN_DELAY_TURNS) / sizeof(int32) == 7,
                  "EMERALD_ALLY_GAIN_DELAY_TURNS must have one entry per tier (F..S)");

    static_assert(sizeof(EMERALD_BONUS_TURN_DELAY) / sizeof(int32) == 7,
                  "EMERALD_BONUS_TURN_DELAY must have one entry per tier (F..S)");
    static_assert(EMERALD_BONUS_TURN_DELAY[0] == 6 && EMERALD_BONUS_TURN_DELAY[6] == 0,
                  "EMERALD_BONUS_TURN_DELAY endpoints drifted from 6..0");

    static_assert(sizeof(STONE_BASE_PERCENT) / sizeof(float) == 7,
                  "STONE_BASE_PERCENT must have one entry per tier (F..S)");
    static_assert(sizeof(STAT_CRYSTAL_BUFF_PERCENT) / sizeof(float) == 7,
                  "STAT_CRYSTAL_BUFF_PERCENT must have one entry per tier (F..S)");
    static_assert(sizeof(ATTACHMENT_SLOTS) / sizeof(int32) == 7,
                  "ATTACHMENT_SLOTS must have one entry per tier (F..S)");
    static_assert(sizeof(DURABILITY_STONE_BONUS) / sizeof(int32) == 7,
                  "DURABILITY_STONE_BONUS must have one entry per tier (F..S)");

    static_assert(STONE_BASE_PERCENT[0] == 3.0f && STONE_BASE_PERCENT[6] == 15.0f,
                  "STONE_BASE_PERCENT endpoints drifted from 3..15");
    static_assert(STAT_CRYSTAL_BUFF_PERCENT[0] == 6.0f && STAT_CRYSTAL_BUFF_PERCENT[6] == 30.0f,
                  "STAT_CRYSTAL_BUFF_PERCENT endpoints drifted from 6..30");
    static_assert(ATTACHMENT_SLOTS[0] == 1 && ATTACHMENT_SLOTS[6] == 6,
                  "ATTACHMENT_SLOTS endpoints drifted from 1..6");
    static_assert(DURABILITY_STONE_BONUS[0] == 8 && DURABILITY_STONE_BONUS[6] == 50,
                  "DURABILITY_STONE_BONUS endpoints drifted from 8..50");
}
