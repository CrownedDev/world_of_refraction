// Q-626c, D-279

#pragma once

#include "CoreMinimal.h"
#include "Infusion/InfusionLook.h"

class UInfusionLookData;
class UPoolSubsystem;
class UWorld;
struct FLoadoutScreenMember;

struct FLoadoutCosmeticRow
{
	FName LookKey;
	FText Name;
	FText Shown;
	int32 OwnedCount = 0;
};

struct FLoadoutCosmeticChoice
{
	FSoftObjectPath Look;
	FText Name;
	bool bPicked = false;
};

namespace WoRLoadoutCosmetics
{
	WORLD_OF_REFRACTION_API const TArray<EInfusionLookKind> &GetPlaces();

	WORLD_OF_REFRACTION_API FText GetPlaceName(EInfusionLookKind Place);

	WORLD_OF_REFRACTION_API const TArray<FName> &GetLookKeys();

	WORLD_OF_REFRACTION_API TArray<FName> GetKeysForElements(const TArray<ESpellElement> &Elements);

	// D-279
	WORLD_OF_REFRACTION_API TArray<ESpellElement> GetSourceElements(UWorld *World, const FLoadoutScreenMember &Member, EInfusionLookKind Place);

	WORLD_OF_REFRACTION_API FText GetLookName(const UInfusionLookData *Look);

	WORLD_OF_REFRACTION_API TArray<FLoadoutCosmeticRow> BuildRows(const UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, const TArray<FName> &LookKeys);

	WORLD_OF_REFRACTION_API TArray<FLoadoutCosmeticChoice> BuildChoices(const UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, FName LookKey);

	WORLD_OF_REFRACTION_API bool PickChoice(UPoolSubsystem &Pool, FName CharacterKey, EInfusionLookKind Place, FName LookKey, const FLoadoutCosmeticChoice &Choice);

	WORLD_OF_REFRACTION_API UPoolSubsystem *FindPool(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetCosmeticsString(UWorld *World, const FLoadoutScreenMember &Member);
}
