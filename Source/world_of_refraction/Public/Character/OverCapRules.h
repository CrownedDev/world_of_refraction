// D-157, Q-157, D-118

#pragma once

#include "CoreMinimal.h"

namespace OverCapRules
{
	// Q-157
	constexpr int32 MAX_PER_PILLAR = 3;

	// Q-157
	// TODO: tune.
	constexpr float BONUS_PER_POINT = 0.05f;

	inline float ScaleFor(int32 OverCapPoints)
	{
		return 1.0f + BONUS_PER_POINT * FMath::Clamp(OverCapPoints, 0, MAX_PER_PILLAR);
	}
}
