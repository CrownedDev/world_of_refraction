// D-154, Q-361b

#pragma once

#include "CoreMinimal.h"

class APlayerState;
class UCurrencyComponent;
class UWorld;

namespace MentorTokenRules
{
	// Q-361b
	constexpr int32 PER_COOP_RUN = 1;
	// Q-361b
	constexpr int32 PER_BOSS_TOGETHER = 1;
	// Q-361b
	constexpr int32 TEACH_COST_AT_F = 1;
	constexpr int32 TEACH_COST_PER_TIER = 1;
	constexpr int32 MIN_PLAYERS_TOGETHER = 2;
}

namespace WoRMentorTokens
{
	WORLD_OF_REFRACTION_API int32 GetTeachCost(const UObject *Skill);

	WORLD_OF_REFRACTION_API int32 CountPlayers(const UWorld *World);

	WORLD_OF_REFRACTION_API UCurrencyComponent *WalletOf(const APlayerState *Player);

	WORLD_OF_REFRACTION_API int32 PayPlayersTogether(UWorld *World, int32 Amount, const TCHAR *Why);

	WORLD_OF_REFRACTION_API FString GetStateString(const UWorld *World);
}
