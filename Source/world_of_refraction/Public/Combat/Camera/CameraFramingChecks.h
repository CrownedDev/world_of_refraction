
#pragma once

#include "CoreMinimal.h"
#include "Combat/Camera/CombatCameraTypes.h"

class AActor;
class UWorld;

namespace CameraFraming
{
	// TODO: tune in PIE.
	constexpr float SCREEN_MARGIN = 0.05f;

	// D-068
	constexpr float DEFAULT_ASPECT = 16.0f / 9.0f;

	constexpr float CAMERA_CLEARANCE_RADIUS = 20.0f;

	WORLD_OF_REFRACTION_API bool IsOnScreen(const FTransform &Camera, float FovDegrees, float Aspect, const FVector &Point, float Margin = SCREEN_MARGIN);

	constexpr float THIRD_LINE = 1.0f / 3.0f;

	WORLD_OF_REFRACTION_API bool ProjectToScreen(const FTransform &Camera, float FovDegrees, float Aspect, const FVector &Point, FVector2D &OutScreen);

	WORLD_OF_REFRACTION_API FString GetThirdsCell(const FVector2D &Screen);

	WORLD_OF_REFRACTION_API TArray<FVector> GetRequiredPoints(ECameraShotMoment Moment, const FCameraShotContext &Context);

	WORLD_OF_REFRACTION_API bool IsLineClear(const UWorld *World, const FVector &From, const FVector &To, const TArray<const AActor *> &Ignored);

	WORLD_OF_REFRACTION_API bool IsCameraClear(const UWorld *World, const FVector &Location, float Radius = CAMERA_CLEARANCE_RADIUS);

	struct WORLD_OF_REFRACTION_API FFramingReport
	{
		int32 PointsChecked = 0;
		int32 PointsOffScreen = 0;
		int32 LinesBlocked = 0;
		bool bCameraClear = true;

		bool IsGood() const { return PointsOffScreen == 0 && LinesBlocked == 0 && bCameraClear; }
		FString ToString() const;
	};

	WORLD_OF_REFRACTION_API FFramingReport CheckShot(const UWorld *World, ECameraShotMoment Moment, const FCameraShot &Shot,
													 const FCameraShotContext &Context, const TArray<const AActor *> &Ignored,
													 float Aspect = DEFAULT_ASPECT);
}
