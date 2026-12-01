// D-251

#pragma once

#include "CoreMinimal.h"

/** Fight-entry timing (S-7): Begin at the encounter, Mark each phase, End once the fight is up. Each mark logs its own
 *  "[FightEntry]" line; frames over the stutter mark in the fight's opening seconds are logged after End. A mark with no
 *  entry begun (a test or debug fight) does nothing. Empty in Shipping. */
namespace WoRFightEntryTiming
{
	WORLD_OF_REFRACTION_API void Begin();

	WORLD_OF_REFRACTION_API void Mark(const TCHAR *Phase);

	WORLD_OF_REFRACTION_API void End();
}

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
