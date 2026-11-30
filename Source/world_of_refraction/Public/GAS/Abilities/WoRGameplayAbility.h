// WoRGameplayAbility.h
// B-043b (GAS stage 4 part 2, Q-043b): the one GameplayAbility class a combatant's skills are granted as.
// One spec per skill, the skill asset (USkillDataBase) as the spec's source object, its Ability.Shape.* tags
// on the spec (WoRSkillAbilities::GetShapeTags). Activating it runs the FAction handed over by
// FWoRSkillActivationScope through UActionExecutor::ExecuteActionAsync, and the ability ends when that action
// completes. CheckCost is the executor's spendable-EP check. B-043f (Q-043f): the EP is paid by this ability's
// commit, called from the executor's own pay point (UActionExecutor::PayActionEnergy, after its gates); with no
// running ability the executor pays it, as before: exactly one payment. The infusion HP backlash stays in the
// executor. The montage chain stays in the executor too (presentation; it replicates through
// UCombatPresentationComponent, not the ASC, so PlayMontageAndWait is not used).
// Instanced per actor, server only (Q-043b). Later parts (B-043d..g) split it per delivery shape.
// B-043c (Q-043c): while it runs a non-spell action that lands impacts, a WaitGameplayEvent(Event.Combat.Impact)
// task takes the action's impacts: the executor sends each Impact notify (or montage-less impact) to the avatar as
// that event (index in EventMagnitude) and the task resolves it through UActionExecutor::ResolveImpactFrame. The
// montage chain itself stays in the executor (PlayMontageAndWait waits for a later part).
// B-043d (Q-043d): while it runs an action whose skill fires projectiles at enemies, WaitGameplayEvent tasks take
// Event.Combat.Projectile.Arrived / .Dodged (Target = the target, cast entry index in EventMagnitude) and resolve
// them through the executor's same arrival / dodge code; a burst's stagger runs as a WaitDelay chain here.
// Spawning the projectile stays in the executor (presentation).
// B-043e (Q-043e): while it runs an action whose skill resolves an AOE or Instant cast entry, or a support cast, a
// WaitGameplayEvent(Event.Combat.SpellResolve) task (AOE, Instant, Support; one event per AOE / Instant defender, one
// per support cast) takes each resolution from the executor (UActionExecutor::TakeRoutedSpellResolve) and resolves
// it through UActionExecutor::ResolveRoutedSpell. The effects stay spawned in the executor. SelfCast / TargetCast
// abilities have no resolution point of their own: their hits route as impacts (B-043c), their casts as these.
// B-043g (Q-043g): a ritual runs through this ability twice: the arm (the cast turn, which commits and pays the full
// cost) and the fire on its Execution turn (FAction::bIsDeferredFire, started by the orchestrator's
// FireScheduledExecution). The fire commits nothing: its cost was the arm's. Its impacts, projectiles and
// resolutions route here as any action's.
// Granting and the orchestrator hand-off: GAS/Abilities/WoRSkillAbilities.h. Debug: wor.Abilities.Print.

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

	/** B-043c: one impact (index in EventMagnitude), resolved by the executor as the Impact notify would. */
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

	/** B-043d: one arrival (Target, cast entry index in EventMagnitude), resolved as the projectile's own
	 *  impact callback would. */
	UFUNCTION()
	void HandleProjectileArrivedEvent(FGameplayEventData Payload);

	/** B-043d: one dodged projectile, counted as the projectile's own dodge callback would. */
	UFUNCTION()
	void HandleProjectileDodgedEvent(FGameplayEventData Payload);

	bool AcceptsProjectileEvent(const FGameplayEventData &Payload) const;

	void ArmBurstDelay();

	/** B-043d: one burst spawn, then the next delay while the executor's queue holds any. */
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
