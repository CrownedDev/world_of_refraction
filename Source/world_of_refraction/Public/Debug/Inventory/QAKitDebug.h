
#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Skills/Definitions/ESpellElement.h"

class UAbilityData;
class UCharacterData;
class UInventoryComponent;
class UPoolSubsystem;
class UWeaponData;
class UWorld;

namespace WoRQAKit
{
	WORLD_OF_REFRACTION_API bool IsHPCostSkillFor(const UAbilityData *Ability, const UWeaponData *Weapon);

	WORLD_OF_REFRACTION_API bool IsNamed(const UAbilityData *Ability, const FString &Named);

	WORLD_OF_REFRACTION_API bool LearnForKit(UPoolSubsystem &Pool, FName CharacterKey, UInventoryComponent &Inventory, UAbilityData *Ability);

	WORLD_OF_REFRACTION_API UCharacterData *PickCaster(const TArray<UCharacterData *> &Candidates, ESpellElement Element,
													   const TArray<const UCharacterData *> &InParty);

	WORLD_OF_REFRACTION_API FString RunQAKit(UWorld *World, const TArray<FString> &Args);
}

#endif
