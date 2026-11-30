// D-251

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

namespace WoRFrameTimeDebug
{
	WORLD_OF_REFRACTION_API void Start();

	WORLD_OF_REFRACTION_API void Stop();

	WORLD_OF_REFRACTION_API bool IsRecording();

	WORLD_OF_REFRACTION_API FString GetSummaryString();

	WORLD_OF_REFRACTION_API void ForceStall(int32 Ms);
}

#endif
