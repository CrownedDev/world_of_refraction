// D-084, D-087

#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatConstants.h"
#include "Combat/Defense/EDefenseType.h"

namespace GuardRules
{
	inline EDefenseType Normalize(EDefenseType Type)
	{
		return Type == EDefenseType::Parry ? EDefenseType::Block : Type;
	}

	inline bool IsGuard(EDefenseType Type)
	{
		return Normalize(Type) == EDefenseType::Block;
	}

	inline bool IsPerfectGuard(EDefenseType Type, bool bPerfect)
	{
		return IsGuard(Type) && bPerfect;
	}

	// OBSOLETE (B-202, Q-182 changed by Crown): no caller; every Guard keeps the block montage and a Perfect Guard is shown by PlaysPerfectGuardFeedback.
	inline EDefenseType ImpactAnimationOverride(EDefenseType Type, bool bSuccess, bool bPerfect)
	{
		return (bSuccess && IsPerfectGuard(Type, bPerfect)) ? EDefenseType::Parry : EDefenseType::None;
	}

	// Q-182
	inline bool PlaysPerfectGuardFeedback(EDefenseType Type, bool bSuccess, bool bPerfect)
	{
		return bSuccess && IsPerfectGuard(Type, bPerfect);
	}

	// D-161, Q-168
	inline bool StopsInterruptableHit(EDefenseType Type, bool bSuccess, bool bPerfect)
	{
		return bSuccess && IsPerfectGuard(Type, bPerfect);
	}

	inline float GuardBuildupMultiplier(bool bPerfect)
	{
		return bPerfect ? CombatConstants::PARRY_BUILDUP_MULTIPLIER : CombatConstants::BLOCK_BUILDUP_MULTIPLIER;
	}
}
