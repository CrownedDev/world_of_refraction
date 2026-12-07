
#include "Debug/Perf/FrameTimeStats.h"

FWoRFrameTimeSummary WoRFrameTime::Summarise(const TArray<FWoRFrameSample> &Samples)
{
	FWoRFrameTimeSummary Summary;
	double TotalMs = 0.0;
	TArray<FWoRFrameSample> Slow;
	TArray<double> Durations;
	for (const FWoRFrameSample &Sample : Samples)
	{
		if (Sample.bOwnCapture)
		{
			++Summary.LeftOutCount;
			continue;
		}
		++Summary.FrameCount;
		TotalMs += Sample.DurationMs;
		Durations.Add(Sample.DurationMs);
		Summary.WorstMs = FMath::Max(Summary.WorstMs, Sample.DurationMs);
		if (Sample.DurationMs > TARGET_FRAME_MS)
		{
			++Summary.OverTargetCount;
		}
		if (Sample.DurationMs > STUTTER_FRAME_MS)
		{
			++Summary.OverStutterCount;
			Slow.Add(Sample);
		}
	}
	if (Summary.FrameCount > 0 && TotalMs > 0.0)
	{
		Summary.AverageMs = TotalMs / Summary.FrameCount;
		Summary.AverageFps = WoRFrameTime::MS_PER_SECOND / Summary.AverageMs;
		Durations.Sort(TGreater<double>());
		const int32 LowCount = FMath::Max(1, FMath::FloorToInt32(Durations.Num() * LOW_FRAME_SHARE));
		double LowMs = 0.0;
		for (int32 Index = 0; Index < LowCount; ++Index)
		{
			LowMs += Durations[Index];
		}
		Summary.OnePercentLowFps = LowMs > 0.0 ? WoRFrameTime::MS_PER_SECOND / (LowMs / LowCount) : 0.0;
	}
	Slow.Sort([](const FWoRFrameSample &A, const FWoRFrameSample &B) { return A.DurationMs > B.DurationMs; });
	Slow.SetNum(FMath::Min(Slow.Num(), MAX_LISTED_STALLS));
	Summary.Stalls = MoveTemp(Slow);
	return Summary;
}

FString WoRFrameTime::GetSummaryString(const FWoRFrameTimeSummary &Summary)
{
	FString Text = FString::Printf(TEXT("%d frames (%d left out: the tool's own pictures): average %.1f ms = %.1f fps (target 60), worst %.1f ms\n"
										"over %.1f ms: %d, over %.0f ms: %d (target 0)"),
								   Summary.FrameCount, Summary.LeftOutCount, Summary.AverageMs, Summary.AverageFps, Summary.WorstMs,
								   TARGET_FRAME_MS, Summary.OverTargetCount, STUTTER_FRAME_MS, Summary.OverStutterCount);
	for (const FWoRFrameSample &Stall : Summary.Stalls)
	{
		Text += FString::Printf(TEXT("\n  stall: %.0f ms at %.0f ms"), Stall.DurationMs, Stall.AtMs);
	}
	return Text;
}

FWoRResponseSummary WoRFrameTime::SummariseResponses(const TArray<FWoRInputAnswer> &Answers)
{
	FWoRResponseSummary Summary;
	double TotalMs = 0.0;
	for (const FWoRInputAnswer &Answer : Answers)
	{
		if (Answer.AnswerMs < 0.0)
		{
			++Summary.Unanswered;
			continue;
		}
		++Summary.Answered;
		TotalMs += Answer.AnswerMs;
		if (Answer.AnswerMs > Summary.MaxMs)
		{
			Summary.MaxMs = Answer.AnswerMs;
			Summary.MaxWhat = Answer.What;
		}
		if (Answer.AnswerMs > INPUT_ANSWER_TARGET_MS)
		{
			++Summary.OverTargetCount;
		}
	}
	Summary.AverageMs = Summary.Answered > 0 ? TotalMs / Summary.Answered : 0.0;
	return Summary;
}

