// D-251, D-253

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

class UInventoryComponent;
class UPoolSubsystem;
class URingData;
class UWorld;

namespace WoRAgentTestKit
{
	constexpr int32 APPAREL_PIECES = 60;
	constexpr int32 EVOLUTIONS = 2;
	constexpr int32 SKILLS = 3;
	constexpr int32 ADAPTERS = 20;  // D-250
	constexpr int32 POTIONS_OF_EACH = 5;

	WORLD_OF_REFRACTION_API FString GivePotions(UPoolSubsystem &Pool, FName CharacterKey);

	WORLD_OF_REFRACTION_API int32 GiveRings(UInventoryComponent &Inventory, const TArray<URingData *> &Rings);

	WORLD_OF_REFRACTION_API FString GiveTestKit(UWorld *World, const TArray<FString> &Parts);

	/** S-85b: wor.Debug.LearnSkill <member> <skill>: the party member (its name or slot) learns its own copy of the skill (an asset name or object path). */
	WORLD_OF_REFRACTION_API FString LearnSkill(UWorld *World, const TArray<FString> &Args);
}

#endif
