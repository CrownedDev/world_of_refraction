// RunStateComponent.h
// B-232 (D-129 two-player slice, Design/CoopStateOwnership.md): the run state every player shares and the side's
// roster, on the GameState. The server copies them from UTrialRunSubsystem and UPartySessionSubsystem (they keep the
// run across level travel; a GameState lives for one level) when the level starts; clients get them by replication.
// Reads go through the static Get* helpers: the GameState's copy when there is one, else the subsystem (standalone,
// headless specs), so every caller has one path.
// Seats (Q-21-audit, D-150): a member a player claimed (AWoRPlayerState::ClaimCharacter) is that player's; an AI seat
// is AI; in multiplayer every slot is one or the other (no unclaimed members, D-150: an unclaimed one falls to the host).
// The B-232 rotation (RotationIndex, NoteTurnTaken, ResetRotation) is OBSOLETE (B-360): kept until Crown's PIE.
// Joining mid-run (D-150): a player asks for a seat (RequestJoin); the host picks the AI seat it replaces (AcceptJoin:
// `wor.Party.AcceptJoin`, or the placeholder `wor.UI.JoinSeat`); that member's gear and pouch go to the host.
// B-232d: the run's found features, memories and unspent levels join it (PullRunProgress on each change).
// B-233b (Q-233b): in a run a new friend is seated only while the party is at a rest spot (UTrialRunSubsystem::
// IsAtRestSpot: rested there, not yet walked away). A friend who leaves (its connection logs out) drops out: its members become AI seats held for it (in a
// fight the host commands them until it ends, then they turn AI); seated again on a held seat, it takes its own member
// back with its gear, anywhere outside a fight.
// Debug: GetDebugString, `wor.Run.PrintState`, `wor.Party.PrintJoinRequests`.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/PlayerPicks.h"
#include "Trial/TrialGate.h"
#include "RunStateComponent.generated.h"

class ACombatCharacter;
class AController;
class AGameStateBase;
class APlayerState;
class UCharacterData;
class UParty;
class UTrialData;
class UMemoryData;

namespace RunJoinRules
{
	// Q-233b
	WORLD_OF_REFRACTION_API bool CanSeatJoiner(bool bInRun, bool bHostAtRestSpot, bool bOwnHeldSeat);
}

/** D-150: a player waiting to join the run with its own character; the host picks the AI seat it takes. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FRunJoinRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	int32 PlayerId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	TObjectPtr<UCharacterData> Character = nullptr;

	/** Empty: the leader's pawn class. */
	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	TSoftClassPtr<ACombatCharacter> PawnClass;

	/** B-561 (stage 5): a guest's own character, built from these picks on the host; its member keeps them. */
	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	FPlayerPicks Picks;
};

/** B-232d: one character's pillar levels waiting to be placed this run, as replicated. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FRunUnspentLevels
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	FName CharacterKey;

	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	int32 Count = 0;
};

/** One member of the side's roster. Who claims it is read from the players' PlayerStates. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FRunRosterEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	TObjectPtr<UCharacterData> Character = nullptr;

	/** Set before the fight by the party leader, fixed during it (Q-21-audit): B-346's AI seat (FPartyMember::bAISeat). */
	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	bool bAISeat = false;

	/** The party member (FPartyMember::MemberId), so two copies of one character are two entries with their own commanders. */
	UPROPERTY(BlueprintReadOnly, Category = "Run State")
	FGuid MemberId;
};

