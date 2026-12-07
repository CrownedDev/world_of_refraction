
#include "Debug/Perf/FrameTimeDebug.h"

#include "Debug/Perf/FrameTimeStats.h"

namespace
{
	constexpr int32 MAX_HITCH_NOTES = 12;
}

FString WoRHitchLog::FormatHitch(double FrameMs, const TArray<FString> &Notes, const FString &LastNote)
{
	if (FrameMs <= WoRFrameTime::STUTTER_FRAME_MS)
	{
		return FString();
	}
	TArray<FString> Shown(Notes.GetData(), FMath::Min(Notes.Num(), MAX_HITCH_NOTES));
	const FString More = Notes.Num() > MAX_HITCH_NOTES ? FString::Printf(TEXT(" (+%d more)"), Notes.Num() - MAX_HITCH_NOTES) : FString();
	const FString Ran = Shown.IsEmpty() ? FString::Printf(TEXT("nothing noted (last: %s)"), LastNote.IsEmpty() ? TEXT("none") : *LastNote)
										: FString::Join(Shown, TEXT("; ")) + More;
	return FString::Printf(TEXT("[Hitch] %.0f ms frame: %s"), FrameMs, *Ran);
}

#if !UE_BUILD_SHIPPING

#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "Engine/World.h"
#include "WoRLog.h"

namespace
{
	TArray<FString> GHitchNotes;
	FString GLastHitchNote;
	double GHitchLastFrameSeconds = 0.0;
	FDelegateHandle GPerfFrameHandle;
	bool GHitchLogOn = false;

	// S-94: the fight report (wor.Perf.FightReport), one fight at a time
	bool GFightActive = false;
	TWeakObjectPtr<const UWorld> GFightWorld;
	FWoRFrameTimeLog GFightFrames;
	double GFightWorstMs = 0.0;
	FString GFightWorstNote;
	TArray<FWoRInputAnswer> GFightAnswers;
	bool GPressPending = false;
	bool GPressAnswered = false;
	double GPressSeconds = 0.0;
	FString GPressWhat;
	FString GResponseWhat;

	void FinishPress(double AnswerMs)
	{
		FWoRInputAnswer &Answer = GFightAnswers.AddDefaulted_GetRef();
		Answer.What = GPressAnswered ? FString::Printf(TEXT("%s -> %s"), *GPressWhat, *GResponseWhat) : GPressWhat;
		Answer.SentAtMs = GFightFrames.GetElapsedMs(GPressSeconds);
		Answer.AnswerMs = AnswerMs;
		UE_LOG(LogWoR, Log, TEXT("[FightPerf] %s"), *WoRFrameTime::GetAnswerString(Answer));
		GPressPending = GPressAnswered = false;
	}

	/** S-94: a press is answered at the start of the frame after its response, the frame that shows it. */
	void TimeFightFrame(double Now, double FrameMs)
	{
		GFightFrames.OnFrameBegin(Now);
		if (!GFightFrames.GetSamples().IsEmpty() && FrameMs > GFightWorstMs)
		{
			GFightWorstMs = FrameMs;
			GFightWorstNote = GHitchNotes.IsEmpty() ? FString() : FString::Join(GHitchNotes, TEXT("; "));
		}
		const double PressMs = (Now - GPressSeconds) * WoRFrameTime::MS_PER_SECOND;
		if (GPressPending && GPressAnswered)
		{
			FinishPress(PressMs);
		}
		else if (GPressPending && PressMs > WoRFrameTime::ANSWER_WINDOW_MS)
		{
			FinishPress(-1.0);
		}
	}

	void OnPerfFrame()
	{
		const double Now = FPlatformTime::Seconds();
		const double FrameMs = (Now - GHitchLastFrameSeconds) * WoRFrameTime::MS_PER_SECOND;
		GHitchLastFrameSeconds = Now;
		if (GHitchLogOn)
		{
			const FString Line = WoRHitchLog::FormatHitch(FrameMs, GHitchNotes, GLastHitchNote);
			if (!Line.IsEmpty())
			{
				UE_LOG(LogWoR, Log, TEXT("%s"), *Line);
			}
		}
		if (GFightActive)
		{
			TimeFightFrame(Now, FrameMs);
		}
		if (!GHitchNotes.IsEmpty())
		{
			GLastHitchNote = GHitchNotes.Last();
		}
		GHitchNotes.Reset();
	}

	/** The one frame hook serves the hitch log and the fight report; off when neither is on. */
	void UpdatePerfFrameHook()
	{
		const bool bNeeded = GHitchLogOn || GFightActive;
		if (bNeeded && !GPerfFrameHandle.IsValid())
		{
			GHitchLastFrameSeconds = FPlatformTime::Seconds();
			GPerfFrameHandle = FCoreDelegates::OnBeginFrame.AddStatic(&OnPerfFrame);
		}
		else if (!bNeeded && GPerfFrameHandle.IsValid())
		{
			FCoreDelegates::OnBeginFrame.Remove(GPerfFrameHandle);
			GPerfFrameHandle.Reset();
			GHitchNotes.Reset();
		}
	}

