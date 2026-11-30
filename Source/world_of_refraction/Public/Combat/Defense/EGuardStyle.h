// D-170

#pragma once

#include "CoreMinimal.h"
#include "EGuardStyle.generated.h"

UENUM(BlueprintType)
enum class EGuardStyle : uint8
{
	/** Parry with the weapon in hand (the default once a weapon is equipped). */
	Weapon = 0 UMETA(DisplayName = "Weapon"),
	/** Put the weapon away and parry with the body (always, with no weapon in hand). */
	Unarmed = 1 UMETA(DisplayName = "Unarmed")
};
