// WoRGameplayAbility.cpp

#include "GAS/Abilities/WoRGameplayAbility.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/TargetType.h"
#include "Combat/WoRFightSubsystem.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Skills/Definitions/ESpellDeliveryType.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Tags/WoRGameplayTags.h"
#include "WoRLog.h"

FWoRSkillActivationScope *FWoRSkillActivationScope::Innermost = nullptr;

FWoRSkillActivationScope::FWoRSkillActivationScope(FGameplayAbilitySpecHandle InHandle, const FAction &InAction,
												   FOnActionComplete InOnComplete)
	: Handle(InHandle), Action(InAction), OnComplete(MoveTemp(InOnComplete)), Outer(Innermost)
{
	Innermost = this;
}

FWoRSkillActivationScope::~FWoRSkillActivationScope()
{
	Innermost = Outer;
}

FWoRSkillActivationScope *FWoRSkillActivationScope::Find(FGameplayAbilitySpecHandle Handle)
{
	for (FWoRSkillActivationScope *Scope = Innermost; Scope; Scope = Scope->Outer)
	{
		if (Scope->Handle == Handle && !Scope->bConsumed)
		{
			return Scope;
		}
	}
	return nullptr;
}

UWoRGameplayAbility::UWoRGameplayAbility()
{
	// Q-043b
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

USkillDataBase *UWoRGameplayAbility::GetSkill(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo) const
{
	return Cast<USkillDataBase>(GetSourceObject(Handle, ActorInfo));
}

bool UWoRGameplayAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
											  const FGameplayTagContainer *SourceTags, const FGameplayTagContainer *TargetTags,
											  FGameplayTagContainer *OptionalRelevantTags) const
{
	if (bActionRunning)
	{
		UE_LOG(LogWoR, Log, TEXT("[Abilities] %s: an earlier action still runs; not activating"), *GetNameSafe(GetSkill(Handle, ActorInfo)));
		return false;
	}
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UWoRGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
									FGameplayTagContainer *OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	AActor *Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	if (!Executor || !Avatar->FindComponentByClass<UCharacterDataComponent>())
	{
		return true;
	}
	const FWoRSkillActivationScope *Scope = FWoRSkillActivationScope::Find(Handle);
	USkillDataBase *Skill = GetSkill(Handle, ActorInfo);
	if (!Scope && !Skill)
	{
		return true;
	}
	const FAction Action = Scope ? Scope->Action : bActionRunning ? RunningAction : WoRSkillAbilities::MakePlainAction(Skill);
	const int32 Cost = Executor->CalculateActionEnergyCost(Avatar, Action);
	const int32 Spendable = Executor->GetSpendableEP(Avatar);
	if (Spendable >= Cost)
	{
		return true;
	}
	if (OptionalRelevantTags && UAbilitySystemGlobals::Get().ActivateFailCostTag.IsValid())
	{
		OptionalRelevantTags->AddTag(UAbilitySystemGlobals::Get().ActivateFailCostTag);
	}
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s can't afford %s: costs %d EP, %d spendable"), *Avatar->GetName(),
		   *GetNameSafe(Skill), Cost, Spendable);
	return false;
}

void UWoRGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
									const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (PendingCommitCost == INDEX_NONE)
	{
		return;
	}
	AActor *Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	bCommitCostPaid = Executor && Executor->SpendEnergy(Avatar, PendingCommitCost);
}

bool UWoRGameplayAbility::CommitActionCost(int32 Cost)
{
	if (!bActionRunning || !IsActive())
	{
		return false;
	}
	// Q-043g
	if (RunningAction.bIsDeferredFire)
	{
		return false;
	}
	PendingCommitCost = Cost;
	bCommitCostPaid = false;
	const bool bCommitted = CommitAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo());
	const bool bPaid = bCommitted && bCommitCostPaid;
	PendingCommitCost = INDEX_NONE;
	bCommitCostPaid = false;
	if (bPaid)
	{
		++CostsCommitted;
	}
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s: %s commits %d EP (%s)"), *GetNameSafe(GetAvatarActorFromActorInfo()),
		   *RunningAction.GetActionName(), Cost, bPaid ? TEXT("paid") : TEXT("not paid"));
	return bPaid;
}

void UWoRGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
										  const FGameplayAbilityActivationInfo ActivationInfo,
										  const FGameplayEventData *TriggerEventData)
{
	FWoRSkillActivationScope *Scope = FWoRSkillActivationScope::Find(Handle);
	if (!Scope)
	{
		UE_LOG(LogWoR, Log, TEXT("[Abilities] %s activated with no action; ending"), *GetNameSafe(GetSkill(Handle, ActorInfo)));
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility*/ true, /*bWasCancelled*/ true);
		return;
	}
	Scope->bConsumed = true;
	RunningAction = Scope->Action;
	ForwardOnComplete = Scope->OnComplete;
	bActionRunning = true;
	ImpactTask = nullptr;
	ProjectileArrivedTask = nullptr;
	ProjectileDodgedTask = nullptr;
	BurstDelayTask = nullptr;
	SpellResolveTask = nullptr;

	// Q-043f
	AActor *Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	if (!Executor)
	{
		FailActivation(TEXT("No action executor"));
		return;
	}

	if (RunningAction.bIsDeferredFire)
	{
		++RitualFiresRun;
	}
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s: %s runs through its ability%s"), *Avatar->GetName(),
		   *RunningAction.GetActionName(), RunningAction.bIsDeferredFire ? TEXT(" (ritual fire)") : TEXT(""));
	if (ShouldListenForImpacts(RunningAction))
	{
		StartImpactListener();
	}
	if (ShouldListenForProjectiles(RunningAction))
	{
		StartProjectileListeners();
	}
	if (ShouldListenForSpellResolves(RunningAction))
	{
		StartSpellResolveListener();
	}
	const FAction Action = RunningAction;
	Executor->ExecuteActionAsync(Avatar, Action, FOnActionComplete::CreateUObject(this, &UWoRGameplayAbility::HandleActionComplete));
}

void UWoRGameplayAbility::HandleActionComplete(const FActionResult &Result)
{
	if (!bActionRunning)
	{
		return;
	}
	bActionRunning = false;
	RunningAction = FAction();
	EndActionTasks();
	FOnActionComplete Forward = ForwardOnComplete;
	ForwardOnComplete.Unbind();
	if (IsActive())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(),
				   /*bReplicateEndAbility*/ true, /*bWasCancelled*/ false);
	}
	Forward.ExecuteIfBound(Result);
}

void UWoRGameplayAbility::FailActivation(const FString &Reason)
{
	UE_LOG(LogWoR, Warning, TEXT("[Abilities] %s: %s did not start (%s)"), *GetNameSafe(GetAvatarActorFromActorInfo()),
		   *RunningAction.GetActionName(), *Reason);
	FActionResult Fail;
	Fail.bSuccess = false;
	Fail.ActionType = RunningAction.ActionType;
	Fail.Executor = GetAvatarActorFromActorInfo();
	Fail.ErrorMessage = Reason;
	HandleActionComplete(Fail);
}

bool UWoRGameplayAbility::ShouldListenForImpacts(const FAction &Action)
{
	const USkillDataBase *Skill = Action.ActionType == EActionType::Ability ? Action.SkillData : nullptr;
	return Skill && Skill->HitCount > 0;
}

bool UWoRGameplayAbility::IsListeningForImpacts() const
{
	return bActionRunning && IsActive() && ImpactTask && ImpactTask->IsActive();
}

void UWoRGameplayAbility::StartImpactListener()
{
	// Q-043c
	ImpactTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, WoRTags::Event_Combat_Impact,
																   /*OptionalExternalTarget*/ nullptr,
																   /*OnlyTriggerOnce*/ false, /*OnlyMatchExact*/ true);
	if (!ImpactTask)
	{
		return;
	}
	ImpactTask->EventReceived.AddDynamic(this, &UWoRGameplayAbility::HandleImpactEvent);
	ImpactTask->ReadyForActivation();
}

void UWoRGameplayAbility::HandleImpactEvent(FGameplayEventData Payload)
{
	if (!bActionRunning)
	{
		return;
	}
	AActor *Avatar = GetAvatarActorFromActorInfo();
	if (WoRSkillAbilities::FindImpactListener(Avatar) != this)
	{
		return;
	}
	UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	if (!Executor || Executor->GetCurrentSkillData() != RunningAction.SkillData)
	{
		return;
	}
	const int32 Index = FMath::RoundToInt(Payload.EventMagnitude);
	++ImpactEventsResolved;
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s: impact %d through Event.Combat.Impact"), *Avatar->GetName(), Index);
	Executor->ResolveImpactFrame(Index);
}

void UWoRGameplayAbility::EndActionTasks()
{
	const auto EndTask = [](auto &TaskPtr)
	{
		if (UAbilityTask *Task = TaskPtr)
		{
			TaskPtr = nullptr;
			Task->EndTask();
		}
	};
	EndTask(ImpactTask);
	EndTask(ProjectileArrivedTask);
	EndTask(ProjectileDodgedTask);
	EndTask(BurstDelayTask);
	EndTask(SpellResolveTask);
}

