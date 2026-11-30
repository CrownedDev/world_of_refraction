// FrameTimeDebug.cpp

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
	constexpr double MS_PER_SECOND = 1000.0;

	FWoRFrameTimeLog GLog;
	FDelegateHandle GFrameHandle;
	int32 GPendingStallMs = 0;

	void OnBeginFrame()
	{
		if (GPendingStallMs > 0)
		{
			const int32 StallMs = GPendingStallMs;
			GPendingStallMs = 0;
			FPlatformProcess::Sleep(StallMs / static_cast<float>(MS_PER_SECOND));
			UE_LOG(LogWoR, Log, TEXT("[Perf] forced a %d ms stall"), StallMs);
		}
		GLog.OnFrameBegin(FPlatformTime::Seconds());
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
	GLog.Reset();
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
	if (GLog.GetSamples().IsEmpty())
	{
		return TEXT("no frames recorded: wor.Perf.Start first");
	}
	return WoRFrameTime::GetSummaryString(WoRFrameTime::Summarise(GLog.GetSamples()));
}

void WoRFrameTimeDebug::ForceStall(int32 Ms)
{
	GPendingStallMs = FMath::Clamp(Ms, 1, MAX_STALL_MS);
	UE_LOG(LogWoR, Log, TEXT("[Perf] a %d ms stall comes at the next frame"), GPendingStallMs);
}

#endif
