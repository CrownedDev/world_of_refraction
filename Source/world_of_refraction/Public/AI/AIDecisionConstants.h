// D-136

#pragma once

#include "CoreMinimal.h"
#include "AI/EAIDifficulty.h"

namespace AIConstants
{

    // D-044, Q-071
    // OBSOLETE (B-346): an AI-played party member plays at its AI seat's setting (default Medium, Q-21-audit); nothing reads this.
    constexpr EAIDifficulty ALLY_AI_DIFFICULTY = EAIDifficulty::Hard;

    constexpr int32 KILL_POTENTIAL_SCORE = 2000;
    constexpr float HP_MISSING_WEIGHT = 500.0f;
    constexpr float THREAT_WEIGHT = 2.0f;

    constexpr float STATUS_SCORE_WEIGHT = 0.3f;

    constexpr float STATUS_SCORE_TRIGGER = 50.0f;
    constexpr float STATUS_SCORE_CONTRIBUTE = 12.0f;
    constexpr float STATUS_SCORE_REDUNDANT = 5.0f;

    constexpr float RAW_DAMAGE_THREAT_MULT = 2.0f;
    constexpr float STATUS_MULTIPLIER_THREAT_MULT = 1.5f;
    constexpr float SPELL_POWER_THREAT_MULT = 2.0f;

    // S-2: the next actor starts within about 0.5-1 s of the hand-over (Expedition 33's pace); harder still answers faster.
    constexpr float EASY_THINK_MIN = 0.6f;
    constexpr float EASY_THINK_MAX = 0.9f;

    constexpr float MEDIUM_THINK_MIN = 0.45f;
    constexpr float MEDIUM_THINK_MAX = 0.7f;

    constexpr float HARD_THINK_MIN = 0.3f;
    constexpr float HARD_THINK_MAX = 0.5f;

    constexpr float EXPERT_THINK_MIN = 0.2f;
    constexpr float EXPERT_THINK_MAX = 0.3f;

    // Q-293c
    // TODO: tune in PIE.
    constexpr float EASY_DEFENSE_ATTEMPT = 0.30f;
    constexpr float MEDIUM_DEFENSE_ATTEMPT = 0.45f;
    constexpr float HARD_DEFENSE_ATTEMPT = 0.60f;
    constexpr float EXPERT_DEFENSE_ATTEMPT = 0.75f;

    constexpr float SURVIVAL_HP_THRESHOLD = 0.25f;
    constexpr float ENERGY_CONSERVATION_THRESHOLD = 0.50f;
    constexpr float ENERGY_ABUNDANT_THRESHOLD = 0.70f;

    constexpr float HARD_PARRY_CHANCE = 0.25f;
    constexpr float EXPERT_PARRY_CHANCE = 0.5f;

    constexpr float EASY_DELTA_BAND_MULT = 2.6f;
    constexpr float MEDIUM_DELTA_BAND_MULT = 1.9f;
    constexpr float HARD_DELTA_BAND_MULT = 1.3f;
    constexpr float EXPERT_DELTA_BAND_MULT = 0.8f;

    constexpr float DEFENSE_DELTA_JITTER_FRAC = 0.25f;

    constexpr float STATUS_BAR_NEAR_TRIGGER_THRESHOLD = 0.70f;

    constexpr float HARDEXPERT_HEAL_HP_THRESHOLD = 0.4f;
    constexpr float EASYMED_HEAL_HP_THRESHOLD = 0.25f;

    constexpr float LAST_STAND_HP_THRESHOLD = 0.45f;

    // Do NOT reuse KILL_POTENTIAL_SCORE (=2000) here — that is target-SELECTION scale and would dominate the action argmax.

    constexpr float KILL_SECURE_FACTOR = 1.0f;

    constexpr float FREE_ACTION_FACTOR = 1.0f;

    constexpr int32 EMERALD_EXPOSURE_LOOKAHEAD = 10;

    constexpr float STARVE_MARGIN = 1.3f;

    constexpr float DELAY_DECAY = 0.15f;

    // S-108 (Q-S108): a support enemy heals the most-hurt ally at or under this share of its max HP.
    constexpr float ALLY_HEAL_HP_THRESHOLD = 0.5f;
    // S-108: an ally buff is recast only when the ally's copy has this many turns or fewer left.
    // S-108b: 0 (was 1). A buff ticks at the end of the turn it is cast, so a 2-turn Rally had 1 left on the caster's next
    // turn and was recast every turn; any turn left now counts as held.
    constexpr int32 ALLY_BUFF_REFRESH_TURNS_LEFT = 0;
    // S-142: a buff cast rests its caster's buffs at least this many own turns (a permanent buff, Duration 0, still rests one).
    constexpr int32 MIN_BUFF_REST_TURNS = 1;
    // S-108: Medium and up roll by score among the skills within this share of the top score.
    constexpr float NEAR_BEST_SCORE_SHARE = 0.15f;

    // Do NOT set a fabricated value — keep 0 until a real regen mechanic lands.
    constexpr int32 ESTIMATED_EP_REGEN_PER_TURN = 0;
}