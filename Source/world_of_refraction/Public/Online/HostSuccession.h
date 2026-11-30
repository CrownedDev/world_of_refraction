// HostSuccession.h
// B-234b part 1 (D-103, Q-234b): when the host drops, the next player in join order hosts from their checkpoint copy
// (B-234) and the others find and rejoin that player's session. The host replicates the join order
// (AWoRGameState::HostOrder); every client keeps the last order it saw here, so it still knows it once the host is
// gone. On a lost connection the game travels to the default map; when that world is up, everyone leaves the dead
// session; the successor then hosts (UWoRSessionSubsystem::HostSession) and, once hosting works, adopts its copy
// (USaveSubsystem::AdoptCheckpoint; the hub's run resume reopens the trial at the last checkpoint, so the fight is
// exited); the others search for its session and join it. A planned hand-over at a rest spot
// (B-234c) runs the same path: the host saves, tells everyone, leaves and rejoins the next host as a client. The
// old host's claimed seats are AI until it rejoins (the copy's party has no claims).
// Debug: wor.Coop.PrintSuccession (GetSuccessionString), wor.Coop.SimulateHostDrop.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TimerHandle.h"
#include "HostSuccession.generated.h"

class UNetDriver;
class UWorld;

namespace WoRHostSuccession
{
	// Q-234b
	constexpr float REJOIN_RETRY_SECONDS = 3.0f;
	constexpr int32 REJOIN_MAX_TRIES = 10;

	// Q-234b
	constexpr float TAKE_OVER_DELAY_SECONDS = 1.0f;

	constexpr float PLANNED_LEAVE_DELAY_SECONDS = 2.0f;

	WORLD_OF_REFRACTION_API bool CanHandOverFrom(ENetMode NetMode, int32 PlayersKnown);

	// Q-234b
	WORLD_OF_REFRACTION_API FString PickNextHost(const TArray<FString> &Order, const FString &OldHost);

	WORLD_OF_REFRACTION_API bool IsHostLoss(ENetworkFailure::Type FailureType);

	constexpr int32 NO_JOIN_SEQUENCE = INDEX_NONE;

	WORLD_OF_REFRACTION_API int32 NextJoinSequence(const TArray<int32> &Held);

	WORLD_OF_REFRACTION_API TArray<FString> OrderByJoinSequence(TArray<TPair<FString, int32>> Players);
}

/** What this machine does after the host dropped. */
UENUM()
enum class EHostHandOverStep : uint8
{
	None,
	/** Waiting for the default map to load before hosting from the copy. */
	TakeOverPending,
	/** HostSession started; the copy is adopted when it succeeds (then the step is None again). */
	Hosting,
	/** Searching for the new host's session, or joining it (None again once travelling). */
	Rejoining,
	/** No copy, nobody left, or the new host never appeared. */
	GaveUp
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnHostHandOverStepChanged, EHostHandOverStep);

UCLASS()
class WORLD_OF_REFRACTION_API UWoRHostHandOverSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase &Collection) override;
	virtual void Deinitialize() override;

	void NoteHostOrder(const TArray<FString> &Order);

	const TArray<FString> &GetKnownOrder() const { return KnownOrder; }
	EHostHandOverStep GetStep() const { return Step; }
	const FString &GetNextHost() const { return NextHost; }
	bool IsPlanned() const { return bPlanned; }
	int32 GetRejoinTries() const { return RejoinTries; }
	bool IsLeavePending() const { return bPlannedLeavePending; }

	FOnHostHandOverStepChanged OnStepChanged;

	void StopWaiting();

	FString GetLocalPlayerId() const;

	bool BeginHandOver();

	bool BeginPlannedHandOver(UWorld *World);

	void HandlePlannedHandOver(UWorld *World);

	FString GetSuccessionString() const;

private:
	void HandleNetworkFailure(UWorld *World, UNetDriver *NetDriver, ENetworkFailure::Type FailureType, const FString &Error);
	void HandleWorldActorsInitialized(const struct FActorsInitializedParams &Params);
	void ContinueHandOver(UWorld *World);
	void StartHosting();
	void HandleSessionCreated(bool bSucceeded);
	void TryRejoin();
	void HandleSessionsFound();
	void HandleSessionJoined(bool bSucceeded);
	void FinishRejoin();
	void StartRejoinTimer();
	void SetStep(EHostHandOverStep NewStep);

	TArray<FString> KnownOrder;
	bool bPlanned = false;
	FString OldHost;
	FString NextHost;
	EHostHandOverStep Step = EHostHandOverStep::None;
	int32 RejoinTries = 0;

	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle WorldInitHandle;
	FDelegateHandle WorldCleanupHandle;
	bool bPlannedLeavePending = false;
	FDelegateHandle SessionsFoundHandle;
	FDelegateHandle SessionCreatedHandle;
	FDelegateHandle SessionJoinedHandle;
	FTimerHandle RetryTimer;
};