bool UWoRGameplayAbility::ShouldListenForProjectiles(const FAction &Action)
{
	const USkillDataBase *Skill = WoRSkillAbilities::GetActionSkill(Action);
	return Skill && Skill->TargetType == ETargetType::Enemy &&
		   WoRSkillAbilities::GetShapeTags(*Skill).HasTagExact(WoRTags::Ability_Shape_Projectile);
}

bool UWoRGameplayAbility::IsListeningForProjectiles() const
{
	return bActionRunning && IsActive() && ProjectileArrivedTask && ProjectileArrivedTask->IsActive();
}

void UWoRGameplayAbility::StartProjectileListeners()
{
	// Q-043d, Q-043c
	ProjectileArrivedTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, WoRTags::Event_Combat_Projectile_Arrived,
																			  /*OptionalExternalTarget*/ nullptr,
																			  /*OnlyTriggerOnce*/ false, /*OnlyMatchExact*/ true);
	ProjectileDodgedTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, WoRTags::Event_Combat_Projectile_Dodged,
																			 /*OptionalExternalTarget*/ nullptr,
																			 /*OnlyTriggerOnce*/ false, /*OnlyMatchExact*/ true);
	if (!ProjectileArrivedTask || !ProjectileDodgedTask)
	{
		ProjectileArrivedTask = nullptr;
		ProjectileDodgedTask = nullptr;
		return;
	}
	ProjectileArrivedTask->EventReceived.AddDynamic(this, &UWoRGameplayAbility::HandleProjectileArrivedEvent);
	ProjectileDodgedTask->EventReceived.AddDynamic(this, &UWoRGameplayAbility::HandleProjectileDodgedEvent);
	ProjectileArrivedTask->ReadyForActivation();
	ProjectileDodgedTask->ReadyForActivation();
}

bool UWoRGameplayAbility::AcceptsProjectileEvent(const FGameplayEventData &Payload) const
{
	if (!bActionRunning || !Payload.Target)
	{
		return false;
	}
	AActor *Avatar = GetAvatarActorFromActorInfo();
	if (WoRSkillAbilities::FindProjectileListener(Avatar) != this)
	{
		return false;
	}
	const UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	return Executor && Executor->GetCurrentSkillData() == WoRSkillAbilities::GetActionSkill(RunningAction);
}

void UWoRGameplayAbility::HandleProjectileArrivedEvent(FGameplayEventData Payload)
{
	if (!AcceptsProjectileEvent(Payload))
	{
		return;
	}
	AActor *Avatar = GetAvatarActorFromActorInfo();
	UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(Avatar);
	AActor *Target = const_cast<AActor *>(Payload.Target.Get());
	const int32 CastEntryIndex = FMath::RoundToInt(Payload.EventMagnitude);
	++ProjectileEventsResolved;
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s: projectile on %s (cast entry %d) through Event.Combat.Projectile.Arrived"),
		   *Avatar->GetName(), *Target->GetName(), CastEntryIndex);
	Executor->ResolveProjectileArrival(Target, CastEntryIndex);
}

void UWoRGameplayAbility::HandleProjectileDodgedEvent(FGameplayEventData Payload)
{
	if (!AcceptsProjectileEvent(Payload))
	{
		return;
	}
	AActor *Avatar = GetAvatarActorFromActorInfo();
	UActionExecutor *Executor = WoRFight::Get<UActionExecutor>(Avatar);
	AActor *Target = const_cast<AActor *>(Payload.Target.Get());
	++ProjectileEventsResolved;
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s: projectile dodged by %s through Event.Combat.Projectile.Dodged"),
		   *Avatar->GetName(), *Target->GetName());
	Executor->ResolveProjectileDodge(Target);
}

void UWoRGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *ActorInfo,
									 const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
									 bool bWasCancelled)
{
	if (bActionRunning && BurstDelayTask)
	{
		AActor *Avatar = GetAvatarActorFromActorInfo();
		if (UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr)
		{
			UE_LOG(LogWoR, Log, TEXT("[Abilities] %s: ended mid-burst; the executor's timer spawns the rest"),
				   *GetNameSafe(GetSkill(Handle, ActorInfo)));
			Executor->ResumeBurstTimer(BurstInterval);
		}
		BurstDelayTask = nullptr;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UWoRGameplayAbility::StartBurstChain(float Interval)
{
	if (!IsListeningForProjectiles())
	{
		return false;
	}
	if (UAbilityTask *Old = BurstDelayTask)
	{
		BurstDelayTask = nullptr;
		Old->EndTask();
	}
	BurstInterval = Interval;
	ArmBurstDelay();
	return BurstDelayTask != nullptr;
}

void UWoRGameplayAbility::ArmBurstDelay()
{
	BurstDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, BurstInterval);
	if (!BurstDelayTask)
	{
		return;
	}
	BurstDelayTask->OnFinish.AddDynamic(this, &UWoRGameplayAbility::HandleBurstDelayFinished);
	BurstDelayTask->ReadyForActivation();
}

void UWoRGameplayAbility::HandleBurstDelayFinished()
{
	BurstDelayTask = nullptr;
	AActor *Avatar = GetAvatarActorFromActorInfo();
	UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	if (!bActionRunning || !Executor || !Executor->HasBurstQueued())
	{
		return;
	}
	++BurstSpawnsDriven;
	Executor->SpawnNextBurstProjectile();
	if (bActionRunning && !BurstDelayTask && Executor->HasBurstQueued())
	{
		ArmBurstDelay();
	}
}

bool UWoRGameplayAbility::ShouldListenForSpellResolves(const FAction &Action)
{
	const USkillDataBase *Skill = WoRSkillAbilities::GetActionSkill(Action);
	if (!Skill)
	{
		return false;
	}
	const bool bSupport = Skill->TargetType != ETargetType::Enemy;
	const auto IsFlightless = [](ESpellDeliveryType Delivery)
	{
		return Delivery == ESpellDeliveryType::AOE || Delivery == ESpellDeliveryType::Instant;
	};
	if (Skill->CastArray.Num() > 0)
	{
		return bSupport || Skill->CastArray.ContainsByPredicate([&IsFlightless](const FSkillCastEntry &Entry)
		{
			return IsFlightless(Entry.DeliveryType);
		});
	}
	return Skill->IsA<USpellData>() && (bSupport || IsFlightless(Skill->DeliveryType));
}

bool UWoRGameplayAbility::IsListeningForSpellResolves() const
{
	return bActionRunning && IsActive() && SpellResolveTask && SpellResolveTask->IsActive();
}

void UWoRGameplayAbility::StartSpellResolveListener()
{
	// Q-043e
	SpellResolveTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, WoRTags::Event_Combat_SpellResolve,
																		 /*OptionalExternalTarget*/ nullptr,
																		 /*OnlyTriggerOnce*/ false, /*OnlyMatchExact*/ false);
	if (!SpellResolveTask)
	{
		return;
	}
	SpellResolveTask->EventReceived.AddDynamic(this, &UWoRGameplayAbility::HandleSpellResolveEvent);
	SpellResolveTask->ReadyForActivation();
}

void UWoRGameplayAbility::HandleSpellResolveEvent(FGameplayEventData Payload)
{
	if (!bActionRunning)
	{
		return;
	}
	AActor *Avatar = GetAvatarActorFromActorInfo();
	if (WoRSkillAbilities::FindSpellResolveListener(Avatar) != this)
	{
		return;
	}
	UActionExecutor *Executor = Avatar ? WoRFight::Get<UActionExecutor>(Avatar) : nullptr;
	if (!Executor || Executor->GetCurrentSkillData() != WoRSkillAbilities::GetActionSkill(RunningAction))
	{
		return;
	}
	EWoRSpellResolveKind Kind = EWoRSpellResolveKind::AOE;
	if (!WoRSkillAbilities::GetSpellResolveKind(Payload.EventTag, Kind))
	{
		return;
	}
	FWoRSpellResolve Resolve;
	if (!Executor->TakeRoutedSpellResolve(Kind, Payload.Target.Get(), Resolve))
	{
		return;
	}
	switch (Kind)
	{
	case EWoRSpellResolveKind::AOE:
		++AOEResolves;
		break;
	case EWoRSpellResolveKind::Instant:
		++InstantResolves;
		break;
	case EWoRSpellResolveKind::Support:
		++SupportResolves;
		break;
	}
	UE_LOG(LogWoR, Verbose, TEXT("[Abilities] %s: %s on %s through its event (cast entry %d)"), *Avatar->GetName(),
		   *Payload.EventTag.ToString(), *GetNameSafe(Resolve.GetEventTarget()), Resolve.CastEntryIndex);
	Executor->ResolveRoutedSpell(Resolve);
}
