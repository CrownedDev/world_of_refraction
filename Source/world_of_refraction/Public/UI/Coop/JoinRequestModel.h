// D-150, D-200

#pragma once

#include "CoreMinimal.h"

class UCharacterData;
class UWorld;

struct FJoinRequestSeatRow
{
	int32 Slot = INDEX_NONE;
	FText Name;
	FText Status;
};

struct FJoinRequestCard
{
	bool bShown = false;
	int32 PlayerId = INDEX_NONE;
	FText Title;
	FText WithLine;
	TArray<FJoinRequestSeatRow> Seats;
	FText ReplaceLine;
	FText Note;
	FText Hints;
};

namespace WoRJoinRequestCard
{
	WORLD_OF_REFRACTION_API FText GetSeatStatus(bool bHeld);

	WORLD_OF_REFRACTION_API FJoinRequestCard BuildCard(int32 PlayerId, const FString &PlayerName, const UCharacterData *Character,
													   TArray<FJoinRequestSeatRow> Seats, int32 MoreWaiting, bool bSeatOpen,
													   bool bInFight, bool bFocused);

	WORLD_OF_REFRACTION_API FJoinRequestCard BuildCard(UWorld *World, bool bFocused);

	WORLD_OF_REFRACTION_API FText Give(UWorld *World, int32 PlayerId, int32 Slot);

	WORLD_OF_REFRACTION_API FText Refuse(UWorld *World, int32 PlayerId);

	WORLD_OF_REFRACTION_API FString GetCardString(UWorld *World);
}
