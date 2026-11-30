// Q-21
// OBSOLETE in part (B-360, D-150): this game has no unclaimed member in multiplayer, so UsesRotation and the rotation branch of GetCommander are no longer read (URunStateComponent::GetCommander applies D-150); they stay as the deckbuilder's rule (Q-360) until the D-124 sweep.

#pragma once

#include "CoreMinimal.h"
#include "AI/EAIDifficulty.h"

namespace SeatRules
{
	constexpr int32 AI_COMMANDER = INDEX_NONE;

	constexpr int32 UNCLAIMED = INDEX_NONE;

	inline bool UsesRotation(bool bAISeat, int32 ClaimedBy)
	{
		return !bAISeat && ClaimedBy == UNCLAIMED;
	}

	inline int32 GetCommander(bool bAISeat, int32 ClaimedBy, const TArray<int32> &SidePlayers, int32 RotationIndex)
	{
		if (bAISeat || SidePlayers.Num() == 0)
		{
			return AI_COMMANDER;
		}
		if (ClaimedBy != UNCLAIMED && SidePlayers.Contains(ClaimedBy))
		{
			return ClaimedBy;
		}
		return SidePlayers[FMath::Abs(RotationIndex) % SidePlayers.Num()];
	}

	inline FString GetCommanderString(int32 Commander)
	{
		return Commander == AI_COMMANDER ? FString(TEXT("AI")) : FString::Printf(TEXT("player %d"), Commander);
	}

	inline FString GetSeatString(bool bAISeat, EAIDifficulty Difficulty)
	{
		if (!bAISeat)
		{
			return TEXT("Player");
		}
		const UEnum *DifficultyEnum = StaticEnum<EAIDifficulty>();
		return FString::Printf(TEXT("AI seat, %s"), DifficultyEnum ? *DifficultyEnum->GetNameStringByValue(static_cast<int64>(Difficulty)) : TEXT("?"));
	}
}
