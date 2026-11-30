// D-212

#pragma once

#include "CoreMinimal.h"

class UBattleTransitionData;

namespace BattleTransition
{
	inline constexpr float OVERSCAN = 0.04f;

	inline constexpr float MAX_STEP_SECONDS = 0.05f;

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

		void Start();
		bool Freeze();
		bool Arrive(const UBattleTransitionData &Data);
		bool Release();
		void Reset();

		bool Advance(float DeltaSeconds, const UBattleTransitionData &Data);

		float GetPictureAlpha(const UBattleTransitionData &Data) const;
	};

	WORLD_OF_REFRACTION_API const TCHAR *GetStateName(EState State);
}
