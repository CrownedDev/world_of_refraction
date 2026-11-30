// MemoryConditions.h
// B-209 (D-100 part 2, Q-209b): memories by conditions. Each UMemoryData lists unlock conditions
// (all must hold, never shown); an event (a fragment pickup, reaching a map spot, a gear upgrade,
// a fight won) checks every memory that has conditions, plus the memory its source names. Gear and
// skills count equipped, levelled or used in the fight (Q-209d). A
// memory earned in an event can meet the next one's PriorMemory in the same event (chains). All
// grants go through MemoryUnlock::Unlock (journal once, B-210).
// Debug: wor.Memory.Conditions (each memory's conditions, met or not, for the party now).

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Memory/MemoryJournalSubsystem.h"

class AActor;
class AWoRPlayerState;
class UCharacterData;
class UEquipmentDataBase;
class UEvolutionItemData;
class UGameInstance;
class UMemoryData;
class USkillDataBase;
struct FAction;
struct FMemoryCondition;
struct FWorldStatRequirements;

// Q-209d, D-064
struct FMemoryFightUsage
{
	TArray<const USkillDataBase *> Skills;
	TArray<const UEvolutionItemData *> Breakthroughs;
	TArray<const UEquipmentDataBase *> FinishingWeapons;
};

struct FWornItemState
{
	const UEquipmentDataBase *Item = nullptr;
	EItemTier Tier = EItemTier::F_Tier;
	int32 UpgradeSteps = 0;
	ESpellElement SocketElement = ESpellElement::None;
	const UEvolutionItemData *SocketEvolution = nullptr;
	ECrystalType StoneType = ECrystalType::None;
};

struct FMemoryEventMember
{
	const UCharacterData *Character = nullptr;
	TArray<TPair<const UEquipmentDataBase *, EItemTier>> Worn;
	const UEvolutionItemData *Evolution = nullptr;
	EItemTier EvolutionTier = EItemTier::F_Tier;
	TArray<const USkillDataBase *> Slotted;
	FMemoryFightUsage Used;
	TArray<FWornItemState> WornStates;
};

struct FMemoryEvent
{
	EMemorySource Source = EMemorySource::Fragment;
	TArray<FMemoryEventMember> Party;
	TArray<FName> Locations;
	TArray<const UCharacterData *> Beaten;
	bool bNoDamageTaken = false;
	const UEquipmentDataBase *UpgradedItem = nullptr;
	const UEvolutionItemData *UpgradedEvolution = nullptr;
	EItemTier UpgradedTier = EItemTier::F_Tier;
	const UCharacterData *UpgradedBy = nullptr;
	TArray<UMemoryData *> Named;
	TArray<const UCharacterData *> Present;
};

// Q-235d
struct FMemoryReceivers
{
	bool bHost = true;
	TArray<AWoRPlayerState *> Friends;
};

namespace MemoryConditions
{
	WORLD_OF_REFRACTION_API FMemoryEvent MakeEvent(const UGameInstance *GameInstance, EMemorySource Source);

	WORLD_OF_REFRACTION_API FMemoryEventMember MakeMember(const AActor *Combatant);

	WORLD_OF_REFRACTION_API TArray<FWornItemState> GetWornStates(const AActor *Actor);

	// Q-209d
	WORLD_OF_REFRACTION_API void RecordAction(FMemoryFightUsage &Usage, const AActor *Actor, const FAction &Action);

	// Q-209d
	WORLD_OF_REFRACTION_API void RecordKill(FMemoryFightUsage &Usage, const AActor *Killer);

	// OBSOLETE (B-337): memories evaluate through WoRConditions::IsMet (AreMet converts with WoRConditions::FromMemory); kept as the parity reference until PIE.
	WORLD_OF_REFRACTION_API bool IsMet(const FMemoryCondition &Condition, const FMemoryEvent &Event,
									   const UMemoryJournalSubsystem *Journal);

	// Q-209e
	// OBSOLETE (B-337): WoRConditions::FitsRequirements.
	WORLD_OF_REFRACTION_API bool FitsRequirements(const FMemoryCondition &Condition, const FWorldStatRequirements *Requirements,
												  const UCharacterData *Wearer);

	WORLD_OF_REFRACTION_API bool AreMet(const UMemoryData &Memory, const FMemoryEvent &Event, const UMemoryJournalSubsystem *Journal,
										const TSet<FName> *KnownMemoryIds = nullptr, bool bReadsThisPlayersState = true);

	// TODO: loads every memory asset per event; cache it once authored memories make that slow.
	WORLD_OF_REFRACTION_API TArray<UMemoryData *> GatherConditional();

	WORLD_OF_REFRACTION_API FMemoryEvent FilterParty(const FMemoryEvent &Event, const TArray<UCharacterData *> &Characters, bool bKeep);

	WORLD_OF_REFRACTION_API TSet<FName> GetTeamMemoryIds(const UMemoryJournalSubsystem *Journal, const TArray<const TSet<FName> *> &FriendsKnown);

	// Q-235d
	WORLD_OF_REFRACTION_API FMemoryReceivers PickReceivers(const UGameInstance *GameInstance, const UMemoryData &Memory,
														   const FMemoryEvent &Event, const UMemoryJournalSubsystem *Journal);

	WORLD_OF_REFRACTION_API bool UnlockForFinders(UGameInstance *GameInstance, UMemoryData *Memory, const FMemoryEvent &Event,
												  const UMemoryJournalSubsystem *Journal);

	WORLD_OF_REFRACTION_API int32 CheckEvent(UGameInstance *GameInstance, const FMemoryEvent &Event,
											 const TArray<UMemoryData *> &Conditional);

	WORLD_OF_REFRACTION_API int32 CheckEvent(UGameInstance *GameInstance, const FMemoryEvent &Event);

	WORLD_OF_REFRACTION_API FString GetConditionsString(const UMemoryData &Memory, const FMemoryEvent &Event,
														const UMemoryJournalSubsystem *Journal);
}
