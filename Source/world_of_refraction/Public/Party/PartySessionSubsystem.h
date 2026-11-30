// PartySessionSubsystem.h
// Owns the player-side party across the session (Encounter Composition, Arc 1).
//
// GameInstance-scoped for the same reason UTrialRunSubsystem is: the party must
// survive the hub→trial→battle→trial OpenLevel chain, and nothing actor-resident
// does. Parties are created with the GameInstance as outer so they survive too.
//
// Arc 1 ships a party-of-1 stub: CreateSoloParty seeds the leader's own pawn as
// the sole member. AI companion fill and the invite UI land in Arc 2 — InviteMember
// / DismissMember exist now so ABattleGameMode can be written against the final
// shape rather than a temporary one.

#pragma once

#include "Combat/Grid/ECombatRow.h"
#include "AI/EAIDifficulty.h"
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PartySessionSubsystem.generated.h"

class ACombatCharacter;
class APlayerController;
class UCharacterData;
class UCharacterDataComponent;
class UParty;
struct FPartyMember;
struct FCarriedGearState;
struct FCarriedAbsorptionState;
struct FRuntimeAttachedItem;
enum class EGuardStyle : uint8;
enum class EParryElementPriority : uint8;
struct FFieldSkillChoice;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPartyChanged, UParty *, Party);

namespace PartySeats
{
	// D-150
	WORLD_OF_REFRACTION_API bool RecruitIsAISeat(ENetMode NetMode);
}

