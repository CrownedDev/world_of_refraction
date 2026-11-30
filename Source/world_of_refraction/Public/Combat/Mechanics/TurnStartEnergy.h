// D-089

#pragma once

#include "CoreMinimal.h"

class AActor;

namespace TurnStartEnergy
{
	WORLD_OF_REFRACTION_API int32 GetAmount(const AActor *Actor);

	WORLD_OF_REFRACTION_API int32 Apply(AActor *Actor);
}
