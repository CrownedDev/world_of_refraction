
#include "Debug/Perf/FrameTimeDebug.h"

#if !UE_BUILD_SHIPPING

#include "Debug/Perf/FrameTimeStats.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "WoRLog.h"

namespace
{
	constexpr int32 DEFAULT_STALL_MS = 100;
	constexpr int32 MAX_STALL_MS = 5000;
	constexpr float SCREEN_SECONDS = 15.0f;

	FWoRFrameTimeLog GFrameLog;
	FDelegateHandle GFrameHandle;
	int32 GPendingStallMs = 0;

	void OnBeginFrame()
	{
		if (GPendingStallMs > 0)
		{
			const int32 StallMs = GPendingStallMs;
			GPendingStallMs = 0;
			FPlatformProcess::Sleep(StallMs / static_cast<float>(WoRFrameTime::MS_PER_SECOND));
			UE_LOG(LogWoR, Log, TEXT("[Perf] forced a %d ms stall"), StallMs);
		}
		GFrameLog.OnFrameBegin(FPlatformTime::Seconds());
	}

	void Say(const FString &Text)
	{
		UE_LOG(LogWoR, Log, TEXT("[Perf] %s"), *Text);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, SCREEN_SECONDS, FColor::Cyan, Text);
		}
	}

	FAutoConsoleCommand GStartCmd(TEXT("wor.Perf.Start"), TEXT("DEBUG (B-576): start recording frame times."),
								  FConsoleCommandDelegate::CreateLambda([]() { WoRFrameTimeDebug::Start(); Say(TEXT("recording frame times")); }));

	FAutoConsoleCommand GStopCmd(TEXT("wor.Perf.Stop"), TEXT("DEBUG (B-576): stop recording and print the frame-time summary."),
								 FConsoleCommandDelegate::CreateLambda([]() { WoRFrameTimeDebug::Stop(); Say(WoRFrameTimeDebug::GetSummaryString()); }));

	FAutoConsoleCommand GPrintCmd(TEXT("wor.Perf.Print"), TEXT("DEBUG (B-576): print the frame-time summary so far."),
								  FConsoleCommandDelegate::CreateLambda([]() { Say(WoRFrameTimeDebug::GetSummaryString()); }));

	FAutoConsoleCommand GStallCmd(TEXT("wor.Perf.Stall"), TEXT("DEBUG (B-576): [ms] freeze the game thread once (default 100), to check a stall is reported."),
								  FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString> &Args)
																				{
																					const int32 Ms = Args.IsEmpty() ? DEFAULT_STALL_MS : FCString::Atoi(*Args[0]);
																					WoRFrameTimeDebug::ForceStall(Ms);
																				}));
}

void WoRFrameTimeDebug::Start()
{
	Stop();
	GFrameLog.Reset();
	GFrameHandle = FCoreDelegates::OnBeginFrame.AddStatic(&OnBeginFrame);
}

void WoRFrameTimeDebug::Stop()
{
	if (GFrameHandle.IsValid())
	{
		FCoreDelegates::OnBeginFrame.Remove(GFrameHandle);
		GFrameHandle.Reset();
	}
}

bool WoRFrameTimeDebug::IsRecording()
{
	return GFrameHandle.IsValid();
}

FString WoRFrameTimeDebug::GetSummaryString()
{
	if (GFrameLog.GetSamples().IsEmpty())
	{
		return TEXT("no frames recorded: wor.Perf.Start first");
	}
	return WoRFrameTime::GetSummaryString(WoRFrameTime::Summarise(GFrameLog.GetSamples()));
}

void WoRFrameTimeDebug::ForceStall(int32 Ms)
{
	GPendingStallMs = FMath::Clamp(Ms, 1, MAX_STALL_MS);
	UE_LOG(LogWoR, Log, TEXT("[Perf] a %d ms stall comes at the next frame"), GPendingStallMs);
}