	TAutoConsoleVariable<bool> CVarHitchLog(
		TEXT("wor.Perf.HitchLog"),
		false,
		TEXT("DEBUG (S-87): log every frame over 50 ms with what ran in it (the notes systems leave: turns, actions, boss phases, loads, run end)."),
		FConsoleVariableDelegate::CreateLambda([](IConsoleVariable *Var) { WoRHitchLog::SetOn(Var->GetBool()); }));
}

bool WoRHitchLog::IsOn()
{
	return GHitchLogOn || GFightActive;  // S-94: the fight report keeps the notes for its worst frame
}

void WoRHitchLog::Note(const FString &What)
{
	if (IsOn())
	{
		GHitchNotes.Add(What);
	}
}

void WoRHitchLog::SetOn(bool bOn)
{
	if (bOn == GHitchLogOn)
	{
		return;
	}
	GHitchLogOn = bOn;
	UpdatePerfFrameHook();
	UE_LOG(LogWoR, Log, TEXT("[Hitch] the hitch log is %s (frames over %.0f ms)"), bOn ? TEXT("on") : TEXT("off"), WoRFrameTime::STUTTER_FRAME_MS);
}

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

namespace
{
	TAutoConsoleVariable<bool> CVarFightReport(
		TEXT("wor.Perf.FightReport"),
		false,
		TEXT("DEBUG (S-94): measure each fight: at its end one [FightPerf] line with average fps, the 1% low, hitches over 50 ms, the worst frame and what ran in it, and how fast confirm / guard / dodge presses were answered (each press logs its own line). Takes effect at the next fight."));
}

bool WoRFightPerf::IsOn()
{
	return GFightActive;
}

void WoRFightPerf::BeginFight(const UWorld *World)
{
	GFightActive = false;
	if (!CVarFightReport.GetValueOnGameThread())
	{
		UpdatePerfFrameHook();
		return;
	}
	GFightFrames.Reset();
	GFightWorstMs = 0.0;
	GFightWorstNote.Reset();
	GFightAnswers.Reset();
	GPressPending = GPressAnswered = false;
	GFightActive = true;
	GFightWorld = World;
	UpdatePerfFrameHook();
	// a fight left without EndCombat (PIE stop, travel) still ends its report when its own world goes
	static const FDelegateHandle CleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda([](UWorld *Cleaned, bool, bool)
	{
		if (GFightActive && (!GFightWorld.IsValid() || GFightWorld.Get() == Cleaned))
		{
			WoRFightPerf::EndFight();
		}
	});
	UE_LOG(LogWoR, Log, TEXT("[FightPerf] measuring this fight (wor.Perf.FightReport)"));
}

void WoRFightPerf::EndFight()
{
	if (!GFightActive)
	{
		return;
	}
	if (GPressPending)
	{
		FinishPress(GPressAnswered ? (FPlatformTime::Seconds() - GPressSeconds) * WoRFrameTime::MS_PER_SECOND : -1.0);
	}
	UE_LOG(LogWoR, Display, TEXT("%s"), *WoRFrameTime::GetFightReportString(WoRFrameTime::Summarise(GFightFrames.GetSamples()), GFightWorstNote,
																			 WoRFrameTime::SummariseResponses(GFightAnswers)));
	GFightActive = false;
	UpdatePerfFrameHook();
}

void WoRFightPerf::NotePress(const TCHAR *What)
{
	// a press while one is still unanswered waits: the first press is the one the player is looking at
	if (GFightActive && !GPressPending)
	{
		GPressPending = true;
		GPressAnswered = false;
		GPressSeconds = FPlatformTime::Seconds();
		GPressWhat = What;
	}
}

void WoRFightPerf::NoteResponse(const TCHAR *What)
{
	if (GFightActive && GPressPending && !GPressAnswered)
	{
		GPressAnswered = true;
		GResponseWhat = What;
	}
}

#else

bool WoRFightPerf::IsOn() { return false; }

void WoRFightPerf::BeginFight(const UWorld *) {}

void WoRFightPerf::EndFight() {}

void WoRFightPerf::NotePress(const TCHAR *) {}

void WoRFightPerf::NoteResponse(const TCHAR *) {}

bool WoRHitchLog::IsOn() { return false; }

void WoRHitchLog::Note(const FString &) {}

void WoRHitchLog::SetOn(bool) {}

void WoRFightEntryTiming::Begin() {}

void WoRFightEntryTiming::Mark(const TCHAR *) {}

void WoRFightEntryTiming::End() {}

#endif
