// D-098, Q-193, D-064

#pragma once

#include "CoreMinimal.h"
#include "Combat/Boss/BossData.h"
#include "Combat/Boss/BossRules.h"
#include "Combat/Boss/BossTriggers.h"
#include "Components/ActorComponent.h"
#include "BossPhaseComponent.generated.h"

struct FWoRBossState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossPhaseReached, AActor *, Boss, int32, PhaseIndex);

UCLASS(ClassGroup = (Combat))
class WORLD_OF_REFRACTION_API UBossPhaseComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBossPhaseComponent();

	void Setup(UBossData *Data);

	// D-144
	void EvaluatePhases();

	void EnterNextPhase();

	FWoRBossState MakeBossState() const;

	// Q-211
	FBossFightState &GetFightState() { return RuleState; }

	// Q-191
	void SkipNextPhase();

	// Q-191
	void AddPhase(const FBossPhase &Phase);

	void RecordStatusBreak();

	TSoftObjectPtr<ULevelSequence> GetPhaseCinematic(int32 PhaseIndex) const
	{
		return Phases.IsValidIndex(PhaseIndex) ? Phases[PhaseIndex].CinematicSequence : TSoftObjectPtr<ULevelSequence>();
	}

	const UBossData *GetBossData() const { return BossData; }

	int32 GetReachedPhaseCount() const { return ReachedPhaseCount; }
	int32 GetPhaseCount() const { return Phases.Num(); }
	int32 GetStatusBreakCount() const { return StatusBreakCount; }

	float GetStatusResistanceBonus() const;

	int32 GetAggressionSteps() const;

	float GetWeatherIntensity() const;

	FString GetBossPhaseString() const;

	UPROPERTY(BlueprintAssignable, Category = "Boss")
	FOnBossPhaseReached OnBossPhaseReached;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// OBSOLETE (B-355): the phase conditions are read as rules (BossRules::MakePhaseRule); not called.
	bool IsConditionMet(const FBossPhaseCondition &Condition) const;

	void RebuildPhaseRules();
	void EnterPhase(int32 PhaseIndex);
	void UnbindAll();

	UFUNCTION()
	void HandleHPChanged(int32 CurrentHP, int32 MaxHP);

	UFUNCTION()
	void HandleTurnStarted(AActor *Actor, int32 TurnNumber);

	UPROPERTY()
	TObjectPtr<UBossData> BossData;

	UPROPERTY()
	TArray<FBossPhase> Phases;

	TArray<FBossRule> AuthoredRules;
	TArray<bool> AuthoredRuleFired;

	TArray<FBossRule> PhaseRules;

	// Q-211
	FBossFightState RuleState;

	int32 ReachedPhaseCount = 0;
	int32 OwnTurnsTaken = 0;
	int32 StatusBreakCount = 0;
	bool bEvaluating = false;
};
