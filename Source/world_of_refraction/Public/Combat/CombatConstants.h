// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

// Do NOT add game-type dependencies (e.g.

namespace CombatConstants
{
    constexpr const TCHAR *WARP_TARGET_NAME = TEXT("WarpTarget");

    constexpr float DEFAULT_SPELL_SIZE = 1.0f;
    constexpr float DEFAULT_SPELL_HITBOX_RATIO = 0.8f;

    constexpr float WORLD_MIND_SCALING_BONUS = 0.07f;
    constexpr float WORLD_BODY_SCALING_BONUS = 0.07f;
    constexpr float WORLD_SPIRIT_SCALING_BONUS = 0.07f;

    constexpr int32 WORLDSTAT_KILL_DIVISOR = 30;

    constexpr int32 EQUIPMENT_BONUS_MAX = 21;
    constexpr int32 CRYSTAL_BONUS_MIN   = -21;
    constexpr int32 CRYSTAL_BONUS_MAX   = 21;
    constexpr float PILLAR_MODIFIER_MIN = -15.0f;
    constexpr float PILLAR_MODIFIER_MAX = 15.0f;

    constexpr int32 FIXED_SUBSTAT_BUDGET = 20;

    constexpr int32 SUBSTAT_BUDGET_F = 6;
    constexpr int32 SUBSTAT_BUDGET_E = 10;
    constexpr int32 SUBSTAT_BUDGET_D = 15;
    constexpr int32 SUBSTAT_BUDGET_C = 21;
    constexpr int32 SUBSTAT_BUDGET_B = 28;
    constexpr int32 SUBSTAT_BUDGET_A = 36;
    constexpr int32 SUBSTAT_BUDGET_S = 45;

    constexpr float PILLAR_BUDGET_F = 3.0f;
    constexpr float PILLAR_BUDGET_E = 5.0f;
    constexpr float PILLAR_BUDGET_D = 8.0f;
    constexpr float PILLAR_BUDGET_C = 12.0f;
    constexpr float PILLAR_BUDGET_B = 18.0f;
    constexpr float PILLAR_BUDGET_A = 25.0f;
    constexpr float PILLAR_BUDGET_S = 33.0f;

    constexpr float SUBSTAT_CAP_FRACTION = 0.40f;
    constexpr float PILLAR_CAP_FRACTION  = 0.40f;

    // Q-358b
    constexpr int32 RESISTANCE_BUDGET_F = 8;
    constexpr int32 RESISTANCE_BUDGET_E = 12;
    constexpr int32 RESISTANCE_BUDGET_D = 16;
    constexpr int32 RESISTANCE_BUDGET_C = 20;
    constexpr int32 RESISTANCE_BUDGET_B = 25;
    constexpr int32 RESISTANCE_BUDGET_A = 30;
    constexpr int32 RESISTANCE_BUDGET_S = 36;

    constexpr int32 RESISTANCE_CATEGORY_CAP = 10;

    constexpr float RESISTANCE_BONUS_MIN = -15.0f;
    constexpr float RESISTANCE_BONUS_MAX = 15.0f;

    constexpr int32 POOL_OVERRIDE_USE_TIER = 0;

    constexpr float MAX_STAT_POINTS = 93.0f;
    constexpr float WORLD_MAX_MULT = 1.0f + 7.0f * WORLD_BODY_SCALING_BONUS;
    constexpr float STAT_DERIVE_DENOM = MAX_STAT_POINTS * WORLD_MAX_MULT;

    constexpr float STAT_MULT_BASE = 1.0f;
    constexpr float STAT_MULT_CAP  = 1.5f;
    constexpr float STAT_MULT_PER_POINT = (STAT_MULT_CAP - STAT_MULT_BASE) / STAT_DERIVE_DENOM;

    constexpr float UNIVERSAL_STAT_CAP = 0.5f;
    constexpr float PCT_STAT_PER_POINT = (UNIVERSAL_STAT_CAP - 0.0f) / STAT_DERIVE_DENOM;

    constexpr float EFFICIENCY_PER_POINT = PCT_STAT_PER_POINT;
    constexpr float EFFICIENCY_MAX = 0.50f;
    constexpr float EFFICIENCY_GEAR_CEILING = 0.90f;
    constexpr float EFFICIENCY_RING_BREAK_PER_POINT = PCT_STAT_PER_POINT;
    constexpr float EFFICIENCY_RING_BREAK_MAX = 0.50f;

    constexpr float STATUS_MULTIPLIER_PER_POINT = STAT_MULT_PER_POINT;

    constexpr float SPELL_DAMAGE_PER_POINT = STAT_MULT_PER_POINT;

    constexpr float CRIT_CHANCE_BASE = 0.05f;
    constexpr float CRIT_CHANCE_LUCK_BONUS = 0.45f;
    constexpr float GAMBLE_BUFF_LUCK_BONUS = 0.45f;
    // D-034
    constexpr float CRIT_DMG_BASE = 1.25f;
    constexpr float CRIT_DAMAGE_STAT_CAP = 1.5f;
    // Q-224b
    constexpr float CRIT_DAMAGE_PER_POINT = (CRIT_DAMAGE_STAT_CAP - CRIT_DMG_BASE) / STAT_DERIVE_DENOM;
    constexpr float CRIT_DAMAGE_GEAR_CEILING = 2.5f;

