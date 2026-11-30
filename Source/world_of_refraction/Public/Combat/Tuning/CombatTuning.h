// Q-146

#pragma once

#include "CoreMinimal.h"

enum class ECombatLadder : uint8
{
	TierPower,
	TierGapDamage,
	TierGapCost,
	RequirementGap,
	ScalingGrade,
	PillarCurve,
	WeaponReferencePower,
	WeaponRequirementByTier,
	EnemyRankHealth,
	// D-102
	LevelDropChance,
	MiniBossLevels,
};

namespace WoRTuning
{
	WORLD_OF_REFRACTION_API float GetLadderValue(ECombatLadder Ladder, int32 Key, float CodeValue);
}
