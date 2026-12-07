// D-212

#pragma once

#include "CoreMinimal.h"

class UBattleTransitionData;

namespace BattleTransition
{
	inline constexpr float OVERSCAN = 0.04f;

	inline constexpr float MAX_STEP_SECONDS = 0.05f;
	/** S-106: the shards' hold slows to rest over this long before a map change that is due, so the load's still frame
	 *  doesn't stop them dead. */
	inline constexpr float HOLD_EASE_SECONDS = 0.3f;
	/** S-109: after the arrival settle the picture stays up until this many frames in a row ran within the 50 ms bar, so
	 *  the battle's first draws (HUD, pawns, materials) stall behind it, not on screen. */
	inline constexpr int32 ARRIVAL_SMOOTH_FRAMES = 3;
	inline constexpr float ARRIVAL_SMOOTH_FRAME_SECONDS = 0.05f;
	/** S-109: the longest the picture waits for smooth frames past the settle. */
	inline constexpr float MAX_ARRIVAL_EXTRA_HOLD_SECONDS = 0.75f;

	struct FShard
	{
		FVector2D Corners[3];
		FVector2D Centroid = FVector2D::ZeroVector;
		FVector2D Outward = FVector2D(1.0, 0.0);
		float Delay = 0.0f;
		float RandomA = 0.0f;
		float RandomB = 0.0f;
		FVector TumbleAxis = FVector::RightVector;
	};

	struct FShardPose
	{
		FVector2D WallOffset = FVector2D::ZeroVector;
		float TowardCamera = 0.0f;
		FQuat Rotation = FQuat::Identity;
	};

	struct FShardMesh
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
	};

	WORLD_OF_REFRACTION_API FVector2D UVToWall(const FVector2D &UV, float Aspect);

	WORLD_OF_REFRACTION_API double GetWallX(const FVector2D &ViewTangents, float Aspect);

	WORLD_OF_REFRACTION_API TArray<FShard> BuildShards(int32 Seed, const FVector2D &HitUV, float Aspect,
													   const UBattleTransitionData &Data);

	WORLD_OF_REFRACTION_API FShardPose EvaluatePose(const FShard &Shard, const UBattleTransitionData &Data,
													float Elapsed, float ReleaseElapsed);

	WORLD_OF_REFRACTION_API float GetLookAlpha(const UBattleTransitionData &Data, float Elapsed, float ReleaseElapsed);

	struct FPrismLight
	{
		float Flash = 0.0f;
		float LightReach = 0.0f;
		float EdgeGlow = 0.0f;
	};

	WORLD_OF_REFRACTION_API FPrismLight EvaluatePrismLight(const UBattleTransitionData &Data, float Elapsed);

	WORLD_OF_REFRACTION_API float GetShardHue(const FShard &Shard);

	WORLD_OF_REFRACTION_API FShardMesh BuildShardMesh(const FShard &Shard, float Aspect, const UBattleTransitionData &Data);

	enum class EState : uint8
	{
		Idle,
		Playing,
		Frozen,
		Arriving,
		Releasing
	};

	struct WORLD_OF_REFRACTION_API FClock
	{
		EState State = EState::Idle;
		float Elapsed = 0.0f;
		float ReleaseElapsed = 0.0f;
		float SettleRemaining = 0.0f;
		/** S-106: seconds since contact on the real clock (Elapsed is the shards' own, eased). S-109: every frame's full time, not
		 *  the capped step, so it keeps pace with the game timer that starts the map change. */
		float RealElapsed = 0.0f;
		/** S-109: seconds since arrival (capped steps, as the settle), and frames in a row within ARRIVAL_SMOOTH_FRAME_SECONDS */
		float ArrivalHeld = 0.0f;
		int32 SmoothFrames = 0;
		/** S-106: when the map change is due, in real seconds since contact; below 0: not known, no ease */
		float MapChangeDueAt = -1.0f;

		void Start();
		bool Freeze();
		bool Arrive(const UBattleTransitionData &Data);
		bool Release();
		void Reset();

		bool Advance(float DeltaSeconds, const UBattleTransitionData &Data);

		float GetPictureAlpha(const UBattleTransitionData &Data) const;

		/** S-106: how fast the shards' time runs while playing: 1, easing to 0 at the map change that is due (never during
		 *  the crack and break). */
		float GetHoldRate(const UBattleTransitionData &Data) const;
	};

	WORLD_OF_REFRACTION_API const TCHAR *GetStateName(EState State);
}
