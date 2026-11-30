// Q-187e

#pragma once

#include "CoreMinimal.h"
#include "ReviveVote.generated.h"

UENUM(BlueprintType)
enum class EReviveVoteResult : uint8
{
	None = 0,
	Pending = 1,
	Passed = 2,
	Failed = 3
};

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FReviveVote
{
	GENERATED_BODY()

	/** A vote is running. */
	UPROPERTY(BlueprintReadOnly, Category = "Revive Vote")
	bool bOpen = false;

	/** APlayerState::GetPlayerId of every voter (outside battle when it started, still outside battle). */
	UPROPERTY(BlueprintReadOnly, Category = "Revive Vote")
	TArray<int32> VoterIds;

	/** The voters who said yes (the starter's start is one). */
	UPROPERTY(BlueprintReadOnly, Category = "Revive Vote")
	TArray<int32> YesIds;

	/** Server time (seconds) when it times out and fails. */
	UPROPERTY(BlueprintReadOnly, Category = "Revive Vote")
	double Deadline = 0.0;

	/** The last vote's outcome (for the menus once it closed). */
	UPROPERTY(BlueprintReadOnly, Category = "Revive Vote")
	EReviveVoteResult LastResult = EReviveVoteResult::None;
};

namespace ReviveVote
{
	// TODO: tune in PIE.
	constexpr double TIMEOUT_SECONDS = 30.0;

	WORLD_OF_REFRACTION_API TArray<int32> SelectVoters(const TArray<int32> &PlayerIds, TFunctionRef<bool(int32)> IsInBattle);

	WORLD_OF_REFRACTION_API EReviveVoteResult Start(FReviveVote &Vote, int32 StarterId, const TArray<int32> &Voters, double Now);

	WORLD_OF_REFRACTION_API EReviveVoteResult Answer(FReviveVote &Vote, int32 PlayerId, bool bYes);

	WORLD_OF_REFRACTION_API EReviveVoteResult DropVoter(FReviveVote &Vote, int32 PlayerId);

	WORLD_OF_REFRACTION_API EReviveVoteResult CheckTimeout(FReviveVote &Vote, double Now);

	WORLD_OF_REFRACTION_API bool IsWaitingFor(const FReviveVote &Vote, int32 PlayerId);

	WORLD_OF_REFRACTION_API const TCHAR *ResultName(EReviveVoteResult Result);

	WORLD_OF_REFRACTION_API FString GetVoteString(const FReviveVote &Vote, double Now);

	enum class ELine : uint8
	{
		AlreadyWaits,
		Ask,
		Failed,
		Waits,
		Passed,
		RefusedLate,
		Refused
	};

	// Q-450, D-187
	WORLD_OF_REFRACTION_API FText MakeLine(ELine Line, const FText &OpponentName, const FText &Starter = FText::GetEmpty());
}
