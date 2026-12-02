// D-006, D-048, D-094, D-159, Q-073, D-103
// TODO: tune.

#pragma once

#include "CoreMinimal.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Trial/TrialGate.h"

class UWorld;
struct FAttachedEvolution;

struct WORLD_OF_REFRACTION_API FRunPayout
{
	// D-159
	int32 HubGold = 0;
	int32 GearEssence = 0;
	int32 SkillEssence = 0;

	FRunPayout &operator+=(const FRunPayout &Other)
	{
		HubGold += Other.HubGold;
		GearEssence += Other.GearEssence;
		SkillEssence += Other.SkillEssence;
		return *this;
	}
	bool IsEmpty() const { return HubGold <= 0 && GearEssence <= 0 && SkillEssence <= 0; }
	// D-235
	int32 GetDormantEssence() const { return GearEssence + SkillEssence; }
};

namespace RunRewards
{
	constexpr float BASE_PAYOUT_MULTIPLIER = 1.0f;

	// Q-096
	// TODO: tune.
	constexpr float MAX_PAYOUT_MULTIPLIER = 2.0f;

	WORLD_OF_REFRACTION_API float SumPayoutBonusPercent(const TArray<FAttachedEvolution> &Attached);

	// Q-096
	WORLD_OF_REFRACTION_API float PayoutMultiplierForBonus(float BonusPercent);

	// Q-187
	// TODO: tune.
	constexpr float LEAVE_EARLY_SHARE = 0.5f;

	// D-189, Q-451
	constexpr float WIPED_OUT_SHARE = 0.25f;

	// D-048
	WORLD_OF_REFRACTION_API int32 WinRunPrisms(EEncounterRank Rank, ETrialDifficulty Difficulty);

	// D-094
	WORLD_OF_REFRACTION_API FRunPayout FightTally(EEncounterRank Rank);

	// D-094
	WORLD_OF_REFRACTION_API FRunPayout ChestTally();

	WORLD_OF_REFRACTION_API FRunPayout ScalePayout(const FRunPayout &Tally, ETrialDifficulty Difficulty, bool bBossBeaten, float Multiplier);

	WORLD_OF_REFRACTION_API int32 PayWinToPlayers(UWorld *World, int32 Amount);

	// S-32: the Void Market's Starting Prisms, run Prisms (Gold) to each player's wallet as a run starts
	WORLD_OF_REFRACTION_API int32 PayRunStartToPlayers(UWorld *World, int32 Amount);

	// D-103
	WORLD_OF_REFRACTION_API int32 PayRunEndToPlayers(UWorld *World, const FRunPayout &Payout);

	WORLD_OF_REFRACTION_API FString GetPayoutString(const FRunPayout &Payout);
}
