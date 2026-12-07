
#pragma once

namespace CombatGridConstants
{
    
    constexpr int32 GRID_ROWS = 3;
    
    // D-124
    // OBSOLETE as a column (B-342, D-134).
    constexpr int32 GRID_COLUMNS = 3;

    // OBSOLETE (B-342, D-134; delete in the D-124 sweep): positions per team (3x3 cells).
    constexpr int32 POSITIONS_PER_TEAM = GRID_ROWS * GRID_COLUMNS;
    
    constexpr int32 MAX_TEAM_SIZE = 3;
    
    // D-134, Q-342

    constexpr float FRONT_ROW_DAMAGE_DEALT_MULTIPLIER = 1.20f; // TODO: tune

    constexpr float FRONT_ROW_DAMAGE_TAKEN_MULTIPLIER = 1.20f; // TODO: tune

    constexpr float BACK_ROW_DAMAGE_DEALT_MULTIPLIER = 0.80f; // TODO: tune

    constexpr float BACK_ROW_DAMAGE_TAKEN_MULTIPLIER = 0.80f; // TODO: tune

    constexpr float MIDDLE_ROW_MULTIPLIER = 1.00f;

    constexpr float FRONT_ROW_DAMAGE_MODIFIER = FRONT_ROW_DAMAGE_DEALT_MULTIPLIER;

    constexpr float FRONT_ROW_DEFENSE_MODIFIER = MIDDLE_ROW_MULTIPLIER / FRONT_ROW_DAMAGE_TAKEN_MULTIPLIER;

    constexpr float MIDDLE_ROW_DAMAGE_MODIFIER = MIDDLE_ROW_MULTIPLIER;

    constexpr float MIDDLE_ROW_DEFENSE_MODIFIER = MIDDLE_ROW_MULTIPLIER;

    constexpr float BACK_ROW_DAMAGE_MODIFIER = BACK_ROW_DAMAGE_DEALT_MULTIPLIER;

    constexpr float BACK_ROW_DEFENSE_MODIFIER = MIDDLE_ROW_MULTIPLIER / BACK_ROW_DAMAGE_TAKEN_MULTIPLIER;
    
    constexpr float CELL_SPACING = 200.0f;
    
    constexpr float TEAM_SEPARATION = 800.0f;

    /** S-117 (Crown, after E33's turn screen): the enemy team's cells are turned this far around the arena centre, toward the
     *  party's left, so the group stands off to the side of the hero instead of straight in line behind them. TODO: tune in PIE. */
    constexpr float ENEMY_GRID_YAW_DEGREES = 15.0f;

    /** An enemy faces back along its turned line (yaw 180 less the turn), toward the party. */
    constexpr float ENEMY_FACING_YAW_DEGREES = 180.0f - ENEMY_GRID_YAW_DEGREES;
    
    constexpr float CHARACTER_HEIGHT_OFFSET = 0.0f;
}