FString WoRFrameTime::GetFightReportString(const FWoRFrameTimeSummary &Frames, const FString &WorstNote, const FWoRResponseSummary &Responses)
{
	const FString Presses = Responses.Answered + Responses.Unanswered == 0
		? FString(TEXT("no presses timed"))
		: FString::Printf(TEXT("%d press(es): average %.0f ms, max %.0f ms (%s), %d over %.0f ms, %d unanswered"), Responses.Answered + Responses.Unanswered,
						  Responses.AverageMs, Responses.MaxMs, Responses.MaxWhat.IsEmpty() ? TEXT("none") : *Responses.MaxWhat,
						  Responses.OverTargetCount, INPUT_ANSWER_TARGET_MS, Responses.Unanswered);
	// S-105: frames with the agent's own screenshot are out of the numbers; their [Hitch] lines still list them
	const FString LeftOut = Frames.LeftOutCount > 0 ? FString::Printf(TEXT("; %d agent screenshot frame(s) left out"), Frames.LeftOutCount) : FString();
	return FString::Printf(TEXT("[FightPerf] %d frames: %.1f fps average (target 60), 1%% low %.1f fps; %d hitch(es) over %.0f ms (target 0); worst %.0f ms: %s; %s%s"),
						   Frames.FrameCount, Frames.AverageFps, Frames.OnePercentLowFps, Frames.OverStutterCount, STUTTER_FRAME_MS, Frames.WorstMs,
						   WorstNote.IsEmpty() ? TEXT("nothing noted") : *WorstNote, *Presses, *LeftOut);
}

FString WoRFrameTime::GetAnswerString(const FWoRInputAnswer &Answer)
{
	if (Answer.AnswerMs < 0.0)
	{
		return FString::Printf(TEXT("%s at %.0f ms: no change in %d ms"), *Answer.What, Answer.SentAtMs, ANSWER_WINDOW_MS);
	}
	return FString::Printf(TEXT("%s at %.0f ms: %.0f ms (target %.0f)"), *Answer.What, Answer.SentAtMs, Answer.AnswerMs, INPUT_ANSWER_TARGET_MS);
}

TArray<uint8> WoRFrameTime::DownsampleBrightness(const TArray<FColor> &Pixels, FIntPoint Size)
{
	TArray<uint8> Probe;
	if (Size.X <= 0 || Size.Y <= 0 || Pixels.Num() != Size.X * Size.Y)
	{
		return Probe;
	}
	Probe.Reserve(PROBE_GRID_WIDTH * PROBE_GRID_HEIGHT);
	for (int32 Row = 0; Row < PROBE_GRID_HEIGHT; ++Row)
	{
		const int32 Y = FMath::Min(Size.Y - 1, (Row * Size.Y + Size.Y / 2) / PROBE_GRID_HEIGHT);
		for (int32 Column = 0; Column < PROBE_GRID_WIDTH; ++Column)
		{
			const int32 X = FMath::Min(Size.X - 1, (Column * Size.X + Size.X / 2) / PROBE_GRID_WIDTH);
			const FColor &Pixel = Pixels[Y * Size.X + X];
			Probe.Add(static_cast<uint8>((Pixel.R + Pixel.G + Pixel.B) / 3));
		}
	}
	return Probe;
}

bool WoRFrameTime::HasPictureChanged(const TArray<uint8> &Before, const TArray<uint8> &After)
{
	if (Before.IsEmpty() || Before.Num() != After.Num())
	{
		return false;
	}
	int32 Moved = 0;
	for (int32 Index = 0; Index < Before.Num(); ++Index)
	{
		if (FMath::Abs(static_cast<int32>(Before[Index]) - static_cast<int32>(After[Index])) > CHANGE_BRIGHTNESS_DELTA)
		{
			++Moved;
		}
	}
	return Moved >= FMath::CeilToInt(Before.Num() * CHANGE_MIN_SHARE);
}

void FWoRFrameTimeLog::Reset()
{
	Samples.Reset();
	bStarted = false;
	bCaptureThisFrame = false;
}

void FWoRFrameTimeLog::OnFrameBegin(double NowSeconds)
{
	if (bStarted)
	{
		FWoRFrameSample Sample;
		Sample.AtMs = (LastFrameSeconds - StartSeconds) * WoRFrameTime::MS_PER_SECOND;
		Sample.DurationMs = (NowSeconds - LastFrameSeconds) * WoRFrameTime::MS_PER_SECOND;
		Sample.bOwnCapture = bCaptureThisFrame;
		Samples.Add(Sample);
	}
	else
	{
		bStarted = true;
		StartSeconds = NowSeconds;
	}
	LastFrameSeconds = NowSeconds;
	bCaptureThisFrame = false;
}

void FWoRFrameTimeLog::MarkOwnCapture()
{
	bCaptureThisFrame = true;
}

double FWoRFrameTimeLog::GetElapsedMs(double NowSeconds) const
{
	return bStarted ? (NowSeconds - StartSeconds) * WoRFrameTime::MS_PER_SECOND : 0.0;
}
