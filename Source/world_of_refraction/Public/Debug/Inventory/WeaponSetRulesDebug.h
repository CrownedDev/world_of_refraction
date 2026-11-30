// D-211

#pragma once

#include "CoreMinimal.h"

struct FWeaponLoadoutEntry;
class UWorld;

namespace WeaponSetRulesDebug
{
	WORLD_OF_REFRACTION_API FString GetWeaponSetString(const FWeaponLoadoutEntry &Set);

	WORLD_OF_REFRACTION_API void PrintWeaponSets(UWorld *World);
}
