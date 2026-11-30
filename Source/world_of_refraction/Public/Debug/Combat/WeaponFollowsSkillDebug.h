// D-207

#pragma once

#include "CoreMinimal.h"

class ULoadoutComponent;
class UWorld;

namespace WeaponFollowsSkillDebug
{
	WORLD_OF_REFRACTION_API FString GetOtherWeaponSkillsString(const ULoadoutComponent &Loadout);

	WORLD_OF_REFRACTION_API void PrintOtherWeaponSkills(UWorld *World);
}
