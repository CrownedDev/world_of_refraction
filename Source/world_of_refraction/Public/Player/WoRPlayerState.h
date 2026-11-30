// D-046

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Character/Forms/CharacterFormData.h"
#include "Combat/Defense/EGuardStyle.h"
#include "Combat/Defense/EParryElementPriority.h"
#include "Save/CoopCheckpoint.h"
#include "Memory/MemoryJournalSubsystem.h"
#include "Save/WoRSaveTypes.h"
#include "WoRPlayerState.generated.h"

class UCurrencyComponent;
class UCharacterData;
class ACharacter;

UCLASS()
class WORLD_OF_REFRACTION_API AWoRPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AWoRPlayerState();

	UCurrencyComponent *GetWallet() const { return Wallet; }

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void CopyProperties(APlayerState *PlayerState) override;
	virtual void ClientInitialize(AController *Controller) override;
	virtual void OnSetUniqueId() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;

	UCharacterFormData *GetWornForm() const { return WornForm; }
	EPlayerBaseForm GetBaseForm() const { return BaseForm; }

	void SetForm(UCharacterFormData *InWornForm, EPlayerBaseForm InBaseForm);

	// Q-21
	bool ClaimsCharacter(const UCharacterData *Character) const;
	void ClaimCharacter(UCharacterData *Character);
	void ReleaseCharacter(UCharacterData *Character);

	// D-150
	// OBSOLETE once every seat is a party member; delete in the D-124 sweep).
	bool ClaimsMember(const FGuid &MemberId) const;
	void ClaimMember(const FGuid &MemberId);
	void ReleaseMember(const FGuid &MemberId);
	const TArray<FGuid> &GetClaimedMembers() const { return ClaimedMembers; }
	bool HasAnyClaim() const { return ClaimedMembers.Num() > 0 || ClaimedCharacters.Num() > 0; }

	// D-150
	void RequestJoin(UCharacterData *Character);

	// D-229
	void RequestJoinWithPicks(const FPlayerPicks &Picks);

	/** A client asks the host to recruit the character RecruitOwner plays (a found character in a run; the host's UPartyInteractionComponent::InviteForClient runs it, invites only). */
	UFUNCTION(Server, Reliable)
	void ServerRecruit(AActor *RecruitOwner);

	/** A guest chose the guard or the parry colour priority for Fighter. (Q-392, Q-393) */
	UFUNCTION(Server, Reliable)
	void ServerSetGuard(AActor *Fighter, EGuardStyle Style);
	UFUNCTION(Server, Reliable)
	void ServerSetParryPriority(AActor *Fighter, EParryElementPriority Priority);

	bool CommandsFighter(const AActor *Fighter) const;
	/** A map feature's message for this player alone (a Prism pickup), shown on their own screen. */
	UFUNCTION(Client, Reliable)
	void Client_ShowFeatureMessage(const FText &Message);

	/** This player's rest press reached the host (ServerInteractFeature), which rested the party; their own rest menu opens on their screen. (Q-450) */
	UFUNCTION(Client, Reliable)
	void Client_OpenRestMenu(bool bCanRevive, int32 RevivalNumber, const FText &OpponentName);

	/** A client pressed Revive in its rest menu. (Q-187e) */
	UFUNCTION(Server, Reliable)
	void ServerReviveMiniBoss();

	/** This player's answer to the open revive vote. (Q-187e) */
	UFUNCTION(Server, Reliable)
	void ServerCastReviveVote(bool bYes);

	/** A client uses a map feature (a chest, a memory spot, the Prism pickup): the host runs it for this player's pawn, if it stands in the feature's trigger. */
	UFUNCTION(Server, Reliable)
	void ServerInteractFeature(class ATrialMapFeature *Feature);

	/** The host's run unlocked Memory and it qualifies for this player: their own journal records it and only they see the notice (D-103: hidden unlocks are private). */
	UFUNCTION(Client, Reliable)
	void Client_UnlockMemory(class UMemoryData *Memory, EMemorySource Source);

	/** One of this player's characters added to a hidden counter in a fight the host ran; their own save counts it. */
	UFUNCTION(Client, Reliable)
	void Client_AddCounter(FName Counter, class UCharacterData *Character);
	const TArray<TObjectPtr<UCharacterData>> &GetClaimedCharacters() const { return ClaimedCharacters; }
	// Q-235d
	TArray<UCharacterData *> GetOwnCharacters() const;
	bool HasMemoryId(FName MemoryId) const { return KnownMemoryIds.Contains(MemoryId); }
	void AddMemoryId(FName MemoryId) { KnownMemoryIds.Add(MemoryId); }
	const TSet<FName> &GetKnownMemoryIds() const { return KnownMemoryIds; }

	/** B-235e: a client tells the host which memories its own journal holds (sent once it owns this state).
	 *  TODO: trusted co-op only: no WithValidation and no cap on the list's size (add both before public matchmaking). */
	UFUNCTION(Server, Reliable)
	void ServerReportJournal(const TArray<FName> &MemoryIds);

	/** B-425: a client sends its own banked wallet and carried run Gold to the host once on joining, as the host's
	 *  BeginPlay does for itself (a guest's wallet has no authority, so its own Add is refused). The host applies it once
	 *  per player; CopyProperties carries that across a seamless travel so a later report can't refill spent balances.
	 *  TODO: trusted co-op only: no WithValidation (add it before public matchmaking). */
	UFUNCTION(Server, Reliable)
	void ServerReportWallet(const FSavedWallet &Saved, int32 CarriedGold);

	/** A client's hidden quest progress, for the host to check its steps (sent on joining and on each change). */
	UFUNCTION(Server, Reliable)
	void ServerReportQuests(const TArray<FSavedQuestProgress> &Quests);

	const TMap<FName, int32> &GetReportedQuests() const { return ReportedQuests; }

	bool WasQuestOffered(FName QuestId) const { return OfferedQuests.Contains(QuestId); }
	void MarkQuestOffered(FName QuestId) { OfferedQuests.Add(QuestId); }

	/** The host saw this player's own part of an event meet QuestId's current step. */
	UFUNCTION(Client, Reliable)
	void Client_QuestStepMet(FName QuestId, int32 StepIndex);

	/** This player's worn gear started Quest at an event the host ran. */
	UFUNCTION(Client, Reliable)
	void Client_StartQuest(class UHiddenQuestData *Quest);

	/** A client found Memory itself (its own map spot, fragment or event): the host notes it, and shares one for every character (it lists none) with itself and the other friends (Q-235d rule 3). */
	UFUNCTION(Server, Reliable)
	void ServerReportFoundMemory(class UMemoryData *Memory, EMemorySource Source);

	FString GetSharedMemoriesString() const;

	void SendCheckpoint(int32 CheckpointId, const TArray<uint8> &Compressed, int32 UncompressedSize);

	FString GetCheckpointString() const;

	/** B-234c review: the host is handing over at a rest spot. */
	UFUNCTION(Client, Reliable)
	void Client_BeginPlannedHandOver();

	int32 GetJoinSequence() const { return JoinSequence; }
	void SetJoinSequence(int32 InJoinSequence) { JoinSequence = InJoinSequence; }

