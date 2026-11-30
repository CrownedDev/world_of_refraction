// D-191, D-192

#pragma once

#include "CoreMinimal.h"
#include "Trial/TrialGate.h"

class UGameInstance;
class UTrialData;
class UWorld;

struct FGateTrialRow
{
	FText Name;
	FText Line;
	bool bLocked = false;
};

struct FGateDifficultyCard
{
	FText Name;
	FText DamageLine;
	FText PayoutLine;
	bool bPaysMore = false;
};

struct FGateMember
{
	FText Name;
	FText ClassName;
	// D-191
	FText PlayedBy;
};

struct FGateScreenPage
{
	TArray<FText> Gates;
	TArray<FGateTrialRow> Trials;
	TArray<FGateDifficultyCard> Difficulties;
	TArray<FGateMember> Members;
	FText WipesLine;
	FText DifficultyNote;
	FText RunNote;
};

namespace WoRGateScreen
{
	WORLD_OF_REFRACTION_API TArray<UTrialData *> GatherGates();

	WORLD_OF_REFRACTION_API bool IsUnlocked(const UGameInstance *GameInstance, const FTrialVariation &Trial);

	WORLD_OF_REFRACTION_API int32 GetFirstOpenTrial(const UGameInstance *GameInstance, const UTrialData *Gate);

	WORLD_OF_REFRACTION_API FGateScreenPage BuildPage(UWorld *World, const TArray<UTrialData *> &Gates, const UTrialData *Gate);

	WORLD_OF_REFRACTION_API FText GetEnterRefusal(const UGameInstance *GameInstance, const UTrialData *Gate, int32 TrialIndex);

	WORLD_OF_REFRACTION_API FText Enter(UGameInstance *GameInstance, UTrialData *Gate, int32 TrialIndex, ETrialDifficulty Difficulty);

	WORLD_OF_REFRACTION_API FString GetGateScreenString(UWorld *World);

	// OBSOLETE (D-288: R / Y on the Gate opens the Starting kit page; no longer called, delete after PIE). D-221, Q-615
	WORLD_OF_REFRACTION_API FText GetLoadoutKitNote();
}