UCLASS(ClassGroup = (Trial), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API URunStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URunStateComponent();

	static URunStateComponent *Find(const UObject *WorldContext);

	void PullFromSubsystems();

	void PullRunProgress();

	void RefreshRoster();

	// OBSOLETE (B-360, D-150: no rotation; delete after PIE).
	void ResetRotation();

	static UTrialData *GetActiveTrial(const UObject *WorldContext);
	static int32 GetRunSeed(const UObject *WorldContext);
	static bool IsEncounterBeaten(const UObject *WorldContext, FName EncounterId);
	static bool HasFoundFeature(const UObject *WorldContext, FName FeatureId);
	static TArray<UMemoryData *> GetRunMemories(const UObject *WorldContext);
	static int32 GetUnspentLevels(const UObject *WorldContext, FName CharacterKey);

	const TArray<FName> &GetFoundFeatureIds() const { return FoundFeatureIds; }

	// Q-21

	void SetRoster(const TArray<FRunRosterEntry> &InRoster);
	const TArray<FRunRosterEntry> &GetRoster() const { return Roster; }

	const FRunRosterEntry *FindRosterEntry(const AActor *Member) const;

	TArray<int32> GetSidePlayerIds() const;

	// D-150
	int32 GetCommander(const AActor *Member) const;

	// D-150
	bool RequestJoin(APlayerState *Joiner, UCharacterData *Character, TSoftClassPtr<ACombatCharacter> PawnClass);

	bool RequestJoinWithPicks(APlayerState *Joiner, const FPlayerPicks &Picks);
	bool AcceptJoin(int32 PlayerId, int32 ReplaceSlot);
	bool RefuseJoin(int32 PlayerId);
	const TArray<FRunJoinRequest> &GetJoinRequests() const { return JoinRequests; }
	FSimpleMulticastDelegate OnJoinRequestsChanged;
	TArray<int32> GetFreeAISeats() const;

	bool CanSeatNewJoinerNow() const;
	void HandlePlayerLeft(APlayerState *Leaver);
	FString GetHeldFor(const FGuid &MemberId) const;

	bool IsCommandedBy(const AActor *Member, const AController *Sender) const;

	// OBSOLETE (B-360, D-150: no rotation; delete after PIE).
	void NoteTurnTaken(const AActor *Member);

	int32 GetRotationIndex() const { return RotationIndex; }

	FString GetDebugString() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

private:
	UFUNCTION()
	void HandlePartyChanged(UParty *Party);

	void HandleLogout(class AGameModeBase *GameMode, AController *Exiting);
	/** B-233b: a fight with seats waiting to turn AI ended. */
	UFUNCTION()
	void HandleCombatEndedForDrops(int32 FinalTurnCount);
	void ApplyPendingSeatDrops();
	bool DropToAISeat(const FGuid &MemberId);
	FDelegateHandle LogoutHandle;

	int32 GetClaimingPlayerId(const FRunRosterEntry &Entry) const;

	const AGameStateBase *GetOwningGameState() const;

	UPROPERTY(Replicated)
	bool bHasRun = false;

	UPROPERTY(Replicated)
	TObjectPtr<UTrialData> ActiveTrial = nullptr;

	UPROPERTY(Replicated)
	int32 RunSeed = 0;

	UPROPERTY(Replicated)
	int32 VariationIndex = INDEX_NONE;

	UPROPERTY(Replicated)
	ETrialDifficulty Difficulty = TrialGate::DEFAULT_DIFFICULTY;

	UPROPERTY(Replicated)
	TArray<FName> BeatenEncounters;

	UPROPERTY(Replicated)
	TArray<FRunRosterEntry> Roster;

	// B-232d: the run's progress that changes mid-level (PullRunProgress). On a client its arrival refreshes the map
	// features (OnRep_RunProgress), which may have checked before it came.
	UPROPERTY(ReplicatedUsing = OnRep_RunProgress)
	TArray<FName> FoundFeatureIds;

	UPROPERTY(ReplicatedUsing = OnRep_RunProgress)
	TArray<TObjectPtr<UMemoryData>> RunMemories;

	UPROPERTY(ReplicatedUsing = OnRep_RunProgress)
	TArray<FRunUnspentLevels> UnspentLevels;

	UFUNCTION()
	void OnRep_RunProgress();

	/** Server only: who is waiting to join (D-150). */
	UPROPERTY()
	TArray<FRunJoinRequest> JoinRequests;

	TMap<FGuid, FString> HeldSeats;
	TArray<FGuid> PendingSeatDrops;

	/** OBSOLETE (B-360, D-150): the B-232 rotation counter, no longer read. */
	UPROPERTY(Replicated)
	int32 RotationIndex = 0;
};
