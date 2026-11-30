// D-091, Q-224

#pragma once

#include "CoreMinimal.h"
#include "Combat/Encounter/EEncounterRank.h"

namespace FleeRules
{
	constexpr float GOLD_LOSS_SHARE = 0.10f; // TODO: tune (Q-176)

	inline bool CanFleeRank(EEncounterRank Rank)
	{
		return Rank == EEncounterRank::Normal || Rank == EEncounterRank::Elite;
	}

	inline int32 GoldLost(int32 Gold)
	{
		return Gold > 0 ? FMath::FloorToInt(Gold * GOLD_LOSS_SHARE) : 0;
	}
}
