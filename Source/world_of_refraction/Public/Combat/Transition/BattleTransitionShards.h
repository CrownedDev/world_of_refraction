// D-212

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/Transition/BattleTransitionMath.h"
#include "BattleTransitionShards.generated.h"

class UBattleTransitionData;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UProceduralMeshComponent;
class UTexture;
class UTextureRenderTarget2D;
struct FMinimalViewInfo;

UCLASS(NotPlaceable, Transient)
class WORLD_OF_REFRACTION_API ABattleTransitionShards : public AActor
{
	GENERATED_BODY()

public:
	ABattleTransitionShards();

	static bool GetLocalCameraView(const UWorld *World, FMinimalViewInfo &OutView);

	void CaptureFrame(UTextureRenderTarget2D *Target, const UBattleTransitionData &InData);

	void Build(const UBattleTransitionData &InData, int32 Seed, const FVector2D &HitUV, float InAspect, UTexture *Frame);

	void ApplyClock(float Elapsed, float ReleaseElapsed);

	int32 GetShardCount() const { return Shards.Num(); }

	virtual void Tick(float DeltaSeconds) override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> Lens;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> ShardMeshes;

	/** The one material every shard shares; the prism light's parameters are set on it each frame (B-500b). */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ShardMaterial;

	UPROPERTY()
	TObjectPtr<const UBattleTransitionData> Data;

	TArray<BattleTransition::FShard> Shards;

	TArray<FVector2D> ShardHomes;

	float Aspect = 1.0f;
};
