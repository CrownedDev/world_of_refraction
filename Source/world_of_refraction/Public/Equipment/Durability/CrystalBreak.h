// Q-159, D-231, Q-159c

#pragma once

#include "CoreMinimal.h"

class AActor;

namespace CrystalBreak
{
	WORLD_OF_REFRACTION_API int32 DestroyBrokenOn(AActor *Actor);

	// Q-159c
	WORLD_OF_REFRACTION_API int32 RepairOn(AActor *Actor, int32 Amount);
}
