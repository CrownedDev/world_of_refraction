// D-255

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"

namespace WoRCameraRules
{
	// D-255
	constexpr float FIELD_PITCH_UP_MAX = 10.0f;
	constexpr float FIELD_PITCH_DOWN_MAX = 55.0f;
	// D-255
	constexpr float CONTACT_YAW_HALF_RANGE = 30.0f;
	constexpr float CONTACT_PITCH_HALF_RANGE = 10.0f;

	struct FLookLimits
	{
		float PitchMin = -FIELD_PITCH_DOWN_MAX;
		float PitchMax = FIELD_PITCH_UP_MAX;
		float YawMin = 0.0f;
		float YawMax = 359.999f;
	};

	inline FLookLimits Read(const APlayerCameraManager &Camera)
	{
		return {Camera.ViewPitchMin, Camera.ViewPitchMax, Camera.ViewYawMin, Camera.ViewYawMax};
	}

	inline void Apply(APlayerCameraManager &Camera, const FLookLimits &Limits)
	{
		Camera.ViewPitchMin = Limits.PitchMin;
		Camera.ViewPitchMax = Limits.PitchMax;
		Camera.ViewYawMin = Limits.YawMin;
		Camera.ViewYawMax = Limits.YawMax;
	}

	// D-255
	inline void ApplyFieldLimits(APlayerCameraManager &Camera)
	{
		FLookLimits Limits = Read(Camera);
		Limits.PitchMin = -FIELD_PITCH_DOWN_MAX;
		Limits.PitchMax = FIELD_PITCH_UP_MAX;
		Apply(Camera, Limits);
	}

	// D-255
	inline FLookLimits MakeContactLimits(const FRotator &Look, const FLookLimits &Field)
	{
		const float Pitch = FRotator::NormalizeAxis(Look.Pitch);
		const float Yaw = FRotator::ClampAxis(Look.Yaw);
		FLookLimits Limits;
		Limits.PitchMin = FMath::Max(Pitch - CONTACT_PITCH_HALF_RANGE, Field.PitchMin);
		Limits.PitchMax = FMath::Max(FMath::Min(Pitch + CONTACT_PITCH_HALF_RANGE, Field.PitchMax), Limits.PitchMin);
		Limits.YawMin = Yaw - CONTACT_YAW_HALF_RANGE;
		Limits.YawMax = Yaw + CONTACT_YAW_HALF_RANGE;
		return Limits;
	}
}
