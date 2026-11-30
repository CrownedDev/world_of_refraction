// FrameTimeDebug.h
// B-576 (D-251): frame times from the console, in the editor or any non-shipping build, packaged ones too (the
// checkpoint 6 pass is measured outside the editor). Same numbers as the agent play tool's PlaySequence report.
//   wor.Perf.Start          start recording (clears the last run)
//   wor.Perf.Stop           stop and print the summary
//   wor.Perf.Print          print the summary so far, keep recording
//   wor.Perf.Stall [ms]     freeze the game thread once, for a test that a stall is reported (default 100)
// Event-driven: it listens to the engine's begin-of-frame delegate only while recording. Not in a shipping build.
// Written unbuilt in a cloud session.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

namespace WoRFrameTimeDebug
{
	/** Start recording from the next frame; clears the last run. */
	WORLD_OF_REFRACTION_API void Start();

	/** Stop recording; the samples stay for GetSummaryString. */
	WORLD_OF_REFRACTION_API void Stop();

	WORLD_OF_REFRACTION_API bool IsRecording();

	/** The summary of what was recorded, or a line saying nothing was. */
	WORLD_OF_REFRACTION_API FString GetSummaryString();

	/** Freezes the game thread for Ms at the start of the next frame (once). */
	WORLD_OF_REFRACTION_API void ForceStall(int32 Ms);
}

#endif
