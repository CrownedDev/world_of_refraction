
#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace NativeUIDebug
{
    WORLD_OF_REFRACTION_API FString GetNativeUIStateString(UWorld *World);

    WORLD_OF_REFRACTION_API void PrintNativeUIState(UWorld *World);
}
