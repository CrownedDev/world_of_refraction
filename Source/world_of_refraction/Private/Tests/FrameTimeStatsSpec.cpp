
#if WITH_DEV_AUTOMATION_TESTS

#include "Debug/Perf/FrameTimeDebug.h"
#include "Debug/Perf/FrameTimeStats.h"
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
		TestTrue(TEXT("a long list is capped"), WoRHitchLog::FormatHitch(60.0, Many, FString()).EndsWith(TEXT("more)")));
	});
}

#endif
