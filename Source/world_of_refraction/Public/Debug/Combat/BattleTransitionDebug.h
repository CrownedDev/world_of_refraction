// D-212

#pragma once

#include "CoreMinimal.h"

class UBattleTransitionData;
class UBattleTransitionSubsystem;
class UWorld;

namespace WoRBattleTransitionDebug
{
	WORLD_OF_REFRACTION_API FString GetStateString(const UBattleTransitionSubsystem *Transition);

	WORLD_OF_REFRACTION_API FString GetDataString(const UBattleTransitionData &Data);

	WORLD_OF_REFRACTION_API void PlayPreview(const TArray<FString> &Args, UWorld *World);

	WORLD_OF_REFRACTION_API void PrintState(UWorld *World);
}
