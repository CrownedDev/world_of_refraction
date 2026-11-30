// WoRGameState.h
// B-227 (Design/CoopStateOwnership.md): the replicated state every player of a level shares. Set as
// GameStateClass by the C++ game modes (a Blueprint game mode must pick it too). B-228: the turn state
// (UTurnStateComponent); B-232 the run state. B-234b: the players' join order, host first (HostOrder), so a client
// still knows who hosts next once the host drops (UWoRHostHandOverSubsystem).
// Debug: GetDebugString, `wor.GameState.Print`.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Trial/ReviveVote.h"
#include "WoRGameState.generated.h"

class UTurnStateComponent;
class URunStateComponent;
class AWoRPlayerState;

// Q-187e
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnReviveVoteChanged);

UCLASS()
class WORLD_OF_REFRACTION_API AWoRGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AWoRGameState();

	UTurnStateComponent *GetTurnState() const { return TurnState; }

	// Q-21
	URunStateComponent *GetRunState() const { return RunState; }

	FString GetDebugString() const;

	const TArray<FString> &GetHostOrder() const { return HostOrder; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
	virtual void AddPlayerState(APlayerState *PlayerState) override;
	virtual void RemovePlayerState(APlayerState *PlayerState) override;

	void UpdateHostOrder(APlayerState *PlayerState, bool bJoined);

	// Q-187e
	EReviveVoteResult StartReviveVote(AWoRPlayerState *Starter);

	void CastReviveVote(const AWoRPlayerState *Voter, bool bYes);

	bool IsPlayerInBattle(const APlayerState *Player) const;

	const FReviveVote &GetReviveVote() const { return ReviveVoteState; }

	UPROPERTY(BlueprintAssignable, Category = "Revive Vote")
	FOnReviveVoteChanged OnReviveVoteChanged;

	FString GetReviveVoteString() const;

private:
	UFUNCTION()
	void OnRep_ReviveVote();

	void TickReviveVote();

	void FinishReviveVoteStep(const FReviveVote &Before, EReviveVoteResult Result);

	void CloseReviveVote(EReviveVoteResult Result);

	void ReviveAfterVote();

	void TellEveryone(const FText &Message);

	bool IsAnyFightActive() const;

	bool bReviveWaitsForFight = false;

	UPROPERTY(ReplicatedUsing = OnRep_ReviveVote)
	FReviveVote ReviveVoteState;

	FTimerHandle ReviveVoteTimer;

	UFUNCTION()
	void OnRep_HostOrder();

	UPROPERTY(ReplicatedUsing = OnRep_HostOrder)
	TArray<FString> HostOrder;

	UPROPERTY(VisibleAnywhere, Category = "Turn State")
	TObjectPtr<UTurnStateComponent> TurnState;

	UPROPERTY(VisibleAnywhere, Category = "Run State")
	TObjectPtr<URunStateComponent> RunState;
};
