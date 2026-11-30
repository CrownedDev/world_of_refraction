
#pragma once

#include "CoreMinimal.h"

namespace WoRMenuFeel
{
	constexpr float HOLD_REPEAT_FIRST_SECONDS = 0.35f;
	constexpr float HOLD_REPEAT_NEXT_SECONDS = 0.09f;
	constexpr float HIGHLIGHT_FADE_SECONDS = 0.09f;
	constexpr float PRESS_SECONDS = 0.08f;
	constexpr float PRESS_OFFSET = 2.0f;
	constexpr float PRESS_DARKEN = 0.7f;
	constexpr float SCROLL_GLIDE_SECONDS = 0.12f;
	constexpr float MOVE_SOUND_START_SECONDS = 0.125f;

	inline float EaseOut(float Alpha)
	{
		const float Left = 1.0f - FMath::Clamp(Alpha, 0.0f, 1.0f);
		return 1.0f - Left * Left * Left;
	}
}

enum class EWoRMenuCue : uint8
{
	None,
	Move,
	Confirm,
	Back,
	Refused
};

struct FWoRHoldRepeat
{
	float HeldSeconds = 0.0f;
	int32 Fired = 0;

	void Start()
	{
		HeldSeconds = 0.0f;
		Fired = 0;
	}

	int32 Advance(float DeltaSeconds)
	{
		HeldSeconds += FMath::Max(DeltaSeconds, 0.0f);
		const int32 Due = HeldSeconds < WoRMenuFeel::HOLD_REPEAT_FIRST_SECONDS
							  ? 0
							  : 1 + FMath::FloorToInt32((HeldSeconds - WoRMenuFeel::HOLD_REPEAT_FIRST_SECONDS) / WoRMenuFeel::HOLD_REPEAT_NEXT_SECONDS);
		const int32 New = Due - Fired;
		Fired = Due;
		return New;
	}
};
