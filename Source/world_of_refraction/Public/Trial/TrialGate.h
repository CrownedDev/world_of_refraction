// Q-183

#pragma once

#include "CoreMinimal.h"
#include "AI/EAIDifficulty.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "Inventory/ItemTier.h"
#include "TrialGate.generated.h"

class AActor;
class UCharacterData;

/** The deckbuilder's three levels. (Q-183) */
UENUM(BlueprintType)
enum class ETrialDifficulty : uint8
{
	Easy,
	Medium,
	Hard
};

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FTrialVariation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variation")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variation", meta = (MultiLine = true))
	FText Description;

	/** The boss this variation fights: a variant of the lord or someone related to them.
	 *  TODO: read by the boss arena trigger (B-188). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variation")
	TObjectPtr<UCharacterData> Boss = nullptr;

	/** Locked until this quest (UHiddenQuestData::QuestId) is finished; None = always open. (D-191) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variation")
	FName UnlockQuestId;

	/** B-466 (D-191): what the Gate shows for it while locked, under "???" ("Unlocks with the quest: The Cinder Oath").
	 *  Empty: a general line. TODO(Crown): content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Variation")
	FText UnlockHint;
};

namespace TrialGate
{
	constexpr int32 DIFFICULTY_COUNT = 3;
	constexpr ETrialDifficulty DEFAULT_DIFFICULTY = ETrialDifficulty::Medium;

	float GetEnemyStrengthMultiplier(ETrialDifficulty Difficulty);

	// Q-293c
	float GetEnemyHealthMultiplier(ETrialDifficulty Difficulty);

	// D-136
	EAIDifficulty GetEnemyAIDifficulty(ETrialDifficulty Difficulty);

	// D-136, D-044
	EAIDifficulty ResolveEncounterAIDifficulty(ETrialDifficulty TrialDifficulty, bool bOverride, EAIDifficulty Override);

	// D-006
	float GetPayoutMultiplier(ETrialDifficulty Difficulty);

	FText GetDifficultyName(ETrialDifficulty Difficulty);

	ETrialDifficulty NextDifficulty(ETrialDifficulty Difficulty);

	bool ApplyEnemyStrength(AActor *Enemy, float StrengthMultiplier);

	bool ApplyEnemyStrength(AActor *Enemy, float HealthMultiplier, float DamageMultiplier);

	float GetRankHealthMultiplier(EEncounterRank Rank);

	float GetEnemyTierHealthMultiplier(const AActor *Enemy);

	// ER-48, Q-S9: an enemy's damage by its own Combat Tier
	float GetEnemyTierDamageMultiplier(EItemTier Tier);

	bool ApplyEnemyRankHealth(AActor *Enemy, float StrengthMultiplier, EEncounterRank Rank, int32 TierSteps = 0);

	// Q-187b
	EItemTier StepTier(EItemTier Tier, int32 Steps);

	// D-102
	float GetLevelDropChance(EItemTier EnemyTier, EEncounterRank Rank);

	// D-102
	int32 GetGuaranteedLevels(EItemTier EnemyTier, EEncounterRank Rank);

	int32 RollLevelDrops(const UObject *WorldContext, EItemTier EnemyTier, EEncounterRank Rank);
}
