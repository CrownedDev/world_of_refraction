// WoRConditions.h
// B-337 (D-130): the one condition evaluator. A condition holds when the context's trigger matches
// its Trigger (Any matches every event) and its Subject is true in the context.
// Memories evaluate through it (B-337); the old memory condition types convert on read (FromMemory)
// until they are retired. Boss rules (B-355) and reactions (B-337b) evaluate here too; the context
// carries the fight state they read.
// Debug: GetConditionString / GetConditionSetString; wor.Memory.Conditions prints through them.

#pragma once

#include "CoreMinimal.h"
#include "Conditions/WoRCondition.h"

class UCharacterData;
class UMemoryJournalSubsystem;
enum class EMemorySource : uint8;
struct FMemoryCondition;
struct FMemoryEvent;
struct FWorldStatRequirements;

// D-144
struct FWoRBossState
{
	int32 CurrentHP = 0;
	int32 MaxHP = 0;
	int32 TurnsTaken = 0;
	int32 StatusBreaks = 0;
	int32 PhasesReached = 0;
	bool bAbsorptionMaxed = false;
	bool bCrystalBroken = false;
};

struct FWoRFighterState
{
	int32 CurrentHP = 0;
	int32 MaxHP = 0;
	int32 CurrentEP = 0;
	int32 MaxEP = 0;
	bool bDefender = false;
};

struct FWornItemState;

struct FWoRConditionContext
{
	EWoRConditionTrigger Trigger = EWoRConditionTrigger::Any;
	const FMemoryEvent *Event = nullptr;
	const UMemoryJournalSubsystem *Journal = nullptr;
	const TSet<FName> *KnownMemoryIds = nullptr;
	const TSet<FName> *HeldCurses = nullptr;
	const class UHiddenCounterSubsystem *Counters = nullptr;
	const FWoRBossState *Boss = nullptr;
	TArray<const UCharacterData *> Opposing;
	const FWoRFighterState *Self = nullptr;
	const FWoRFighterState *Target = nullptr;
	TArray<FWoRFighterState> SelfTeam;
	TArray<FWoRFighterState> TargetTeam;
	TArray<EWoRConditionTrigger> AlsoFiring;
	bool bFlawlessParry = false;
	const FWornItemState *BoundItem = nullptr;
};

namespace WoRConditions
{
	WORLD_OF_REFRACTION_API bool IsMet(const FWoRCondition &Condition, const FWoRConditionContext &Context);

	WORLD_OF_REFRACTION_API bool IsMet(const FWoRConditionSet &Set, const FWoRConditionContext &Context);

	WORLD_OF_REFRACTION_API bool IsAnyMet(const TArray<FWoRConditionSet> &Sets, const FWoRConditionContext &Context);

	WORLD_OF_REFRACTION_API bool Compare(int32 Actual, EWoRConditionOperator Operator, int32 Value);

	WORLD_OF_REFRACTION_API bool ComparePercent(int32 Current, int32 Max, EWoRConditionOperator Operator, int32 Percent);

	WORLD_OF_REFRACTION_API bool FitsRequirements(const FWoRCondition &Condition, const FWorldStatRequirements *Requirements,
												  const UCharacterData *Wearer);

	WORLD_OF_REFRACTION_API EWoRConditionTrigger TriggerFor(EMemorySource Source);

	WORLD_OF_REFRACTION_API FWoRConditionContext MakeFlawlessParryContext(const FWoRFighterState *Self, const FWoRFighterState *Target);

	WORLD_OF_REFRACTION_API FWoRConditionContext MakeContext(const FMemoryEvent &Event, const UMemoryJournalSubsystem *Journal);

	WORLD_OF_REFRACTION_API FWoRCondition FromMemory(const FMemoryCondition &Condition);

	WORLD_OF_REFRACTION_API FWoRConditionSet FromMemory(const TArray<FMemoryCondition> &Conditions);

	WORLD_OF_REFRACTION_API FString GetConditionString(const FWoRCondition &Condition);

	WORLD_OF_REFRACTION_API FString GetConditionSetString(const FWoRConditionSet &Set, const FWoRConditionContext &Context);
}
