// MemoryUnlock.h
// B-209 (D-100): every way a memory is unlocked goes through here, into the run's memories
// (UTrialRunSubsystem::CollectMemory) and the journal with its source: a map fragment, a boss or
// mini-boss beaten (UBossData::MemoryOnDefeat), a reaction that fired (FReactionTrigger::
// UnlockMemory), a special spot on the map (AMemorySpot) and a bound item's memories
// (UEquipmentDataBase::BoundMemories: by upgrade level and/or trigger conditions).
// B-337c (D-130): a bound memory's conditions are one FWoRConditionSet checked by WoRConditions
// (GetBoundConditions reads old items across: the upgrade level as GearEquipped "at least", the
// old triggers as FightStart conditions).
// wor.Memory.Print shows each memory's source.

#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "Memory/MemoryJournalSubsystem.h"

class AActor;
class AWoRPlayerState;
class UBossData;
class UCharacterData;
class UEquipmentDataBase;
class UGameInstance;
class UMemoryData;
struct FWoRConditionContext;
struct FWoRConditionSet;
struct FBoundMemory;
struct FFiredReaction;

namespace MemoryUnlock
{
	// Q-235d
	WORLD_OF_REFRACTION_API bool Unlock(UGameInstance *GameInstance, UMemoryData *Memory, EMemorySource Source);

	// Q-235d
	WORLD_OF_REFRACTION_API bool UnlockFor(UGameInstance *GameInstance, UMemoryData *Memory, EMemorySource Source, bool bHostReceives,
										   const TArray<AWoRPlayerState *> &Friends);

	// Q-235d
	WORLD_OF_REFRACTION_API bool UnlockFoundBy(UGameInstance *GameInstance, UMemoryData *Memory, EMemorySource Source,
											   const UCharacterData *FinderCharacter);

	WORLD_OF_REFRACTION_API AWoRPlayerState *FindRemotePlayerOf(const UGameInstance *GameInstance, const UCharacterData *Character);

	WORLD_OF_REFRACTION_API bool QualifiesFor(const UMemoryData *Memory, const TArray<UCharacterData *> &PlayerCharacters);

	// Q-235d
	WORLD_OF_REFRACTION_API bool ShouldFriendReceive(const UMemoryData *Memory, const TArray<UCharacterData *> &FriendCharacters,
													 bool bMetThemselves);

	// Q-235d
	WORLD_OF_REFRACTION_API bool ShouldHostReceive(const UMemoryData *Memory, const TArray<UCharacterData *> &HostCharacters,
												   bool bHostMet, bool bAnyFriendReceives);

	WORLD_OF_REFRACTION_API TArray<AWoRPlayerState *> GetRemotePlayers(const UGameInstance *GameInstance);

	// Q-190
	WORLD_OF_REFRACTION_API bool IsCollected(const UGameInstance *GameInstance, const UMemoryData *Memory);

	// Obsolete since B-209's conditions (a fight won is MemoryConditions' event; ABattleGameMode::CheckFightWonMemories): no game caller; remove after Crown's PIE pass.
	WORLD_OF_REFRACTION_API bool UnlockBossDrop(UGameInstance *GameInstance, const UBossData *BossData);

	WORLD_OF_REFRACTION_API int32 UnlockBossDrops(UGameInstance *GameInstance, const TArray<UCharacterData *> &Beaten);

	WORLD_OF_REFRACTION_API TArray<TPair<const UEquipmentDataBase *, EItemTier>> GetWornWithTiers(const AActor *Actor);

	WORLD_OF_REFRACTION_API int32 GetUpgradeSteps(const UEquipmentDataBase &Item, EItemTier InstanceTier);

	// OBSOLETE (B-337c: IsBoundMet through the one evaluator; kept as the parity reference until PIE).
	WORLD_OF_REFRACTION_API bool AreConditionsMet(const FBoundMemory &Bound, const UEquipmentDataBase &Item, int32 UpgradeSteps,
												  const UCharacterData *Wearer, const TArray<AActor *> &Opposing);

	WORLD_OF_REFRACTION_API FWoRConditionSet GetBoundConditions(const FBoundMemory &Bound, const UEquipmentDataBase &Item);

	WORLD_OF_REFRACTION_API bool IsBoundMet(const FBoundMemory &Bound, const UEquipmentDataBase &Item, const FWoRConditionContext &Context);

	WORLD_OF_REFRACTION_API int32 UnlockBoundOnLevelUp(UGameInstance *GameInstance, const UEquipmentDataBase *Item,
													   EItemTier InstanceTier);

	WORLD_OF_REFRACTION_API int32 UnlockAtFightStart(UGameInstance *GameInstance, const TArray<FFiredReaction> &Fired,
													 const TArray<AActor *> &Party, const TArray<AActor *> &Opposing);
}
