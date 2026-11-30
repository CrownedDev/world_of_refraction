// StatConstants.h
// Centralized constants for World of Refraction stat systems

#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatConstants.h"

namespace StatConstants
{

    constexpr int32 MIN_WORLD_STAT_LEVEL = 0;
    constexpr int32 MAX_WORLD_STAT_LEVEL = 7;

    // OBSOLETE (B-330, D-123; delete in the D-124 sweep): the 3-points-per-level sub-stat pool.
    constexpr int32 POINTS_PER_WORLD_STAT_LEVEL = 3;

    // OBSOLETE (B-330, D-123; delete in the D-124 sweep): max substat points per pillar from the pool (7 × 3 = 21)
    constexpr int32 MAX_SUBSTAT_POINTS_PER_PILLAR = MAX_WORLD_STAT_LEVEL * POINTS_PER_WORLD_STAT_LEVEL;

    // OBSOLETE (B-330, D-123; delete in the D-124 sweep): the pool's starting points (GetTotalPool / caliber).
    constexpr int32 INITIAL_STAT_BUDGET = 30;

    // D-123, Q-330
    constexpr int32 MAX_AUTHORED_SUBSTAT_POINTS = 93;
    static_assert(MAX_AUTHORED_SUBSTAT_POINTS == static_cast<int32>(CombatConstants::MAX_STAT_POINTS),
                  "The authored sub-stat ceiling must match the per-point maths' reference (Q-330)");

    constexpr float MOVEMENT_SPEED_MIN_MULTIPLIER = 1.0f;
    constexpr float MOVEMENT_SPEED_MAX_MULTIPLIER = 2.1f;

    constexpr float MAX_REQUIREMENT_PENALTY = 0.60f;
    constexpr float PENALTY_MULTIPLIER = 0.10f;

    constexpr int32 E_RANK_THRESHOLD = 1;
    constexpr int32 D_RANK_THRESHOLD = 2;
    constexpr int32 C_RANK_THRESHOLD = 3;
    constexpr int32 B_RANK_THRESHOLD = 5;
    constexpr int32 A_RANK_THRESHOLD = 6;
    constexpr int32 S_RANK_THRESHOLD = 7;
}