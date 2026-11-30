// D-030, D-051, D-055

#pragma once

#include "CoreMinimal.h"
#include "TurnSpan.generated.h"

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FTurnSpan
{
	GENERATED_BODY()

	/** Holder turns still to count before the span ends. */
	UPROPERTY(BlueprintReadOnly, Category = "Duration")
	int32 TurnsLeft = 0;

	static FTurnSpan OfHolderTurns(int32 Turns)
	{
		FTurnSpan Span;
		Span.TurnsLeft = FMath::Max(0, Turns);
		return Span;
	}

	bool EndsAtHolderTurnStart() const
	{
		return TurnsLeft <= 0;
	}

	void CountHolderTurn()
	{
		TurnsLeft = FMath::Max(0, TurnsLeft - 1);
	}

	FString GetDebugString() const
	{
		return FString::Printf(TEXT("%d holder turn(s) left"), TurnsLeft);
	}
};