    // ED-17
    constexpr float DAMAGE_TAKEN_DOWN_CAP_PERCENT = 90.0f;

    // S-79 (Q-S79c): a Boss-rank enemy's hits on one target in one turn take at most this share of its max HP
    constexpr float BOSS_TURN_DAMAGE_CAP_SHARE = 0.6f;
    // S-79 (Q-S79d): one heal on a Boss-rank enemy restores at most this share of its max HP
    constexpr float BOSS_HEAL_CAP_SHARE = 0.15f;

    // ET-20, Q-S9: Defend halves damage taken until the defender's next turn
    constexpr int32 DEFEND_EFFECT_ID = 9999;
    constexpr float DEFEND_DAMAGE_TAKEN_DOWN_PERCENT = 50.0f;
    constexpr int32 DEFEND_TURNS = 1;

    constexpr float SPELL_SPEED_BASE = 1.0f;
    constexpr float SPELL_SPEED_PER_POINT = STAT_MULT_PER_POINT;

    constexpr float DEFENSE_PER_POINT = PCT_STAT_PER_POINT;

    // Q-218
    constexpr float DEFENSE_REDUCTION_CEILING = 0.75f;

    constexpr float ANIMATION_SPEED_BASE = 1.0f;
    constexpr float ANIMATION_SPEED_PER_POINT = STAT_MULT_PER_POINT;

    constexpr float RAW_DAMAGE_PER_POINT = STAT_MULT_PER_POINT;

    constexpr int32 AUGMENT_STONE_CONSUMABLE_DURATION = 3;

    constexpr float MAX_HEALTH_BASE = 100.0f;
    constexpr float MAX_HEALTH_CAP  = 1000.0f;
    constexpr float MAX_HEALTH_PER_POINT = (MAX_HEALTH_CAP - MAX_HEALTH_BASE) / STAT_DERIVE_DENOM;
    constexpr float GEAR_MAX_HEALTH_PER_POINT = 3.0f;

    constexpr float WINDOW_CAP_SECONDS = 0.25f;
    constexpr float REFLEX_WINDOW_PER_POINT = (WINDOW_CAP_SECONDS - 0.0f) / STAT_DERIVE_DENOM;

    constexpr float WINDOW_PER_SPEED_POINT = REFLEX_WINDOW_PER_POINT;
    constexpr float MINIMUM_DEFENSE_WINDOW = 0.1f;
    constexpr float WINDOW_GEAR_CEILING_SECONDS = 0.5f;

    constexpr float DEFENSE_DIFFICULTY_EASY   = 1.0f;
    constexpr float DEFENSE_DIFFICULTY_MEDIUM = 0.7f;
    constexpr float DEFENSE_DIFFICULTY_HARD   = 0.4f;
    constexpr float DEFENSE_DIFFICULTY_IMPOSSIBLE = 0.1f;
    constexpr float IMPOSSIBLE_WINDOW_FLOOR = 0.04f;

    // S-136 (Q-S136b): never reached in play (impacts are judged as they land; AI presses sit at or before them); ED-35.
    constexpr float DEFENSE_AFTER_GRACE_SECONDS = 0.15f;
    // S-118: a press this long after an undefended impact is shown as Too late (the hit still landed). TODO: tune in PIE.
    constexpr float DEFENSE_TOO_LATE_SECONDS = 0.15f;

    constexpr float MAX_ENERGY_BASE = 50.0f;
    constexpr float MAX_ENERGY_CAP  = 1000.0f;
    constexpr float MAX_ENERGY_PER_POINT = (MAX_ENERGY_CAP - MAX_ENERGY_BASE) / STAT_DERIVE_DENOM;
    constexpr float GEAR_MAX_ENERGY_PER_POINT = 3.5f;

    constexpr float RESISTANCE_PER_POINT = PCT_STAT_PER_POINT;
    // Do not "tune" this down — it is a hard ceiling, not a knob.
    constexpr float RESISTANCE_MAX = 1.0f;
    constexpr float RESISTANCE_MIN = -1.0f;

    constexpr float TURN_SPEED_BASE = 10.0f;
    constexpr float TURN_SPEED_CAP  = 15.0f;
    constexpr float TURN_SPEED_PER_POINT = (TURN_SPEED_CAP - TURN_SPEED_BASE) / STAT_DERIVE_DENOM;
    constexpr float TURN_SPEED_GEAR_CEILING = 20.0f;
    constexpr float TURN_SPEED_FLOOR = 1.0f;

    constexpr float LUCK_PER_POINT = PCT_STAT_PER_POINT;
    constexpr float LUCK_RAW_MAX = 0.50f;
    constexpr float LUCK_GEAR_CEILING = 2.0f;

