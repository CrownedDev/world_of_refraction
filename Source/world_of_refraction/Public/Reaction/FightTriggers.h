// Q-191, Q-212, D-064

#pragma once

#include "CoreMinimal.h"
#include "Combat/Boss/BossTriggers.h"
#include "Combat/Boss/BossRules.h"
#include "Reaction/ReactionTrigger.h"
#include "UObject/Object.h"
#include "FightTriggers.generated.h"

class UBossData;
class UGameInstance;

UCLASS(Transient)
class WORLD_OF_REFRACTION_API UFightTriggers : public UObject
{
	GENERATED_BODY()

public:
	TArray<FFiredReaction> StartReactions(const TArray<FReactionTrigger> &InReactions, const TArray<AActor *> &Party,
										  const TArray<AActor *> &Opposing);

	int32 StartBoss(AActor *Boss, const UBossData &Data, const TArray<AActor *> &Party);

	int32 StartBosses(const TArray<AActor *> &Party, const TArray<AActor *> &Opposing);

	void Watch(bool bWatch);

	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);

	UFUNCTION()
	void HandleDamageDealt(AActor *Attacker, AActor *Target, int32 Damage, bool bCritical);

	/** Any watched combatant's HP changed: check every HP line. */
	UFUNCTION()
	void HandleHPChanged(int32 CurrentHP, int32 MaxHP);

	UFUNCTION()
	void HandleBossPhaseReached(AActor *Boss, int32 PhaseIndex);

	int32 GetWaitingCount() const;
	int32 GetFiredMidFightCount() const { return FiredMidFight; }

	FString GetFightTriggersString() const;

private:
	struct FWaitingTrigger
	{
		FFightMoment When;
		TArray<TWeakObjectPtr<AActor>> Ours;
		TArray<TWeakObjectPtr<AActor>> Theirs;
		TMap<TWeakObjectPtr<AActor>, bool> WasPastLine;
		FFiredReaction Reaction;
		TWeakObjectPtr<AActor> Boss;
		FBossRule BossRule;
		bool bBossRule = false;
		FName TriggerId;
		bool bFired = false;
	};

	const TArray<TWeakObjectPtr<AActor>> &GetSide(const FWaitingTrigger &Waiting) const;
	void FireMatching(EFightMoment Moment, const AActor *Subject);
	void CheckHPLines();
	void Fire(FWaitingTrigger &Waiting);
	void BindCombatant(AActor *Actor, bool bWatch);

	UPROPERTY()
	TArray<FReactionTrigger> Reactions;

	TArray<FWaitingTrigger> Waiting;
	TMap<TWeakObjectPtr<AActor>, FBossFightState> BossStates;
	TWeakObjectPtr<UGameInstance> GameInstance;
	bool bWatching = false;
	int32 FiredMidFight = 0;
};
