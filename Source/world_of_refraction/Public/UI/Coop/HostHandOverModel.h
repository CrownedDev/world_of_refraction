// D-200, D-181, Q-459a

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"

enum class EHostHandOverStep : uint8;
class UWorld;

namespace WoRHostHandOverScreens
{
	constexpr int32 CARD_PIPS = 4;
}

struct FHostLostCard
{
	bool bShown = false;
	FText Title;
	FText HostLine;
	FText StatusLine;
	FText KeptLine;
	int32 LitPips = 0;
	bool bGaveUp = false;
	bool bCanStop = false;
};

struct FHandOverConfirm
{
	bool bCanHandOver = false;
	FText NextHost;
	FText Refusal;
};

namespace WoRHostHandOverScreens
{
	WORLD_OF_REFRACTION_API FHostLostCard BuildCard(EHostHandOverStep Step, bool bPlanned, bool bThisMachineHosts, int32 RejoinTries,
													bool bLeavePending = false);

	WORLD_OF_REFRACTION_API FHostLostCard BuildCard(UWorld *World);

	WORLD_OF_REFRACTION_API FHandOverConfirm BuildConfirm(ENetMode NetMode, int32 PlayersKnown, const FString &NextHostName);

	WORLD_OF_REFRACTION_API FHandOverConfirm BuildConfirm(UWorld *World);

	WORLD_OF_REFRACTION_API FText HandOver(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetCardString(UWorld *World);
}
