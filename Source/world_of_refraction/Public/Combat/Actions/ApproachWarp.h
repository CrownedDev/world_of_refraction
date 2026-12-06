
#pragma once

#include "CoreMinimal.h"

class UAnimMontage;

struct WORLD_OF_REFRACTION_API FApproachBurst
{
	bool bHasWindow = false;
	float WindowStart = 0.0f;
	float WindowEnd = 0.0f;
	float HopRateScale = 1.0f;
	float TravelBefore = 0.0f;
	float TravelAfter = 0.0f;
	float WarpDistance = 0.0f;
	float BurstDistance = 0.0f;
	float BurstSpeed = 0.0f;
	bool bUseCameraCut = false;

	float GetWindowSeconds() const { return FMath::Max(WindowEnd - WindowStart, 0.0f); }
	FString ToString() const;
};

namespace ApproachWarp
{
	// TODO: tune (Q-424): the burst speed past which the camera cuts to the arrival instead of rushing along.
	constexpr float CAMERA_CUT_BURST_SPEED = 3500.0f;

	WORLD_OF_REFRACTION_API FVector GetStrikePosition(const FVector &Caster, const FVector &Target, float Range);

	/** S-74: how much farther out a sized target is struck from: its capsule radius grown by its scale (0 at 1.0 or for a non-character). */
	WORLD_OF_REFRACTION_API float GetSizeReach(const AActor *Target);

	/** S-74: how far a sized character's centre sits above our size's, so its feet stay on the floor (0 at 1.0 or for a non-character). */
	WORLD_OF_REFRACTION_API float GetSizeLift(const AActor *Actor);

	WORLD_OF_REFRACTION_API float GetApproachBurstSeconds();

	WORLD_OF_REFRACTION_API FApproachBurst MakeBurst(float Start, float End, float TravelBefore, float TravelAfter, float WarpDistance, float PlayRate,
													 float BurstSeconds = 0.0f);

	WORLD_OF_REFRACTION_API FApproachBurst Measure(const UAnimMontage *Montage, float WarpDistance, float PlayRate, float BurstSeconds = 0.0f);

	/** S-17b: when a moment PlainSeconds into the clip (its trigger time / play rate) really comes once the hop is slowed
	 *  to the burst (StretchHop): unchanged before the window, later by the slowed part of the window inside or after it. */
	WORLD_OF_REFRACTION_API float GetStretchedSeconds(const FApproachBurst &Burst, float PlainSeconds);
}
