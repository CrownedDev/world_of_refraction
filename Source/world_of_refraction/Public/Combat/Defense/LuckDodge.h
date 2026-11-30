// D-085

#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatConstants.h"
#include "Combat/Defense/EDefenseDirection.h"

namespace LuckDodge
{
	// TODO: tune the curve (Q-169).
	inline float Chance(float LuckNorm)
	{
		return FMath::Clamp(LuckNorm * CombatConstants::LUCK_DODGE_MAX, 0.0f, CombatConstants::LUCK_DODGE_MAX);
	}

	inline bool Rolls(float LuckNorm, float Roll)
	{
		return Roll < Chance(LuckNorm);
	}

	inline EDefenseDirection Direction(int32 ImpactIndex)
	{
		return ImpactIndex % 2 == 0 ? EDefenseDirection::Right : EDefenseDirection::Left;
	}
}
