// TurnStateComponent.h
// B-228 (Design/CoopStateOwnership.md): the fight's turn state on the GameState, so every player's HUD and
// command menu read the same thing. The server copies it from UTurnManager (a per-instance subsystem that
// clients don't share) on every turn start, speed change and combat end (a new round is followed by a turn start); clients get it by replication and broadcast
// OnTurnStateChanged. With no GameState (headless specs), readers fall back to UTurnManager (FindTurnState).
// B-228b: a client builds its combat HUD the first time the replicated state shows combat on (UpdateClientCombatHUD).
// Debug: GetDebugString, `wor.Turn.PrintState`.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TurnStateComponent.generated.h"

class UTurnManager;

/** One slot of the replicated turn order. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FTurnStateSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Turn State")
	TObjectPtr<AActor> Actor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Turn State")
	bool bIsBonusTurn = false;
};

/** One combatant's team, so a client can tint allies and enemies. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FTurnStateTeam
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Turn State")
	TObjectPtr<AActor> Actor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Turn State")
	int32 Team = INDEX_NONE;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTurnStateChanged);

enum class EClientHUDStep : uint8
{
	None,
	Build,
	Teardown,
};

namespace ClientCombatHUD
{
	inline EClientHUDStep Next(bool bIsClient, bool bCombatActive, bool bBuilt)
	{
		if (!bIsClient)
		{
			return EClientHUDStep::None;
		}
		if (bCombatActive && !bBuilt)
		{
			return EClientHUDStep::Build;
		}
		return !bCombatActive && bBuilt ? EClientHUDStep::Teardown : EClientHUDStep::None;
	}
}

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UTurnStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTurnStateComponent();

	static UTurnStateComponent *Find(const UObject *WorldContext);

	void BindToTurnManager();
	void UnbindFromTurnManager();

	void RefreshFromTurnManager();

	UFUNCTION(BlueprintPure, Category = "Turn State")
	bool IsCombatActive() const { return bCombatActive; }
	UFUNCTION(BlueprintPure, Category = "Turn State")
	AActor *GetCurrentActor() const { return CurrentActor; }
	UFUNCTION(BlueprintPure, Category = "Turn State")
	int32 GetTurnNumber() const { return TurnNumber; }
	UFUNCTION(BlueprintPure, Category = "Turn State")
	bool GetCurrentTurnIsBonus() const { return bCurrentTurnIsBonus; }
	/** The next turns after the current one (up to TURN_STATE_PREVIEW_COUNT). */
	UFUNCTION(BlueprintPure, Category = "Turn State")
	const TArray<FTurnStateSlot> &GetUpcoming() const { return Upcoming; }
	/** Actor's team (0 = the local party side, as UTurnManager::GetActorTeam), INDEX_NONE if not in the fight. */
	UFUNCTION(BlueprintPure, Category = "Turn State")
	int32 GetActorTeam(const AActor *Actor) const;
	TArray<AActor *> GetTeamMembers(int32 Team) const;

	/** Fired on the server after a refresh and on clients when replicated state arrives. */
	UPROPERTY(BlueprintAssignable, Category = "Turn State")
	FOnTurnStateChanged OnTurnStateChanged;

	FString GetDebugString() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 InTurnNumber);
	UFUNCTION()
	void HandleSpeedChanged(AActor *Actor);
	UFUNCTION()
	void HandleCombatEnded(int32 FinalTurnCount);

	UFUNCTION()
	void OnRep_TurnState();

	void UpdateClientCombatHUD();

	bool bClientHUDBuilt = false;

	void UpdateClientCommandMenu();

	void CloseClientCommandMenu();

public:
	void ReopenClientCommandMenu();

private:
	int32 ClientMenuTurn = INDEX_NONE;

	/** B-228b: a client's own combat HUD (the orchestrator, which owns the server's, is server-only). */
	UPROPERTY(Transient)
	TObjectPtr<class UCombatHUD> ClientHUD;

	UTurnManager *GetTurnManager() const;

	// One OnRep function for the whole state.
	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	bool bCombatActive = false;
	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	TObjectPtr<AActor> CurrentActor = nullptr;
	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	int32 TurnNumber = 0;
	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	bool bCurrentTurnIsBonus = false;
	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	TArray<FTurnStateSlot> Upcoming;
	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	TArray<FTurnStateTeam> Teams;

	TWeakObjectPtr<UTurnManager> BoundTurnManager;
};