UCLASS(Config = Game)
class WORLD_OF_REFRACTION_API UPartySessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "Party")
	FOnPartyChanged OnPartyChanged;

	/** Last-resort pawn class for the solo Trial Party when neither an explicit class nor PC0's current pawn can supply one. */
	UPROPERTY(Config)
	TSoftClassPtr<ACombatCharacter> DefaultSoloPawnClass;

	/** The characters a new game can start as (the lords: one Generic, one Resonator, a Refractor per element). */
	UPROPERTY(Config)
	TArray<TSoftObjectPtr<UCharacterData>> NewGameCharacters;

	/** B-554 (D-228): the shared player asset (DA_Character_Player) every built player is copied from
	 *  (WoRPlayerBuild). Its own name and class are never read: the picks set them. */
	UPROPERTY(Config)
	TSoftObjectPtr<UCharacterData> PlayerCharacter;

	/** The local player's Trial Party. Pure query — null when none exists yet.
	 *  Use EnsureLocalParty when you need one to exist. */
	UFUNCTION(BlueprintPure, Category = "Party")
	UParty *GetLocalParty() const;

	/** Get-or-create the Trial Party. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	UParty *EnsureLocalParty(APlayerController *PC, TSoftClassPtr<ACombatCharacter> PawnClass);

	/** Is this actor one the Trial Party rosters? */
	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsTrialPartyMember(const AActor *Actor) const;

	/** Returns the slot index of the first member with the given CharacterData asset, or INDEX_NONE if not present. */
	UFUNCTION(BlueprintPure, Category = "Party")
	int32 GetMemberSlotByData(UCharacterData *CharacterData) const;

	// D-043
	int32 GetNthMemberSlotByData(const UCharacterData *CharacterData, int32 Occurrence, bool bLivingOnly = false) const;

	/** B-360b: the slot of the member with MemberId, or INDEX_NONE. */
	UFUNCTION(BlueprintPure, Category = "Party")
	int32 GetMemberSlotById(const FGuid &MemberId) const;

	int32 GetMemberSlotOf(const UCharacterDataComponent *Comp) const;

	/** Create (or reset) the local party with Leader as its owner, seeded with LeaderPawnClass as member 0. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	UParty *CreateSoloParty(APlayerController *Leader, TSoftClassPtr<ACombatCharacter> LeaderPawnClass);

	UParty *RestoreLocalParty(const FText &DisplayName, bool bLetAIFinish, const TArray<FPartyMember> &Members);

	void ForgetLocalParty();

	/** Append a member. Fails when the party is full, the class is null, or the
	 *  class's CDO carries no CharacterData. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool InviteMember(TSoftClassPtr<ACombatCharacter> PawnClass);

	/** B-075: append a member as Data, the character a placed pawn actually carries (it may
	 *  override its class default). Same checks as InviteMember. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool InviteMemberWithData(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Data);

	UFUNCTION(BlueprintCallable, Category = "Party")
	bool DismissMember(int32 SlotIndex);

	/** B-076 (D-026, Q-076): a character found during a trial joins for this run only, ungeared,
	 *  at full HP/EP. Console: wor.Party.RecruitForRun <CharacterData path>. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool InviteRunMember(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Data);

	// D-179
	bool IsPlayerSlot(int32 SlotIndex) const;

	// D-179
	bool InviteRunMemberInPlaceOf(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Data, int32 StepOutSlot);

	/** The run ended; every run-only member leaves. (D-152) */
	UFUNCTION(BlueprintCallable, Category = "Party")
	int32 DismissRunMembers();

	// D-152, Q-361
	FName GetHostKey() const;
	// D-152
	FName GetPouchKey(FName Key) const;

	bool SetRunMemberGear(int32 SlotIndex, const FGuid &Weapon, const FGuid &Ring);

	UFUNCTION(BlueprintCallable, Category = "Party")
	void SetDisplayName(const FText &NewName);

	/** Place a member on the formation grid. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void SetMemberFormation(int32 SlotIndex, ECombatRow Row, int32 Column);

	/** Read a member's authored cell. False when the slot is invalid or the member
	 *  is unplaced, in which case the out params are untouched and the caller
	 *  should fall back to the centre-out auto-assignment. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool GetMemberFormation(int32 SlotIndex, ECombatRow &OutRow, int32 &OutColumn) const;

	// D-004, D-045

	// Q-21

	/** Make a member an AI seat (or a player's again) before a fight. Refused (false) for the leader,
	 *  an invalid slot, or while a fight runs: the setting is fixed for the fight. Mirrors the
	 *  OBSOLETE bPlayerControlled. Broadcasts OnPartyChanged on a real change. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool SetMemberAISeat(int32 SlotIndex, bool bAISeat);

	/** The AI seat's difficulty (default Medium). Refused while a fight runs or for an invalid slot. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool SetMemberAISeatDifficulty(int32 SlotIndex, EAIDifficulty Difficulty);

	bool SetMemberHeadStart(int32 SlotIndex, int32 Mind, int32 Body, int32 Spirit);

	bool SetMemberBrokenDarkness(int32 SlotIndex, bool bBrokenDarkness, float RunStrain);

	// D-170
	bool SetMemberGuard(int32 SlotIndex, EGuardStyle Style, const FGuid &GuardWeaponId);

	// D-170
	bool SetMemberParryPriority(int32 SlotIndex, EParryElementPriority Priority);

	// D-099
	bool SetMemberFieldSkill(int32 SlotIndex, const FFieldSkillChoice &Choice);

	// D-215
	bool SetMemberFieldAttackIndex(int32 SlotIndex, int32 FieldAttackIndex);

	bool SetMemberActiveWeapon(int32 SlotIndex, const FGuid &WeaponId);

	// D-221
	// shortcut: FPartyMember keeps a copy for its readers (the setters above write both); stage 2 moves them.
	int32 PullWheelPicksFromPool();

	/** True when the member is an AI seat; false for an invalid slot. */
	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsMemberAISeat(int32 SlotIndex) const;

	/** D-150 (B-360): a joining player's Character takes the AI seat in SlotIndex. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool ReplaceAISeatWithPlayer(int32 SlotIndex, TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *Character);

	// Q-21
	bool IsFightRunning() const;

	/** OBSOLETE (B-346): forwards to SetMemberAISeat(SlotIndex, !bPlayerControlled).
	 *  Player or AI for one member in battle. The leader (slot 0) is always Player,
	 *  so a request to hand it to the AI is refused (false). Broadcasts OnPartyChanged
	 *  on a real change. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool SetMemberPlayerControlled(int32 SlotIndex, bool bPlayerControlled);

	/** OBSOLETE (B-346): !IsMemberAISeat. The member's battle control setting; Player for an invalid slot. */
	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsMemberPlayerControlled(int32 SlotIndex) const;

	/** OBSOLETE (B-346): nothing reads it; an AI seat stays AI all fight (Q-21-audit).
	 *  D-045 setting: true lets the AI finish a fight once every Player member is down. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void SetLetAIFinish(bool bLetAIFinish);

	UFUNCTION(BlueprintPure, Category = "Party")
	bool GetLetAIFinish() const;

	/** Re-point Leader after a level transition — the old PlayerController was
	 *  destroyed by OpenLevel, so the weak ref is stale by design. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void RebindLeader(APlayerController *Leader);

	/** Write both carried vitals onto a slot. No-op (with a warning) on an invalid
	 *  slot. Values are stored verbatim — clamping is the caller's business. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void SetMemberVitals(int32 SlotIndex, int32 HP, int32 EP);

	/** Read a slot's carried vitals. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	bool GetMemberVitals(int32 SlotIndex, int32 &OutHP, int32 &OutEP) const;

	void SetMemberCarriedState(int32 SlotIndex, const FCarriedGearState &Gear, const FCarriedAbsorptionState &Absorption);

	const FPartyMember *GetMemberCarriedState(int32 SlotIndex) const;

	int32 RefreshCarriedSocket(const FGuid &GearID, const FRuntimeAttachedItem &Attached, const FRuntimeAttachedItem &StoneSocket);

	/** Trial entry: every slot starts full (no carried vitals, CS-6): each pawn fills to its own max. Broken
	 *  Darkness members start with an empty EP pool. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void SetAllMembersFull();

	/** Hub return: drop all carried state (vitals, crystals, absorption) back to the sentinel, so
	 *  display falls back to template maxima again. */
	UFUNCTION(BlueprintCallable, Category = "Party")
	void ClearAllMemberVitals();

	/** D-043 (B-150): a rest spot brings every fallen member back at full HP/EP (Broken Darkness members at empty EP, as at trial entry). */
	UFUNCTION(BlueprintCallable, Category = "Party")
	int32 ReviveFallenMembers();

	// Q-187d
	int32 RestMembersWhere(TFunctionRef<bool(const FPartyMember &)> IsRested);

	/** D-043: the slot's member fell in an earlier fight and sits out the next ones. */
	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsMemberFallen(int32 SlotIndex) const;

	/** Multi-line snapshot of the party and its per-slot carry state — inspectable
	 *  without launching PIE. */
	UFUNCTION(BlueprintPure, Category = "Debug")
	FString GetPartyStateString() const;

	UFUNCTION(BlueprintCallable, Category = "Debug")
	void LogPartyState() const;

private:

	static void SetMemberVitalsFull(FPartyMember &Member);

	bool InviteMemberInternal(TSoftClassPtr<ACombatCharacter> PawnClass, UCharacterData *DataOverride = nullptr);

	static UCharacterData *ResolveCharacterData(const TSoftClassPtr<ACombatCharacter> &PawnClass);

	static FText MakeDefaultDisplayName(const APlayerController *Leader);

	/** HARD refs — the subsystem owns party lifetime. Array (not a single ptr)
	 *  because multiplayer adds remote parties; Arc 1 only ever fills index 0. */
	UPROPERTY()
	TArray<TObjectPtr<UParty>> Parties;
};