    constexpr float LUCK_DODGE_MAX = 0.15f;  // D-085
    constexpr float LUCK_BREAK_SKIP_MAX = 0.50f;
    constexpr float LUCK_DROP_CHANCE_MAX = 1.00f;
    constexpr float LUCK_DROP_QUALITY_MAX = 1.00f;
    // TODO: LUCK_DROP_CHANCE_MAX / LUCK_DROP_QUALITY_MAX have no consumer code yet.

    constexpr float TURN_SPEED_THRESHOLD_DOUBLE = 15.0f;
    constexpr int32 MAX_TURN_RATIO = 2;

    constexpr int32 TURN_BELT_HORIZON = 16;

    constexpr float REQUIREMENT_PENALTY_SCALE = 0.10f;
    constexpr float REQUIREMENT_PENALTY_MAX = 0.6f;

    constexpr float INFUSION_ENERGY_MULTIPLIER = 1.5f;
    constexpr int32 BASE_STATUS_BUILDUP_PER_HIT = 5;

    constexpr float BLOCK_BUILDUP_MULTIPLIER = 0.5f;
    constexpr float PARRY_BUILDUP_MULTIPLIER = 0.0f;  // Q-168b

    // D-089
    // TODO: tune
    constexpr float TURN_START_EP_SHARE_OF_MAX = 0.10f;
    // D-292: a Refractor's (Caster) refill; its spells are its only actions. TODO: tune
    constexpr float REFRACTOR_TURN_START_EP_SHARE_OF_MAX = 0.20f;
    constexpr int32 TURN_START_EP_MIN = 1;

    constexpr float STATUS_EFFECT_THRESHOLD = 100.0f;

    // D-030, D-090, D-051
    constexpr int32 STATUS_CAP_TURNS = 1;
    // TODO: tune — Fire / Slash break (Burn / Bleed): one tick of this share of the holder's max HP (SB-19, D-090).
    constexpr float BURN_BREAK_MAX_HP_FRACTION = 0.08f;
    // TODO: tune — Earth / Pierce break: defence down, percent (SB-20, D-090).
    constexpr float EARTH_BREAK_DEFENSE_DOWN_PERCENT = 30.0f;
    // TODO: tune — Reality break: instant damage, share of the holder's max HP; it can kill (SB-28).
    constexpr float REALITY_BREAK_MAX_HP_FRACTION = 0.25f;
    // TODO: tune — Water break: Spell Speed slow, percent (D-090; B-170d: Spell Speed only, SB-22).
    constexpr float WATER_BREAK_SPEED_SLOW_PERCENT = 30.0f;
    // TODO: tune — Ice break (B-064a, D-090: a heavier Water): Action Speed and Spell Speed slow, percent, as Water's.
    constexpr float ICE_BREAK_SPEED_SLOW_PERCENT = 30.0f;
    // TODO: tune — Ice break: damage dealt once on landing, share of the holder's max HP; it can kill, as Reality's (Q-064a).
    constexpr float ICE_BREAK_DAMAGE_MAX_HP_FRACTION = 0.10f;
    // Q-170e
    // TODO: tune — Ice break: actions removed at once from the holder's bank (never below 0).
    constexpr int32 ICE_BREAK_ACTIONS_LOST = 1;
    // TODO: tune — Wind break: actions removed at the holder's next turn start (D-090's placeholder -1).
    constexpr int32 WIND_BREAK_ACTIONS_LOST = 1;
    // TODO: tune — Wind break: Action Speed slow, percent; starts at Water's (Q-170e).
    constexpr float WIND_BREAK_ACTION_SPEED_SLOW_PERCENT = WATER_BREAK_SPEED_SLOW_PERCENT;
    // TODO: tune — Broken Darkness break: EP drained at the holder's turn start, fraction of max EP.
    constexpr float BD_BREAK_EP_DRAIN_FRACTION = 0.25f;
    // TODO: tune — Light break: crit chance down, percent; 100 = no crits while it lasts (D-030).
    constexpr float LIGHT_BREAK_CRIT_CHANCE_DOWN_PERCENT = 100.0f;
    // TODO: tune — Silenced (Darkness break): share of max EP sealed while it lasts (D-038).
    constexpr float SILENCE_SEALED_EP_FRACTION = 0.5f;

    constexpr float DOUBLE_HIT_DAMAGE_FRACTION = 0.5f;

    constexpr float STATUS_DECAY_RATE = 0.25f;
    constexpr int32 STATUS_DECAY_FULL_RESET_TURNS = 3;

    constexpr float STAT_PERCENT_DIVISOR = 100.0f;

    constexpr float SKILL_EFFECT_COST_MULT_MIN = 0.1f;
    constexpr float SKILL_EFFECT_COST_MULT_MAX = 2.0f;

    // D-086
    constexpr float IGNORE_DEFENSE_FLAG_VALUE = 1.0f;

    constexpr float STAT_MODIFIER_MIN = 0.0f;
    constexpr float STAT_MODIFIER_MAX = 2.0f;

    constexpr float OVERLOAD_YELLOW_THRESHOLD = 1.00f;
    constexpr float OVERLOAD_ORANGE_THRESHOLD = 1.10f;
    constexpr float OVERLOAD_RED_THRESHOLD    = 1.20f;
}