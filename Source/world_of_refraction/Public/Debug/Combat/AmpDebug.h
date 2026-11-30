// Q-164b

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"

class AActor;
class UWorld;

namespace WoRAmpDebug
{
	WORLD_OF_REFRACTION_API FString GetAmpString(AActor *Actor, ESpellElement SampleElement = ESpellElement::Fire);

	WORLD_OF_REFRACTION_API void PrintAmpState(UWorld *World);
}
