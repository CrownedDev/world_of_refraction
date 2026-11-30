// ReactionTrigger.h
// B-191 (RunStructure §5, D-032, Q-191): one structure for every reaction: if a party member wears
// all of these items while facing this character, trigger effects, a quest, a dialogue. Checked
// at encounter start (ABattleGameMode); since B-212 it fires then or at its When (UFightTriggers). Effects are ordinary FSkillEffects (the effects condition
// model, B-044 / D-031): a payload aimed at Enemy lands on the faced character, any other on the
// wearer. Boss changes come from each boss's own triggers since B-211 (BossTriggers).
// B-337b (D-130): who matches is a FWoRConditionSet on the shared evaluator (WoRConditions); the old
// RequiredItems / FacingCharacter map across on read (ReactionTriggers::GetConditions).
// Debug: wor.Reaction.Print.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Conditions/WoRCondition.h"
#include "Reaction/FightMoment.h"
#include "Skills/Effects/FSkillEffect.h"
#include "ReactionTrigger.generated.h"

class UCharacterData;
class UEquipmentDataBase;
class UMemoryData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FReactionTrigger
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	FName TriggerId;

	/** All must hold for one party member (the wearer: the gear subjects read only theirs) and one opposing combatant (Target; FacingEnemy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	FWoRConditionSet Conditions;

	/** OBSOLETE (B-337b): GearEquipped conditions in Conditions; read across. All worn by the same
	 *  party member (a weapon or ring slot). Empty: these two fields add nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	TArray<TObjectPtr<UEquipmentDataBase>> RequiredItems;

	/** OBSOLETE (B-337b): a FacingEnemy condition; read across with RequiredItems (unset: never fires). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	TObjectPtr<UCharacterData> FacingCharacter = nullptr;

	/** B-212 (Q-212): when it fires; who matches is still decided at fight start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	FFightMoment When;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	TArray<FSkillEffect> Effects;

	/** TODO: started by the quest system (not built). Logged when it fires. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	FName QuestId;

	/** TODO: played by the dialogue system (B-194). Logged when it fires. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	FName DialogueId;

	/** B-209 (D-100): a memory this reaction unlocks when it fires; empty: none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	TObjectPtr<UMemoryData> UnlockMemory = nullptr;
};

/** A set of reactions, found by the asset registry (any number of these assets). */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UReactionTriggerData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
	TArray<FReactionTrigger> Triggers;

	UFUNCTION(CallInEditor, Category = "Debug")
	void PrintTriggers() const;

#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent &PropertyChangedEvent) override;
#endif
};

struct FFiredReaction
{
	const FReactionTrigger *Trigger = nullptr;
	int32 TriggerIndex = INDEX_NONE;
	AActor *Wearer = nullptr;
	AActor *Faced = nullptr;
};

namespace ReactionTriggers
{
	TArray<FReactionTrigger> GatherTriggers();

	TArray<const UEquipmentDataBase *> GetWornItems(const AActor *Actor);

	FWoRConditionSet GetConditions(const FReactionTrigger &Trigger);

	bool Matches(const FReactionTrigger &Trigger, const AActor *Wearer, const AActor *Faced);

	// OBSOLETE (B-337b): the old check (Wearer wears every RequiredItem, Faced is the FacingCharacter), kept as the parity reference for Matches until Crown's PIE pass.
	bool MatchesOld(const FReactionTrigger &Trigger, const AActor *Wearer, const AActor *Faced);

	TArray<FFiredReaction> FindFired(const TArray<FReactionTrigger> &Triggers, const TArray<AActor *> &Party,
									 const TArray<AActor *> &Opposing);

	int32 ApplyFired(const TArray<FFiredReaction> &Fired);

	// Obsolete since B-211 (D-100: memories no longer change bosses; BossTriggers do): no game caller; remove after Crown's PIE pass.
	int32 ApplyMemoryBossModifiers(const TArray<TObjectPtr<UMemoryData>> &RunMemories, const TArray<AActor *> &Opposing);

	// Q-212
	bool ApplyBossSteps(AActor *Boss, int32 NetSteps, bool bBeforeFight = true);

	FString GetTriggerString(const FReactionTrigger &Trigger);
}
