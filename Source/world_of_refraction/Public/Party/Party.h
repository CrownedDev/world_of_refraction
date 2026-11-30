// Party.h
// UParty — the player-side roster that survives level transitions (Encounter
// Composition, Arc 1 Foundation).
//
// A UObject rather than a USTRUCT so it has real identity: UBattleConfigComponent
// holds a TWeakObjectPtr<UParty> back-reference, which a struct cannot provide, and
// it gives the type somewhere to grow replication later.
//
// ⚠️ OUTER MUST BE THE GAMEINSTANCE. UPartySessionSubsystem creates parties with
// GetGameInstance() as outer. A UObject outered to the world is destroyed by
// OpenLevel — the same trap UTrialRunSubsystem documents for runtime-created
// CharacterData — and the party would silently empty on the first hub→trial swap.

#pragma once

#include "Combat/Grid/ECombatRow.h"
#include "Loadout/CarriedGearState.h"
#include "AI/EAIDifficulty.h"
#include "Combat/Defense/EGuardStyle.h"
#include "Combat/Defense/EParryElementPriority.h"
#include "Field/FieldSkillTypes.h"
#include "Character/EWorldPillar.h"
#include "Character/PlayerPicks.h"
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Party.generated.h"

class ACombatCharacter;
class APlayerController;
class UCharacterData;
class ULocalPlayer;

namespace PartyConstants
{
	constexpr int32 MAX_PARTY_MEMBERS = 3;

	// D-004
	constexpr int32 LEADER_SLOT = 0;

	constexpr int32 NO_CARRIED_VITALS = -1;

	// D-042
	constexpr int32 UNSET_FORMATION = -1;
}

