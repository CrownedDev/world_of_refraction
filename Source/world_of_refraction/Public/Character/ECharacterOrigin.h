
#pragma once

#include "CoreMinimal.h"
#include "ECharacterOrigin.generated.h"

UENUM(BlueprintType)
enum class ECharacterOrigin : uint8
{
	/** Authored opposition. The default — an unauthored character is an enemy. */
	Enemy UMETA(DisplayName = "Enemy"),

	/** A player-side build: party member, or a ghost captured from a player run. */
	Player UMETA(DisplayName = "Player Build"),
};
