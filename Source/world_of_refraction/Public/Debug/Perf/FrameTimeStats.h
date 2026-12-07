// D-251

#pragma once

#include "CoreMinimal.h"

#include "FrameTimeStats.generated.h"

namespace WoRFrameTime
{
	constexpr double MS_PER_SECOND = 1000.0;
	// D-068
	constexpr double TARGET_FRAME_MS = 16.7;
	constexpr double STUTTER_FRAME_MS = 50.0;
	constexpr double INPUT_ANSWER_TARGET_MS = 100.0;
	constexpr int32 MAX_LISTED_STALLS = 10;
	constexpr int32 PROBE_GRID_WIDTH = 32;
	constexpr int32 PROBE_GRID_HEIGHT = 18;
	constexpr int32 CHANGE_BRIGHTNESS_DELTA = 8;
	constexpr double CHANGE_MIN_SHARE = 0.01;
	constexpr int32 ANSWER_WINDOW_MS = 500;
	// S-94: the 1% low is the average of the slowest 1% of frames (at least one)
	constexpr double LOW_FRAME_SHARE = 0.01;
}

/** One frame: when it began (ms after the run's start), how long it took, and whether the tool's own screenshot or
 *  picture probe ran in it, so the cost of measuring is not reported as a stutter. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWoRFrameSample
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double AtMs = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double DurationMs = 0.0;

	/** The tool took a picture in this frame: left out of the numbers. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	bool bOwnCapture = false;
};

/** The frame times of a run, in numbers. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWoRFrameTimeSummary
{
	GENERATED_BODY()

	/** Frames counted (the tool's own capture frames are not). */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	int32 FrameCount = 0;

	/** Frames left out because the tool took a picture in them. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	int32 LeftOutCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double AverageMs = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double AverageFps = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double WorstMs = 0.0;

	/** S-94: the fps of the slowest 1% of frames (their average). */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double OnePercentLowFps = 0.0;

	/** Frames over 16.7 ms. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	int32 OverTargetCount = 0;

	/** Frames over 50 ms. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	int32 OverStutterCount = 0;

	/** The slowest frames that went over 50 ms, slowest first: when, and how long. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	TArray<FWoRFrameSample> Stalls;
};

/** The time from one input to the first picture that changed. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWoRInputAnswer
{
	GENERATED_BODY()

	/** What was sent, e.g. "KeyDown Tab". */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	FString What;

	/** Milliseconds after the run's start that it was sent. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double SentAtMs = 0.0;

	/** Milliseconds from the input to the first changed picture; negative when none changed in the window. */
	UPROPERTY(BlueprintReadOnly, Category = "WoRFrameTime")
	double AnswerMs = -1.0;
};

/** S-94: a fight's presses answered (FWoRInputAnswer per press; negative AnswerMs: no response in the window). */
struct WORLD_OF_REFRACTION_API FWoRResponseSummary
{
	int32 Answered = 0;
	int32 Unanswered = 0;
	double AverageMs = 0.0;
	double MaxMs = 0.0;
	FString MaxWhat;
	/** Answers over the 100 ms target. */
	int32 OverTargetCount = 0;
};

namespace WoRFrameTime
{
	WORLD_OF_REFRACTION_API FWoRResponseSummary SummariseResponses(const TArray<FWoRInputAnswer> &Answers);

	/** S-94: the one line at a fight's end: fps, 1% low, hitches over 50 ms, the worst frame and what ran in it, and the presses' answers. */
	WORLD_OF_REFRACTION_API FString GetFightReportString(const FWoRFrameTimeSummary &Frames, const FString &WorstNote, const FWoRResponseSummary &Responses);

	WORLD_OF_REFRACTION_API FWoRFrameTimeSummary Summarise(const TArray<FWoRFrameSample> &Samples);

	WORLD_OF_REFRACTION_API FString GetSummaryString(const FWoRFrameTimeSummary &Summary);

	WORLD_OF_REFRACTION_API FString GetAnswerString(const FWoRInputAnswer &Answer);

	WORLD_OF_REFRACTION_API TArray<uint8> DownsampleBrightness(const TArray<FColor> &Pixels, FIntPoint Size);

	WORLD_OF_REFRACTION_API bool HasPictureChanged(const TArray<uint8> &Before, const TArray<uint8> &After);
}

class WORLD_OF_REFRACTION_API FWoRFrameTimeLog
{
public:
	void Reset();

	void OnFrameBegin(double NowSeconds);

	void MarkOwnCapture();

	const TArray<FWoRFrameSample> &GetSamples() const { return Samples; }

	double GetElapsedMs(double NowSeconds) const;

private:
	TArray<FWoRFrameSample> Samples;
	double StartSeconds = 0.0;
	double LastFrameSeconds = 0.0;
	bool bStarted = false;
	bool bCaptureThisFrame = false;
};
