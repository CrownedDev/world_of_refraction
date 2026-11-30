// Q-185

#pragma once

#include "CoreMinimal.h"
#include "EFirstStrike.generated.h"

UENUM(BlueprintType)
enum class EFirstStrike : uint8
{
	None UMETA(DisplayName = "No first strike"),
	Party UMETA(DisplayName = "Party strikes first"),
	Enemy UMETA(DisplayName = "Enemy strikes first")
};
