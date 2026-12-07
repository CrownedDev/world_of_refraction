// D-251

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"

class UWorld;

/** Fight-entry timing (S-7): Begin at the encounter, Mark each phase, End once the fight is up. Each mark logs its own
 *  "[FightEntry]" line; frames over the stutter mark in the fight's opening seconds are logged after End. A mark with no
 *  entry begun (a test or debug fight) does nothing. Empty in Shipping. */
namespace WoRFightEntryTiming
{
	WORLD_OF_REFRACTION_API void Begin();

	WORLD_OF_REFRACTION_API void Mark(const TCHAR *Phase);

	WORLD_OF_REFRACTION_API void End();
}

/** S-94: with wor.Perf.FightReport 1, a fight (BeginFight / EndFight, the turn manager) is measured: at its end one
 *  "[FightPerf]" line gives average fps, the 1% low, hitches over 50 ms, the worst frame with what ran in it, and the
 *  presses' answers. A press (NotePress: confirm, guard, dodge) is answered by its first visible response (NoteResponse:
 *  a menu change or refusal, a defence montage), timed to the start of the frame after it; none in 500 ms is unanswered.
 *  Rides the hitch log's frame hook, no Tick. Off by default; empty in Shipping. */
namespace WoRFightPerf
{
	WORLD_OF_REFRACTION_API bool IsOn();

	/** World: the fight's; when it is cleaned up without EndFight (PIE stop, travel), the report ends there. */
	WORLD_OF_REFRACTION_API void BeginFight(const UWorld *World = nullptr);

	WORLD_OF_REFRACTION_API void EndFight();

	WORLD_OF_REFRACTION_API void NotePress(const TCHAR *What);

	WORLD_OF_REFRACTION_API void NoteResponse(const TCHAR *What);
}

/** S-87: with wor.Perf.HitchLog 1, every frame over 50 ms logs a "[Hitch]" line naming what ran in it: the notes systems
 *  left (turn start, action, boss phase, a fight-time sync load, run end). Off by default; empty in Shipping.
 *  Build a note's text only when IsOn(). */
namespace WoRHitchLog
{
	WORLD_OF_REFRACTION_API bool IsOn();

	WORLD_OF_REFRACTION_API void Note(const FString &What);

	/** S-105: the agent tool took a picture this frame. Noted as "agent screenshot"; the fight report leaves the frame
	 *  out of its numbers (the [Hitch] line still lists it). */
	WORLD_OF_REFRACTION_API void NoteAgentScreenshot();

	WORLD_OF_REFRACTION_API void SetOn(bool bOn);

	/** The hitch line for a frame of FrameMs with these notes; empty under the 50 ms mark. */
	WORLD_OF_REFRACTION_API FString FormatHitch(double FrameMs, const TArray<FString> &Notes, const FString &LastNote);

	/** LoadSynchronous that notes a load the fight preload missed (the asset not in memory yet). */
	template <typename T>
	T *LoadNoted(const TSoftObjectPtr<T> &Soft, const TCHAR *For)
	{
		if (IsOn() && !Soft.IsNull() && !Soft.Get())
		{
			Note(FString::Printf(TEXT("sync load %s (%s)"), *Soft.GetAssetName(), For));
		}
		return Soft.LoadSynchronous();
	}

	/** S-103: the same for a class (a pawn or actor class a fight spawns). */
	template <typename T>
	UClass *LoadNoted(const TSoftClassPtr<T> &Soft, const TCHAR *For)
	{
		if (IsOn() && !Soft.IsNull() && !Soft.Get())
		{
			Note(FString::Printf(TEXT("sync load %s (%s)"), *Soft.GetAssetName(), For));
		}
		return Soft.LoadSynchronous();
	}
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
