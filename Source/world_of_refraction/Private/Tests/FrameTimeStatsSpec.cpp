
#if WITH_DEV_AUTOMATION_TESTS

#include "Debug/Perf/FrameTimeDebug.h"
#include "Debug/Perf/FrameTimeStats.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FFrameTimeStatsSpec, "WoR.Perf.FrameTimeStats", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
static FWoRFrameSample Frame(double AtMs, double DurationMs, bool bOwnCapture = false)
{
	FWoRFrameSample Sample;
	Sample.AtMs = AtMs;
	Sample.DurationMs = DurationMs;
	Sample.bOwnCapture = bOwnCapture;
	return Sample;
}
END_DEFINE_SPEC(FFrameTimeStatsSpec)

void FFrameTimeStatsSpec::Define()
{
	It("counts frames over the 60 fps target and over the 50 ms stutter line, and finds the worst", [this]()
	{
		const FWoRFrameTimeSummary Summary = WoRFrameTime::Summarise({Frame(0, 10), Frame(10, 20), Frame(30, 60), Frame(90, 10)});
		TestEqual(TEXT("four frames"), Summary.FrameCount, 4);
		TestEqual(TEXT("two over 16.7"), Summary.OverTargetCount, 2);
		TestEqual(TEXT("one over 50"), Summary.OverStutterCount, 1);
		TestEqual(TEXT("worst"), Summary.WorstMs, 60.0);
		TestEqual(TEXT("average"), Summary.AverageMs, 25.0);
		TestEqual(TEXT("fps from the average"), Summary.AverageFps, 40.0);
	});

	It("S-94: gives the 1% low as the fps of the slowest 1% of frames, at least one frame", [this]()
	{
		TArray<FWoRFrameSample> Samples;
		for (int32 Index = 0; Index < 198; ++Index)
		{
			Samples.Add(Frame(Index * 10.0, 10.0));
		}
		Samples.Add(Frame(1980.0, 40.0));
		Samples.Add(Frame(2020.0, 60.0));
		TestEqual(TEXT("200 frames: the slowest 2 average 50 ms = 20 fps"), WoRFrameTime::Summarise(Samples).OnePercentLowFps, 20.0);
		TestEqual(TEXT("4 frames: the slowest one, 50 ms = 20 fps"), WoRFrameTime::Summarise({Frame(0, 10), Frame(10, 50), Frame(60, 10), Frame(70, 10)}).OnePercentLowFps, 20.0);
		TestEqual(TEXT("no frames: zero"), WoRFrameTime::Summarise({}).OnePercentLowFps, 0.0);
	});

	It("S-94: sums a fight's presses (average, max with its name, over 100 ms, unanswered) and writes the fight line", [this]()
	{
		FWoRInputAnswer Guard;
		Guard.What = TEXT("Guard -> defence montage");
		Guard.AnswerMs = 30.0;
		FWoRInputAnswer Confirm;
		Confirm.What = TEXT("Confirm -> menu");
		Confirm.AnswerMs = 130.0;
		FWoRInputAnswer Lost;
		Lost.What = TEXT("Dodge");
		Lost.AnswerMs = -1.0;
		const FWoRResponseSummary Responses = WoRFrameTime::SummariseResponses({Guard, Confirm, Lost});
		TestEqual(TEXT("two answered"), Responses.Answered, 2);
		TestEqual(TEXT("one unanswered"), Responses.Unanswered, 1);
		TestEqual(TEXT("average of the answered"), Responses.AverageMs, 80.0);
		TestEqual(TEXT("max"), Responses.MaxMs, 130.0);
		TestEqual(TEXT("max names its press"), Responses.MaxWhat, FString(TEXT("Confirm -> menu")));
		TestEqual(TEXT("one over 100 ms"), Responses.OverTargetCount, 1);

		const FWoRFrameTimeSummary Frames = WoRFrameTime::Summarise({Frame(0, 10), Frame(10, 120), Frame(130, 10), Frame(140, 10)});
		const FString Line = WoRFrameTime::GetFightReportString(Frames, TEXT("boss phase 2"), Responses);
		TestTrue(Line, Line.Contains(TEXT("1% low 8.3 fps")) && Line.Contains(TEXT("1 hitch(es) over 50 ms")) && Line.Contains(TEXT("worst 120 ms: boss phase 2")) &&
					   Line.Contains(TEXT("3 press(es): average 80 ms, max 130 ms (Confirm -> menu), 1 over 100 ms, 1 unanswered")));
		TestTrue(TEXT("no presses says so"), WoRFrameTime::GetFightReportString(Frames, FString(), FWoRResponseSummary()).Contains(TEXT("no presses timed")));
	});

	It("S-94: measures a fight only with wor.Perf.FightReport on; while it does, the hitch notes are kept", [this]()
	{
		IConsoleVariable *Report = IConsoleManager::Get().FindConsoleVariable(TEXT("wor.Perf.FightReport"));
		if (!TestNotNull(TEXT("the CVar"), Report)) return;
		const bool bWas = Report->GetBool();
		Report->Set(false, ECVF_SetByCode);
		WoRFightPerf::BeginFight();
		TestFalse(TEXT("off: not measuring"), WoRFightPerf::IsOn());
		Report->Set(true, ECVF_SetByCode);
		WoRFightPerf::BeginFight();
		TestTrue(TEXT("on: measuring"), WoRFightPerf::IsOn());
		TestTrue(TEXT("notes are kept for the worst frame"), WoRHitchLog::IsOn());
		WoRFightPerf::EndFight();
		TestFalse(TEXT("the fight's end stops it"), WoRFightPerf::IsOn());
		Report->Set(bWas, ECVF_SetByCode);
	});

	It("reports a forced 100 ms stall with its time, and not the tool's own screenshot frame", [this]()
	{
		const FWoRFrameTimeSummary Summary = WoRFrameTime::Summarise({Frame(0, 16), Frame(16, 100), Frame(116, 120, true), Frame(236, 16)});
		TestEqual(TEXT("three counted"), Summary.FrameCount, 3);
		TestEqual(TEXT("one left out"), Summary.LeftOutCount, 1);
		if (!TestEqual(TEXT("one stall listed"), Summary.Stalls.Num(), 1)) return;
		TestEqual(TEXT("its length"), Summary.Stalls[0].DurationMs, 100.0);
		TestEqual(TEXT("its time"), Summary.Stalls[0].AtMs, 16.0);
		TestTrue(TEXT("the line names it"), WoRFrameTime::GetSummaryString(Summary).Contains(TEXT("stall: 100 ms at 16 ms")));
	});

	It("lists only the slowest stalls, slowest first, but counts them all", [this]()
	{
		TArray<FWoRFrameSample> Samples;
		for (int32 Index = 0; Index < WoRFrameTime::MAX_LISTED_STALLS + 5; ++Index)
		{
			Samples.Add(Frame(Index * 100.0, 60.0 + Index));
		}
		const FWoRFrameTimeSummary Summary = WoRFrameTime::Summarise(Samples);
		TestEqual(TEXT("all counted"), Summary.OverStutterCount, WoRFrameTime::MAX_LISTED_STALLS + 5);
		if (!TestEqual(TEXT("the list is capped"), Summary.Stalls.Num(), WoRFrameTime::MAX_LISTED_STALLS)) return;
		TestEqual(TEXT("slowest first"), Summary.Stalls[0].DurationMs, 60.0 + WoRFrameTime::MAX_LISTED_STALLS + 4);
	});

	It("gives zeroes for no frames", [this]()
	{
		const FWoRFrameTimeSummary Summary = WoRFrameTime::Summarise({});
		TestEqual(TEXT("no frames"), Summary.FrameCount, 0);
		TestEqual(TEXT("no average"), Summary.AverageMs, 0.0);
	});

	It("records a frame's length when the next one begins, and marks the frame that took a picture", [this]()
	{
		FWoRFrameTimeLog Log;
		Log.OnFrameBegin(10.000);
		TestEqual(TEXT("the first frame has no length yet"), Log.GetSamples().Num(), 0);
		Log.OnFrameBegin(10.016);
		Log.MarkOwnCapture();
		Log.OnFrameBegin(10.116);
		Log.OnFrameBegin(10.132);
		if (!TestEqual(TEXT("three lengths"), Log.GetSamples().Num(), 3)) return;
		TestEqual(TEXT("first length"), Log.GetSamples()[0].DurationMs, 16.0, 0.01);
		TestFalse(TEXT("no capture in it"), Log.GetSamples()[0].bOwnCapture);
		TestTrue(TEXT("the captured frame is marked"), Log.GetSamples()[1].bOwnCapture);
		TestEqual(TEXT("its length includes the capture"), Log.GetSamples()[1].DurationMs, 100.0, 0.01);
		TestFalse(TEXT("the mark is for one frame"), Log.GetSamples()[2].bOwnCapture);
		TestEqual(TEXT("elapsed from the first frame"), Log.GetElapsedMs(10.132), 132.0, 0.01);
		Log.Reset();
		TestEqual(TEXT("reset empties it"), Log.GetSamples().Num(), 0);
	});

	It("samples a picture into a fixed grid of brightness values", [this]()
	{
		const FIntPoint Size(320, 180);
		TArray<FColor> Pixels;
		Pixels.Init(FColor(30, 30, 30, 255), Size.X * Size.Y);
		const TArray<uint8> Probe = WoRFrameTime::DownsampleBrightness(Pixels, Size);
		TestEqual(TEXT("grid size"), Probe.Num(), WoRFrameTime::PROBE_GRID_WIDTH * WoRFrameTime::PROBE_GRID_HEIGHT);
		TestEqual(TEXT("brightness"), static_cast<int32>(Probe[0]), 30);
		TestEqual(TEXT("a picture of the wrong size gives nothing"), WoRFrameTime::DownsampleBrightness(Pixels, FIntPoint(10, 10)).Num(), 0);
	});

	It("calls the picture changed when enough sample points move, and not for noise or a different grid", [this]()
	{
		const FIntPoint Size(320, 180);
		TArray<FColor> Dark;
		Dark.Init(FColor(30, 30, 30, 255), Size.X * Size.Y);
		TArray<FColor> Bright;
		Bright.Init(FColor(200, 200, 200, 255), Size.X * Size.Y);
		TArray<FColor> Slight;
		Slight.Init(FColor(36, 36, 36, 255), Size.X * Size.Y);
		const TArray<uint8> Before = WoRFrameTime::DownsampleBrightness(Dark, Size);
		TestTrue(TEXT("a different picture"), WoRFrameTime::HasPictureChanged(Before, WoRFrameTime::DownsampleBrightness(Bright, Size)));
		TestFalse(TEXT("the same picture"), WoRFrameTime::HasPictureChanged(Before, Before));
		TestFalse(TEXT("a brightness drift under the delta"), WoRFrameTime::HasPictureChanged(Before, WoRFrameTime::DownsampleBrightness(Slight, Size)));
		TArray<uint8> OnePoint = Before;
		OnePoint[0] = 255;
		TestFalse(TEXT("one point alone is not an answer"), WoRFrameTime::HasPictureChanged(Before, OnePoint));
		TestFalse(TEXT("empty probes are never a change"), WoRFrameTime::HasPictureChanged({}, {}));
		TestFalse(TEXT("probes of different length are never a change"), WoRFrameTime::HasPictureChanged(Before, TArray<uint8>({1, 2})));
	});

	It("prints an input's answer time with the target, and says when nothing changed", [this]()
	{
		FWoRInputAnswer Answer;
		Answer.What = TEXT("KeyDown Tab");
		Answer.SentAtMs = 200.0;
		Answer.AnswerMs = 48.0;
		TestTrue(TEXT("answered"), WoRFrameTime::GetAnswerString(Answer).Contains(TEXT("48 ms (target 100)")));
		Answer.AnswerMs = -1.0;
		TestTrue(TEXT("unanswered"), WoRFrameTime::GetAnswerString(Answer).Contains(TEXT("no change in 500 ms")));
	});

	It("writes a hitch line only over 50 ms, naming what ran in the frame (S-87)", [this]()
	{
		TestTrue(TEXT("a smooth frame: no line"), WoRHitchLog::FormatHitch(WoRFrameTime::STUTTER_FRAME_MS, {TEXT("turn 1 starts")}, FString()).IsEmpty());
		const FString Line = WoRHitchLog::FormatHitch(114.0, {TEXT("boss phase Phase2"), TEXT("sync load NS_Fire (impact)")}, FString());
		TestEqual(TEXT("both notes"), Line, FString(TEXT("[Hitch] 114 ms frame: boss phase Phase2; sync load NS_Fire (impact)")));
		TestTrue(TEXT("nothing noted shows the last note"),
				 WoRHitchLog::FormatHitch(189.0, {}, TEXT("run end: hand-over and save")).Contains(TEXT("nothing noted (last: run end: hand-over and save)")));
		TArray<FString> Many;
		Many.Init(TEXT("sync load"), 100);
		const FString Long = WoRHitchLog::FormatHitch(60.0, Many, FString());
		TArray<FString> Listed;
		Long.RightChop(Long.Find(TEXT(": ")) + 2).ParseIntoArray(Listed, TEXT("; "));
		TestEqual(TEXT("S-105: a long list prints every note"), Listed.Num(), Many.Num());
		TestFalse(TEXT("S-105: nothing cut off"), Long.Contains(TEXT("more)")));
	});

	It("S-105: the fight line leaves the agent's screenshot frames out of its worst frame and hitch count, and says how many", [this]()
	{
		const FWoRFrameTimeSummary Frames = WoRFrameTime::Summarise({Frame(0, 10), Frame(10, 210, true), Frame(220, 60), Frame(280, 10)});
		const FString Line = WoRFrameTime::GetFightReportString(Frames, TEXT("turn 3 starts"), FWoRResponseSummary());
		TestTrue(Line, Line.Contains(TEXT("1 hitch(es) over 50 ms")) && Line.Contains(TEXT("worst 60 ms: turn 3 starts")) &&
						   Line.EndsWith(TEXT("; 1 agent screenshot frame(s) left out")));
		const FString Clean = WoRFrameTime::GetFightReportString(WoRFrameTime::Summarise({Frame(0, 10)}), FString(), FWoRResponseSummary());
		TestFalse(TEXT("no screenshot frames: not mentioned"), Clean.Contains(TEXT("agent screenshot")));
	});
}

#endif
