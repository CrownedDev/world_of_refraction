
#pragma once

#include "CoreMinimal.h"
#include "Character/StatConstants.h"
#include "Combat/Damage/TierPowerConstants.h"

namespace CombatBaseline
{
	constexpr int32 PILLAR_CURVE_MAX_LEVEL = StatConstants::MAX_WORLD_STAT_LEVEL;

	inline float CodePillarCurve(int32 Level)
	{
		const float Max = static_cast<float>(PILLAR_CURVE_MAX_LEVEL);
		const float Short = 1.0f - FMath::Clamp(static_cast<float>(Level), 0.0f, Max) / Max;
		return 1.0f - Short * Short;
	}

	constexpr int32 WEAPON_REFERENCE_POWER_F = 40;

	inline float CodeWeaponReferencePower(int32 TierIndex)
	{
		return WEAPON_REFERENCE_POWER_F * TierPowerScaling::CodeTierPower(TierIndex);
	}

	constexpr int32 WEAPON_REQUIREMENT_BY_TIER[7] = {0, 1, 2, 3, 5, 6, 7};
	static_assert(sizeof(WEAPON_REQUIREMENT_BY_TIER) / sizeof(WEAPON_REQUIREMENT_BY_TIER[0]) == 7,
				  "WEAPON_REQUIREMENT_BY_TIER must cover all 7 tiers (F..S).");
	static_assert(WEAPON_REQUIREMENT_BY_TIER[6] == PILLAR_CURVE_MAX_LEVEL, "An S weapon asks for a maxed pillar.");

	inline int32 CodeWeaponRequirement(int32 TierIndex)
	{
		return (TierIndex >= 0 && TierIndex < 7) ? WEAPON_REQUIREMENT_BY_TIER[TierIndex] : 0;
	}

	constexpr float ENEMY_RANK_HEALTH_NORMAL = 1.0f;
	// Q-293d; boss Q-S62, x0.6 by Q-S91 (6.0 -> 3.6)
	constexpr float ENEMY_RANK_HEALTH_MINIBOSS = 4.0f;
	constexpr float ENEMY_RANK_HEALTH_BOSS = 3.6f;
	constexpr float ENEMY_RANK_HEALTH_ELITE = 1.5f;
	constexpr int32 ENEMY_RANK_COUNT = 4;
	constexpr float ENEMY_RANK_HEALTH[ENEMY_RANK_COUNT] = {ENEMY_RANK_HEALTH_NORMAL, ENEMY_RANK_HEALTH_MINIBOSS,
														   ENEMY_RANK_HEALTH_BOSS, ENEMY_RANK_HEALTH_ELITE};

	inline float CodeEnemyRankHealth(int32 RankValue)
	{
		return (RankValue >= 0 && RankValue < ENEMY_RANK_COUNT) ? ENEMY_RANK_HEALTH[RankValue] : ENEMY_RANK_HEALTH_NORMAL;
	}

	// D-102, Q-223
	// TODO: tune with B-293c's nightly runs.
	constexpr int32 LEVEL_DROP_TIER_COUNT = 7;
	constexpr float LEVEL_DROP_CHANCE_BY_TIER[LEVEL_DROP_TIER_COUNT] = {0.10f, 0.12f, 0.15f, 0.18f, 0.22f, 0.26f, 0.30f};
	constexpr float LEVEL_DROP_ELITE_CHANCE_FACTOR = 2.0f;

	// TODO: tune.
	constexpr int32 MINIBOSS_LEVELS_BY_TIER[LEVEL_DROP_TIER_COUNT] = {1, 1, 1, 2, 2, 3, 3};

	inline float CodeLevelDropChance(int32 TierIndex)
	{
		return (TierIndex >= 0 && TierIndex < LEVEL_DROP_TIER_COUNT) ? LEVEL_DROP_CHANCE_BY_TIER[TierIndex] : 0.0f;
	}

	inline int32 CodeMiniBossLevels(int32 TierIndex)
	{
		return (TierIndex >= 0 && TierIndex < LEVEL_DROP_TIER_COUNT) ? MINIBOSS_LEVELS_BY_TIER[TierIndex] : 0;
	}
}
