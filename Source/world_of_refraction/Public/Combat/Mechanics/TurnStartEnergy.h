// D-089

#pragma once

#include "CoreMinimal.h"

class AActor;
class UCharacterDataComponent;

namespace TurnStartEnergy
{
	WORLD_OF_REFRACTION_API int32 GetAmount(const AActor *Actor);

	/** D-292: a Refractor's share of MaxEP is larger than the other classes'. */
	WORLD_OF_REFRACTION_API float GetShareOfMax(const UCharacterDataComponent *Char);

	WORLD_OF_REFRACTION_API int32 Apply(AActor *Actor);
}
