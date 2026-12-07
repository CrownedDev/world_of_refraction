// D-212

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Combat/Transition/BattleTransitionMath.h"
#include "BattleTransitionSubsystem.generated.h"

class ABattleTransitionShards;
class SWidget;
class UBattleTransitionData;
class UTextureRenderTarget2D;
struct FWorldContext;

UCLASS()
class WORLD_OF_REFRACTION_API UBattleTransitionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UBattleTransitionSubsystem *Get(const UObject *WorldContext);

	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	void Play(const FVector &HitWorldLocation);

	void PlayAtScreen(const FVector2D &InHitUV);

	void Release();

	/** S-106: the map change is due in this long (the encounter's join window); the shards ease to rest before it. */
	void ExpectMapChangeIn(float Seconds);

	void Cancel();

	bool TickShards(ABattleTransitionShards &Caller, float DeltaSeconds);

	/** The shards actor left play: back to Idle unless that was the planned hand-off to the picture (Frozen). */
	void HandleShardsEnded(const ABattleTransitionShards &Caller);

	const BattleTransition::FClock &GetClock() const { return Clock; }
	int32 GetShardCount() const;
	bool HasPicture() const { return PictureWidget.IsValid(); }
	bool HasFrame() const { return Frame != nullptr; }

private:
	void HandlePreLoadMap(const FWorldContext &WorldContext, const FString &MapName);
	void HandleSeamlessTravelStart(UWorld *World, const FString &MapName);
	void HandlePostLoadMap(UWorld *World);
	void HandleTravelFailure(UWorld *World, ETravelFailure::Type FailureType, const FString &Reason);

	void FreezeForTravel();

	bool WatchTravel(float DeltaSeconds);

	void EndRun();

	bool SpawnShards(UWorld &World, bool bCaptureFrame);
	void ShowPicture();
	void RemovePicture();
	float GetPictureAlpha() const;

	UPROPERTY()
	TObjectPtr<const UBattleTransitionData> Data;

	/** The frame at contact, shown on the shards. */
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> Frame;

	TWeakObjectPtr<ABattleTransitionShards> Shards;

	TSharedPtr<SWidget> PictureWidget;

	FTSTicker::FDelegateHandle WatchHandle;
	double FrozenAtSeconds = 0.0;

	BattleTransition::FClock Clock;
	int32 Seed = 0;
	FVector2D HitUV = FVector2D(0.5, 0.5);
	float Aspect = 1.0f;
};