namespace
{
	constexpr double FIGHT_OPENING_SECONDS = 5.0;
	constexpr double MAX_ENTRY_SECONDS = 60.0;

	double GEntryStartSeconds = 0.0;
	double GEntryLastSeconds = 0.0;
	double GOpeningStartSeconds = 0.0;
	double GOpeningLastFrameSeconds = 0.0;
	double GOpeningWorstMs = 0.0;
	double GOpeningSlowMs = 0.0;
	int32 GOpeningSlowFrames = 0;
	FDelegateHandle GOpeningHandle;

	double MsBetween(double FromSeconds, double ToSeconds)
	{
		return (ToSeconds - FromSeconds) * WoRFrameTime::MS_PER_SECOND;
	}

	void WatchOpeningFrame()
	{
		const double Now = FPlatformTime::Seconds();
		const double FrameMs = MsBetween(GOpeningLastFrameSeconds, Now);
		GOpeningLastFrameSeconds = Now;
		if (FrameMs > WoRFrameTime::STUTTER_FRAME_MS)
		{
			++GOpeningSlowFrames;
			GOpeningSlowMs += FrameMs;
			GOpeningWorstMs = FMath::Max(GOpeningWorstMs, FrameMs);
			UE_LOG(LogWoR, Log, TEXT("[FightEntry] slow opening frame: %.0f ms, %.2f s after the fight start"), FrameMs,
				   Now - GOpeningStartSeconds);
		}
		if (Now - GOpeningStartSeconds >= FIGHT_OPENING_SECONDS)
		{
			UE_LOG(LogWoR, Log, TEXT("[FightEntry] first %.0f s of the fight: %d frame(s) over %.0f ms, %.0f ms in all, worst %.0f ms"),
				   FIGHT_OPENING_SECONDS, GOpeningSlowFrames, WoRFrameTime::STUTTER_FRAME_MS, GOpeningSlowMs, GOpeningWorstMs);
			FCoreDelegates::OnBeginFrame.Remove(GOpeningHandle);
			GOpeningHandle.Reset();
		}
	}
}

void WoRFightEntryTiming::Begin()
{
	GEntryStartSeconds = GEntryLastSeconds = FPlatformTime::Seconds();
	UE_LOG(LogWoR, Log, TEXT("[FightEntry] encounter: timing the fight entry"));
}

void WoRFightEntryTiming::Mark(const TCHAR *Phase)
{
	const double Now = FPlatformTime::Seconds();
	if (GEntryStartSeconds > 0.0 && Now - GEntryStartSeconds > MAX_ENTRY_SECONDS)
	{
		GEntryStartSeconds = 0.0;  // an entry that never reached End (failed travel, aborted bootstrap)
	}
	if (GEntryStartSeconds <= 0.0)
	{
		return;
	}
	UE_LOG(LogWoR, Log, TEXT("[FightEntry] %s: %.0f ms (%.0f ms since the encounter)"), Phase, MsBetween(GEntryLastSeconds, Now),
		   MsBetween(GEntryStartSeconds, Now));
	GEntryLastSeconds = Now;
}

void WoRFightEntryTiming::End()
{
	if (GEntryStartSeconds <= 0.0)
	{
		return;
	}
	Mark(TEXT("fight started"));
	GEntryStartSeconds = 0.0;
	if (GOpeningHandle.IsValid())
	{
		FCoreDelegates::OnBeginFrame.Remove(GOpeningHandle);
	}
	GOpeningStartSeconds = GOpeningLastFrameSeconds = FPlatformTime::Seconds();
	GOpeningWorstMs = GOpeningSlowMs = 0.0;
	GOpeningSlowFrames = 0;
	GOpeningHandle = FCoreDelegates::OnBeginFrame.AddStatic(&WatchOpeningFrame);
}

#else

void WoRFightEntryTiming::Begin() {}

void WoRFightEntryTiming::Mark(const TCHAR *) {}

void WoRFightEntryTiming::End() {}

#endif