private:
	/** One chunk of the host's save; the last one of a checkpoint writes the copy to WoRCheckpoint::SLOT_NAME. */
	UFUNCTION(Client, Reliable)
	void Client_ReceiveCheckpointChunk(int32 CheckpointId, int32 ChunkIndex, int32 ChunkCount, int32 UncompressedSize, const TArray<uint8> &Chunk);

	FCoopCheckpointAssembler CheckpointAssembler;
	int32 KeptCheckpointId = INDEX_NONE;
	int32 KeptCheckpointBytes = 0;
	FDateTime KeptCheckpointTime;

	int32 JoinSequence = INDEX_NONE;

	bool bReportedWalletApplied = false;

	bool IsLocalPlayerWallet() const;

	UFUNCTION(Server, Reliable)
	void ServerSetForm(UCharacterFormData *InWornForm, EPlayerBaseForm InBaseForm);

	UFUNCTION(Server, Reliable)
	void ServerRequestJoin(UCharacterData *Character);

	UFUNCTION(Server, Reliable)
	void ServerRequestJoinWithPicks(const FPlayerPicks &Picks);

	/** The local player's form changed in UCharacterFormSubsystem: send it on. */
	UFUNCTION()
	void HandleLocalFormChanged(UCharacterFormData *Form);

	UFUNCTION()
	void HandlePawnSet(APlayerState *Player, APawn *NewPawn, APawn *OldPawn);

	UFUNCTION()
	void OnRep_Form();

	// TODO: combat actors too, and V's lighter material (B-143).
	void ApplyFormLook();

	void FollowLocalForm();

	UPROPERTY(ReplicatedUsing = OnRep_Form)
	TObjectPtr<UCharacterFormData> WornForm;

	UPROPERTY(ReplicatedUsing = OnRep_Form)
	EPlayerBaseForm BaseForm = EPlayerBaseForm::Manny;

	TWeakObjectPtr<const ACharacter> DressedPawn;
	TWeakObjectPtr<UCharacterFormData> DressedForm;
	EPlayerBaseForm DressedBase = EPlayerBaseForm::Manny;
	FLinearColor DressedColour = FLinearColor::Transparent;
	TWeakObjectPtr<USkeletalMesh> DressedMesh;

	/** The characters this player commands. */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<UCharacterData>> ClaimedCharacters;

	/** The party members this player commands, by FPartyMember::MemberId. */
	UPROPERTY(Replicated)
	TArray<FGuid> ClaimedMembers;

	UPROPERTY(VisibleAnywhere, Category = "Economy")
	TObjectPtr<UCurrencyComponent> Wallet;

	TMap<FName, int32> ReportedQuests;
	TSet<FName> OfferedQuests;

	TSet<FName> KnownMemoryIds;
};
