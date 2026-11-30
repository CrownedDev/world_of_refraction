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
	/** Active party size. No reserves — a dead member is out until revived. */
	constexpr int32 MAX_PARTY_MEMBERS = 3;

	/** The leader's slot — always Player-controlled (D-004), never dismissed. */
	constexpr int32 LEADER_SLOT = 0;

	/** Sentinel for FPartyMember::CurrentHP/CurrentEP: no carried trial state.
	 *  Distinguishable from a legitimately carried 0 (a downed member, or a
	 *  Broken Darkness member's empty EP pool). */
	constexpr int32 NO_CARRIED_VITALS = -1;

	/** Sentinel for FPartyMember::PreferredColumn: the member has not been placed
	 *  on the formation grid. An unplaced member falls back to
	 *  UCombatGridSubsystem::AssignTeamWithPreferences' centre-out placement at fight
	 *  start; a placed member starts in its cell (D-042, B-149).
	 *
	 *  Column alone carries the unplaced state — ECombatRow has no "unset" value,
	 *  and adding one would ripple into the row modifier switches in
	 *  FCombatGridPosition. PreferredRow is meaningless while this is set. */
	constexpr int32 UNSET_FORMATION = -1;
}

/** One party slot. Pawn class is the authored identity; CharacterData is resolved
 *  from that class's CDO at invite time and cached so the battle stash (which
 *  takes UCharacterData*) does not have to re-load the class mid-transition. */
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

	/** Carried vitals across the trial→battle→trial chain. NO_CARRIED_VITALS (-1)
	 *  means no trial state has been carried yet — display falls back to the
	 *  template's CalculateMaxHealth/CalculateMaxEnergy, so a hub member reads
	 *  full. >= 0 is a real carried value from an in-trial battle.
	 *
	 *  The bar always renders for a real member; the sentinel only changes which
	 *  number it shows. Slot vacancy is the display's separate concern, not a
	 *  vitals state. */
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

	/** Authored formation cell. Only meaningful when HasFormation() — see
	 *  UNSET_FORMATION. Written by UPartySessionSubsystem::SetMemberFormation,
	 *  which owns the no-two-members-per-cell invariant; do not assign directly. */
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

	/** B-346 (Q-21-audit, the deckbuilder's seat rule): the leader made this member an AI seat before
	 *  the fight; it stays AI for the whole fight. False (default): a player commands it (solo: you).
	 *  The leader slot is never an AI seat. Written by UPartySessionSubsystem::SetMemberAISeat. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bAISeat = false;

	/** B-346: the AI seat's difficulty (the deckbuilder's AI seat setting, default Medium, §8 item 80).
	 *  Saved since B-348 (`FSavedPartyMember::AISeatDifficulty`). */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EAIDifficulty AISeatDifficulty = EAIDifficulty::Medium;

	/** B-348b (Q-348): the member's head-start pillar allocation (the §8 floor raised by perks), its persistent home;
	 *  the pawn's UCharacterDataComponent seeds from it and writes it back (SetHeadStartAllocation). Saved
	 *  (FSavedPartyMember, v21). Total within WorldStatConstants::HEAD_START_BUDGET. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 HeadStartMind = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 HeadStartBody = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 HeadStartSpirit = 0;

	/** B-555 (D-237): the pillar levels the member earned in its last run, kept in the hub the way gear is (a boss win,
	 *  an extract, out of wipes; a quit keeps the ones from before it). The hub adds them; a trial starts without them.
	 *  Saved (FSavedPartyMember). */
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

	/** B-348c (Q-348b, Crown 2026-11-08): the member is in Broken Darkness. Persistent in and out of the run: a
	 *  mid-fight transformation stays across fights, runs and the save until reverted
	 *  (UBrokenDarknessManager::RevertTransformation). Banked at each fight's end; the pawn seeds from it. */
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

	/** B-360b (D-150 point 2): this member apart from every other copy of the same character in the party (two
	 *  players may bring the same lord). Minted when the member joins, saved, and stamped on the battle pawn's
	 *  UCharacterDataComponent::PartyMemberId so the pawn finds its own slot. Invalid only on a member built outside
	 *  UPartySessionSubsystem (RestoreLocalParty mints one). */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FGuid MemberId;

	/** B-360b: the pool knows this member by its own key (<asset path>#<MemberId>, UPoolSubsystem::GetCharacterKey)
	 *  because another copy of its character was already in the party when it joined. False: the asset path, as
	 *  before (the first copy, and every member of a save made before B-360b). Fixed for the member's life, so its
	 *  gear and pouch never change key when another copy leaves. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bKeyedByMember = false;

	/** B-392 (D-170, Q-392): the member's chosen guard, its persistent home; the battle pawn's ULoadoutComponent reads
	 *  and writes it (GetGuardStyle / SetGuardStyle). Saved (FSavedPartyMember, v32). Written by
	 *  UPartySessionSubsystem::SetMemberGuard. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EGuardStyle GuardStyle = EGuardStyle::Weapon;

	/** B-392: the owned weapon (its PersistentID) put away when Unarmed was chosen. Unarmed holds only while that
	 *  weapon is in hand: equipping another weapon brings the weapon guard back (D-170). */
	UPROPERTY()
	FGuid GuardWeaponId;

	/** B-393 (D-170, Q-393): which element colours this member's landed-parry effect when the weapon guard has two
	 *  sources. Saved (FSavedPartyMember, v33). Read and written through ULoadoutComponent::GetParryElementPriority /
	 *  SetParryElementPriority; stored by UPartySessionSubsystem::SetMemberParryPriority. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EParryElementPriority ParryElementPriority = EParryElementPriority::Weapon;

	/** B-214a (D-099): the member's active field skill (a source and a movement type), its persistent home; the map
	 *  pawn's UFieldMovementComponent reads and writes it. Saved (FSavedPartyMember, v36). Written by
	 *  UPartySessionSubsystem::SetMemberFieldSkill. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FFieldSkillChoice FieldSkill;

	/** B-503 (D-215): which stop of the field attack's cycle the member uses (UFieldMovementComponent::
	 *  GetFieldAttackEntries; read clamped, so a loadout change can't strand it). Saved (FSavedPartyMember). Written
	 *  by UPartySessionSubsystem::SetMemberFieldAttackIndex. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	int32 FieldAttackIndex = FieldSkillRules::FIRST_FIELD_ATTACK_INDEX;

	/** B-503s (D-218): the member has picked a field attack (set with FieldAttackIndex). The pick is then its guard and
	 *  parry colour; never picked (an AI seat, an older save), GuardStyle and ParryElementPriority stay. Saved. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	bool bFieldAttackPicked = false;

	/** B-503s2 (D-218): the owned weapon (its PersistentID) the member last had in hand: a wheel pick, a loadout
	 *  screen change or a switch in a fight. Every pool draw rebuilds the loadout (a lore one from its asset), so the
	 *  draw puts this weapon back in hand (UCharacterDataComponent). Written by a stamped pawn's ULoadoutComponent
	 *  through UPartySessionSubsystem::SetMemberActiveWeapon. Saved; unset: the loadout's own choice. */
	UPROPERTY()
	FGuid ActiveWeaponId;

	/** B-554 (D-228): the player's new-game picks. Set: CharacterData was built from them (WoRPlayerBuild), and a load
	 *  builds it again from them (the built copy has no asset to save). Unset: an authored character. Saved. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FPlayerPicks Picks;

	/** B-558 (D-238): a recruit's worn spirit, a form's asset name; None: its own body, SpiritBody (its starting body,
	 *  Picks.Body, shows its Blueprint's own coloured look). The player's own spirit lives in UCharacterFormSubsystem. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	FName SpiritForm;

	UPROPERTY(BlueprintReadOnly, Category = "Party")
	EPlayerBaseForm SpiritBody = EPlayerBaseForm::Manny;

	bool IsValidMember() const { return !PawnClass.IsNull() && CharacterData != nullptr; }

	bool HasCarriedVitals() const { return CurrentHP != PartyConstants::NO_CARRIED_VITALS; }

	/** B-658: the member starts its next fight in Broken Darkness: born so, or broken since and not reverted (the pawn's
	 *  seed, UCharacterDataComponent's init; in a fight ask UCharacterDataComponent::IsBrokenDarkness). */
	bool IsBrokenDarkness() const;

	/** B-658: the EP a readout outside a fight shows: the carry, else what the next fight starts with: MaxEP, or 0 in
	 *  Broken Darkness, which gains EP only by absorbing (UCharacterDataComponent::ResetToMax). */
	int32 GetShownEP(int32 MaxEP) const;

	/** D-043 (B-150): dead at a fight's end. A fallen member stays in the party but sits out
	 *  later fights until revived (a rest spot: UPartySessionSubsystem::ReviveFallenMembers).
	 *  Death is a CARRIED zero (ABattleGameMode::HandleCombatEnd banks it); the sentinel is not. */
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

	/** WEAK: a non-seamless OpenLevel destroys and recreates the PlayerController,
	 *  so a hard ref would dangle after the first transition. Treat as valid only
	 *  within the level that set it — see UPartySessionSubsystem::RebindLeader. */
	UPROPERTY(BlueprintReadOnly, Category = "Party")
	TWeakObjectPtr<APlayerController> Leader;

	/** The leader's local player. It lives on the GameInstance, so it survives OpenLevel and
	 *  finds the leader's new controller in the next level (B-132). TODO(co-op): a remote
	 *  leader has no local player; use its PlayerState's unique id (CoopStateOwnership.md). */
	UPROPERTY(Transient)
	TWeakObjectPtr<ULocalPlayer> LeaderPlayer;

	/** Sets Leader and LeaderPlayer together. */
	void SetLeader(APlayerController *NewLeader);

	/** The leader's controller in World: Leader when it belongs to World, else LeaderPlayer's
	 *  controller there. Null when neither is known (never falls back to player 0). */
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

	/** Flattened roster in slot order, for the battle stash / orchestrator, which
	 *  take TArray<UCharacterData*>. Skips slots whose asset failed to resolve.
	 *
	 *  ⚠️ Includes the dead. The battle path wants GetLivingMemberCharacterData. */
	UFUNCTION(BlueprintPure, Category = "Party")
	TArray<UCharacterData *> GetMemberCharacterData() const;

	/** As GetMemberCharacterData, minus members who died in an earlier battle of
	 *  this trial. This is the roster the Battle Party is built from.
	 *
	 *  Dead is a CARRIED zero — HasCarriedVitals() first, so the NO_CARRIED_VITALS
	 *  sentinel (-1, a fresh trial with nothing banked yet) is never mistaken for a
	 *  corpse. Returns empty on a full party wipe; callers must handle that rather
	 *  than passing it on as a battle roster. */
	UFUNCTION(BlueprintPure, Category = "Party")
	TArray<UCharacterData *> GetLivingMemberCharacterData() const;
};
