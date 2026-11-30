// D-099

#pragma once

#include "CoreMinimal.h"

class UFieldMovementComponent;
class UWorld;

namespace WoRFieldMovementDebug
{
	WORLD_OF_REFRACTION_API FString GetFieldAttackCycleString(const UFieldMovementComponent &FieldMovement);

	WORLD_OF_REFRACTION_API void PrintFieldState(UWorld *World);

	WORLD_OF_REFRACTION_API void PrintUnlocks(UWorld *World);
}