/** One party slot. */
USTRUCT(BlueprintType)
struct FPartyMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	TSoftClassPtr<ACombatCharacter> PawnClass;

	/** HARD ref — pins the authored asset across OpenLevel, matching how
	 *  UTrialRunSubsystem pins its pending rosters. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	TObjectPtr<UCharacterData> CharacterData = nullptr;

	/** Carried vitals across the trial→battle→trial chain. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 CurrentHP = PartyConstants::NO_CARRIED_VITALS;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 CurrentEP = PartyConstants::NO_CARRIED_VITALS;

	/** B-115 (D-013, D-093): crystal wear, the between-fight repair and destroyed gems, carried to
	 *  the next fight of the run like the vitals. Cleared at trial entry and hub return. */
	UPROPERTY()
	FCarriedGearState CarriedGear;

	/** B-115 (Q-115): a born Broken Darkness member's absorption pool, carried the same way. */
	UPROPERTY()
	FCarriedAbsorptionState CarriedAbsorption;

	/** Authored formation cell. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	ECombatRow PreferredRow = ECombatRow::Middle;

	/** OBSOLETE (B-342, D-134; delete in the D-124 sweep) as a column: fights start by PreferredRow only.
	 *  Still the "has a formation" marker (HasFormation) and saved; the sweep replaces it with a flag. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 PreferredColumn = PartyConstants::UNSET_FORMATION;

	/** OBSOLETE (B-346): the per-member Player / AI default (D-004, PA-11) gave way to the AI seat
	 *  below (Q-21-audit). Kept mirrored (= !bAISeat): it is what the save stores (the restore derives bAISeat from it).
	 *  D-004: who plays this member in battle — you (the command menu) or the AI. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bPlayerControlled = true;

	/** The leader made this member an AI seat before the fight; it stays AI for the whole fight. (Q-21) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bAISeat = false;

	/** B-346: the AI seat's difficulty (the deckbuilder's AI seat setting, default Medium, §8 item 80).
	 *  Saved since B-348 (`FSavedPartyMember::AISeatDifficulty`). */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EAIDifficulty AISeatDifficulty = EAIDifficulty::Medium;

	/** The member's head-start pillar allocation (the §8 floor raised by perks), its persistent home; the pawn's UCharacterDataComponent seeds from it and writes it back (SetHeadStartAllocation). (Q-348) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 HeadStartMind = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 HeadStartBody = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 HeadStartSpirit = 0;

	/** The pillar levels the member earned in its last run, kept in the hub the way gear is (a boss win, an extract, out of wipes; a quit keeps the ones from before it). (D-237) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 KeptMind = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 KeptBody = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 KeptSpirit = 0;

	/** B-555: a run has ended for this member (before that the title slot shows a dash). */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bHasKeptLevels = false;

	int32 GetKept(EWorldPillar Pillar) const { return Pillar == EWorldPillar::Body ? KeptBody : Pillar == EWorldPillar::Spirit ? KeptSpirit : KeptMind; }

	/** The member is in Broken Darkness. (Q-348b) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bBrokenDarkness = false;

	/** B-348c: the strain this member has built up this run (UBrokenDarknessManager::AccruedStrain); it carries from
	 *  fight to fight until the break, and the run's end clears it. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	float RunStrain = 0.0f;

	/** B-076 (D-026): found during a trial. Joins for that run only and leaves when it ends. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bRunOnly = false;

	/** B-076 (Q-076): the shared-armoury weapon and ring a run-only member was given (it arrives
	 *  ungeared). Invalid: none. Written by UPartySessionSubsystem::SetRunMemberGear. */
	UPROPERTY()
	FGuid RunWeapon;

	UPROPERTY()
	FGuid RunRing;

	/** This member apart from every other copy of the same character in the party (two players may bring the same lord). (D-150) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FGuid MemberId;

	/** The pool knows this member by its own key (<asset path>#<MemberId>, UPoolSubsystem::GetCharacterKey) because another copy of its character was already in the party when it joined. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bKeyedByMember = false;

	/** The member's chosen guard, its persistent home; the battle pawn's ULoadoutComponent reads and writes it (GetGuardStyle / SetGuardStyle). (D-170, Q-392) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EGuardStyle GuardStyle = EGuardStyle::Weapon;

	/** B-392: the owned weapon (its PersistentID) put away when Unarmed was chosen. Unarmed holds only while that
	 *  weapon is in hand: equipping another weapon brings the weapon guard back (D-170). */
	UPROPERTY()
	FGuid GuardWeaponId;

	/** Which element colours this member's landed-parry effect when the weapon guard has two sources. (D-170, Q-393) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EParryElementPriority ParryElementPriority = EParryElementPriority::Weapon;

	/** The member's active field skill (a source and a movement type), its persistent home; the map pawn's UFieldMovementComponent reads and writes it. (D-099) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FFieldSkillChoice FieldSkill;

	/** Which stop of the field attack's cycle the member uses (UFieldMovementComponent:: GetFieldAttackEntries; read clamped, so a loadout change can't strand it). (D-215) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 FieldAttackIndex = FieldSkillRules::FIRST_FIELD_ATTACK_INDEX;

	/** The member has picked a field attack (set with FieldAttackIndex). (D-218) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bFieldAttackPicked = false;

	/** The owned weapon (its PersistentID) the member last had in hand: a wheel pick, a loadout screen change or a switch in a fight. (D-218) */
	UPROPERTY()
	FGuid ActiveWeaponId;

	/** The player's new-game picks. (D-228) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FPlayerPicks Picks;

	/** A recruit's worn spirit, a form's asset name; None: its own body, SpiritBody (its starting body, Picks.Body, shows its Blueprint's own coloured look). (D-238) */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FName SpiritForm;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EPlayerBaseForm SpiritBody = EPlayerBaseForm::Manny;

	bool IsValidMember() const { return !PawnClass.IsNull() && CharacterData != nullptr; }

	bool HasCarriedVitals() const { return CurrentHP != PartyConstants::NO_CARRIED_VITALS; }

	// D-043
	bool IsFallen() const { return HasCarriedVitals() && CurrentHP == 0; }

	bool HasFormation() const { return PreferredColumn != PartyConstants::UNSET_FORMATION; }
};

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UParty : public UObject
{
	GENERATED_BODY()

public:
	/** Defaults to "<Leader>'s Party"; SetDisplayName overrides. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FText DisplayName;

	/** WEAK: a non-seamless OpenLevel destroys and recreates the PlayerController, so a hard ref would dangle after the first transition. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	TWeakObjectPtr<APlayerController> Leader;

	/** The leader's local player. It lives on the GameInstance, so it survives OpenLevel and
	 *  finds the leader's new controller in the next level (B-132). TODO(co-op): a remote
	 *  leader has no local player; use its PlayerState's unique id (CoopStateOwnership.md). */
	UPROPERTY(Transient)
	TWeakObjectPtr<ULocalPlayer> LeaderPlayer;

	void SetLeader(APlayerController *NewLeader);

	APlayerController *ResolveLeader(const UWorld *World) const;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	TArray<FPartyMember> Members;

	/** OBSOLETE (B-346): an AI seat stays AI all fight (Q-21-audit); nothing reads this any more.
	 *  D-045 Gameplay setting. False (default, "Take over"): when every Player
	 *  member has fallen you take over the AI members still standing. True ("Let AI
	 *  finish"): the AI plays the fight out. Not saved yet.
	 *  TODO(D-024): moves to the CommonUI Settings screen and the settings save. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bLetAIFinish = false;

	UFUNCTION(BlueprintPure, Category = "Party")
	int32 GetMemberCount() const { return Members.Num(); }

	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsFull() const { return Members.Num() >= PartyConstants::MAX_PARTY_MEMBERS; }

	UFUNCTION(BlueprintPure, Category = "Party")
	bool IsEmpty() const { return Members.Num() == 0; }

	/** Flattened roster in slot order, for the battle stash / orchestrator, which take TArray<UCharacterData*>. */
	UFUNCTION(BlueprintPure, Category = "Party")
	TArray<UCharacterData *> GetMemberCharacterData() const;

	/** As GetMemberCharacterData, minus members who died in an earlier battle of this trial. */
	UFUNCTION(BlueprintPure, Category = "Party")
	TArray<UCharacterData *> GetLivingMemberCharacterData() const;
};
