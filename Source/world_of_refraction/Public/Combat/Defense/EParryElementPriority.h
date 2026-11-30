// D-170, Q-393

#pragma once

#include "CoreMinimal.h"
#include "EParryElementPriority.generated.h"

UENUM(BlueprintType)
enum class EParryElementPriority : uint8
{
	/** The weapon's crystal first (the default: the thing that parried colours it, Q-393). */
	Weapon = 0 UMETA(DisplayName = "Weapon"),
	/** The character's own magic first: a Refractor's element, else the adapter's crystal. */
	Magic = 1 UMETA(DisplayName = "Magic")
};
