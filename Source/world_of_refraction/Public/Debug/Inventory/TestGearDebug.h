// Q-503n

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "UI/Menus/LoadoutScreenModel.h"

namespace WoRTestGear
{
	WORLD_OF_REFRACTION_API ECrystalType PickTestCrystal(ELoadoutScreenRowKind Kind, const TArray<ECrystalType> &Offered, const TSet<ESpellElement> &Taken);

	WORLD_OF_REFRACTION_API FString GrantTestGear(UWorld *World, bool bFill, const FString &Variant);
}
