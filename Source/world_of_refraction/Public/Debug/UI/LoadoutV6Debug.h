#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace LoadoutV6Debug
{
	// Pick: a party slot number or part of a member's name; empty prints the whole party
	WORLD_OF_REFRACTION_API void PrintOverviews(UWorld *World, const FString &Pick = FString());
}
