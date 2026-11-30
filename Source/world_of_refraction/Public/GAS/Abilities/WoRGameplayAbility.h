// Q-043b, Q-043f, Q-043c, Q-043d, Q-043e, Q-043g

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Combat/Actions/ActionExecutor.h"
#include "WoRGameplayAbility.generated.h"

class UAbilityTask_WaitDelay;
class UAbilityTask_WaitGameplayEvent;
class USkillDataBase;

// Q-043b
struct WORLD_OF_REFRACTION_API FWoRSkillActivationScope
{
	FWoRSkillActivationScope(FGameplayAbilitySpecHandle InHandle, const FAction &InAction, FOnActionComplete InOnComplete);
	~FWoRSkillActivationScope();

	FWoRSkillActivationScope(const FWoRSkillActivationScope &) = delete;
	FWoRSkillActivationScope &operator=(const FWoRSkillActivationScope &) = delete;

	static FWoRSkillActivationScope *Find(FGameplayAbilitySpecHandle Handle);

	FGameplayAbilitySpecHandle Handle;
	const FAction &Action;
	FOnActionComplete OnComplete;
	bool bConsumed = false;

private:
	FWoRSkillActivationScope *Outer = nullptr;
	static FWoRSkillActivationScope *Innermost;
};

UCLASS()
class WORLD_OF_REFRACTION_API UWoRGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UWoRGameplayAbility();

	USkillDataBase *GetSkill(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo) const;

	const FAction *GetRunningAction() const { return bActionRunning ? &RunningAction : nullptr; }

	bool IsListeningForImpacts() const;

	int32 GetImpactEventsResolved() const { return ImpactEventsResolved; }

	static bool ShouldListenForImpacts(const FAction &Action);

	static bool ShouldListenForProjectiles(const FAction &Action);

	bool IsListeningForProjectiles() const;

	int32 GetProjectileEventsResolved() const { return ProjectileEventsResolved; }

	int32 GetBurstSpawnsDriven() const { return BurstSpawnsDriven; }

	bool StartBurstChain(float Interval);

	bool IsListeningForSpellResolves() const;

	int32 GetSpellResolvesResolved() const { return AOEResolves + InstantResolves + SupportResolves; }
	int32 GetAOEResolves() const { return AOEResolves; }
	int32 GetInstantResolves() const { return InstantResolves; }
	int32 GetSupportResolves() const { return SupportResolves; }

	static bool ShouldListenForSpellResolves(const FAction &Action);

	// Q-043f
	bool CommitActionCost(int32 Cost);

	int32 GetCostsCommitted() const { return CostsCommitted; }

	int32 GetRitualFiresRun() const { return RitualFiresRun; }

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
									const FGameplayTagContainer *SourceTags = nullptr,
									const FGameplayTagContainer *TargetTags = nullptr,
									FGameplayTagContainer *OptionalRelevantTags = nullptr) const override;

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
						   FGameplayTagContainer *OptionalRelevantTags = nullptr) const override;

	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
						   const FGameplayAbilityActivationInfo ActivationInfo) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
								 const FGameplayAbilityActivationInfo ActivationInfo,
								 const FGameplayEventData *TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
							const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
							bool bWasCancelled) override;

private:
	void HandleActionComplete(const FActionResult &Result);

	void FailActivation(const FString &Reason);

	void StartImpactListener();

	/** One impact (index in EventMagnitude), resolved by the executor as the Impact notify would. */
	UFUNCTION()
	void HandleImpactEvent(FGameplayEventData Payload);

	/** A UPROPERTY so its targets and skill asset stay referenced while the action runs. */
	UPROPERTY(Transient)
	FAction RunningAction;

	FOnActionComplete ForwardOnComplete;
	bool bActionRunning = false;

	mutable int32 PendingCommitCost = INDEX_NONE;
	mutable bool bCommitCostPaid = false;
	int32 CostsCommitted = 0;
	int32 RitualFiresRun = 0;

	/** The running action's impact task (B-043c), or null. */
	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_WaitGameplayEvent> ImpactTask;

	int32 ImpactEventsResolved = 0;

	void StartProjectileListeners();

	/** One arrival (Target, cast entry index in EventMagnitude), resolved as the projectile's own impact callback would. */
	UFUNCTION()
	void HandleProjectileArrivedEvent(FGameplayEventData Payload);

	/** One dodged projectile, counted as the projectile's own dodge callback would. */
	UFUNCTION()
	void HandleProjectileDodgedEvent(FGameplayEventData Payload);

	bool AcceptsProjectileEvent(const FGameplayEventData &Payload) const;

	void ArmBurstDelay();

	/** One burst spawn, then the next delay while the executor's queue holds any. */
	UFUNCTION()
	void HandleBurstDelayFinished();

	void EndActionTasks();

	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_WaitGameplayEvent> ProjectileArrivedTask;

	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_WaitGameplayEvent> ProjectileDodgedTask;

	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_WaitDelay> BurstDelayTask;

	float BurstInterval = 0.0f;
	int32 ProjectileEventsResolved = 0;
	int32 BurstSpawnsDriven = 0;

	void StartSpellResolveListener();

	/** B-043e: one AOE / Instant / Support resolution (kind from the tag, Target = the event target), taken from the
	 *  executor and resolved as SpawnAOEEffect / ResolveInstantSpell / SpawnSupportSpellEffect would. */
	UFUNCTION()
	void HandleSpellResolveEvent(FGameplayEventData Payload);

	/** The running action's spell-resolve task (B-043e), or null. */
	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_WaitGameplayEvent> SpellResolveTask;

	int32 AOEResolves = 0;
	int32 InstantResolves = 0;
	int32 SupportResolves = 0;
};
