// FrameTimeStats.h
// B-576 (D-251): how smooth a run was. Pure maths, no engine hooks, so the agent play tool (editor) and the console
// recorder (any non-shipping build, packaged too) share one set of numbers and one headless spec.
// Targets (HandsOffPlan.md "Smoothness"): 60 fps (16.7 ms a frame), no frame over 50 ms, a key answered within 100 ms.
// Written unbuilt in a cloud session.

#pragma once

#include "CoreMinimal.h"

#include "FrameTimeStats.generated.h"

namespace WoRFrameTime
{
	constexpr double MS_PER_SECOND = 1000.0;
	/** A frame longer than this missed 60 fps (D-068). */
	constexpr double TARGET_FRAME_MS = 16.7;
	/** A frame longer than this is a stutter: three missed frames at 60 fps. */
	constexpr double STUTTER_FRAME_MS = 50.0;
	/** A key should show its answer within this (Nielsen's "feels instant" limit). */
	constexpr double INPUT_ANSWER_TARGET_MS = 100.0;
	/** The slowest frames listed by name in a summary; the counts cover all of them. */
	constexpr int32 MAX_LISTED_STALLS = 10;
	/** The picture is compared as a grid of this many sample points (not every pixel: it runs every frame). */
	constexpr int32 PROBE_GRID_WIDTH = 32;
	constexpr int32 PROBE_GRID_HEIGHT = 18;
	/** A sample point counts as changed when its brightness moved by more than this (of 255). */
	constexpr int32 CHANGE_BRIGHTNESS_DELTA = 8;
	/** The picture counts as changed when this share of its sample points changed (about 6 of 576): one blinking
	 *  cursor or a clock does not answer a key. */
	constexpr double CHANGE_MIN_SHARE = 0.01;
	/** An input not answered by a changed picture in this long is reported as unanswered. */
	constexpr int32 ANSWER_WINDOW_MS = 500;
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

namespace WoRFrameTime
{
	/** Counts, averages and the worst frames of Samples; a sample with bOwnCapture is left out. */
	WORLD_OF_REFRACTION_API FWoRFrameTimeSummary Summarise(const TArray<FWoRFrameSample> &Samples);

	/** The summary as lines for the log and the screen, with the target beside each number. */
	WORLD_OF_REFRACTION_API FString GetSummaryString(const FWoRFrameTimeSummary &Summary);

	/** One line for an input's answer time: "KeyDown Tab: 48 ms (target 100)" or "... no change in 500 ms". */
	WORLD_OF_REFRACTION_API FString GetAnswerString(const FWoRInputAnswer &Answer);

	/** Brightness of a grid of sample points (PROBE_GRID_WIDTH x PROBE_GRID_HEIGHT) taken evenly over a picture of
	 *  Size; empty when the picture is empty or does not match its size. */
	WORLD_OF_REFRACTION_API TArray<uint8> DownsampleBrightness(const TArray<FColor> &Pixels, FIntPoint Size);

	/** True when enough sample points moved between two probes (CHANGE_MIN_SHARE of them by more than
	 *  CHANGE_BRIGHTNESS_DELTA); false for probes of different lengths or empty ones. */
	WORLD_OF_REFRACTION_API bool HasPictureChanged(const TArray<uint8> &Before, const TArray<uint8> &After);
}

/**
 * Records frame durations from begin-of-frame times. Feed it the real clock once per frame; the frame before the
 * first has no length, so the first call only starts it. A frame in which the caller took its own picture is marked.
 */
class WORLD_OF_REFRACTION_API FWoRFrameTimeLog
{
public:
	void Reset();

	/** One frame has begun at NowSeconds (a monotonic clock). The previous frame's duration is stored now. */
	void OnFrameBegin(double NowSeconds);

	/** The tool took a picture in the frame that is running: its length will be marked, not counted. */
	void MarkOwnCapture();

	const TArray<FWoRFrameSample> &GetSamples() const { return Samples; }

	/** Milliseconds from the run's first frame to NowSeconds. */
	double GetElapsedMs(double NowSeconds) const;

private:
	TArray<FWoRFrameSample> Samples;
	double StartSeconds = 0.0;
	double LastFrameSeconds = 0.0;
	bool bStarted = false;
	bool bCaptureThisFrame = false;
};
