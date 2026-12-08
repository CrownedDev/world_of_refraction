
#include "Combat/Actions/ActionExecutor.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "Combat/CombatPresentationComponent.h"
#include "Combat/Presentation/CastVisuals.h"
#include "Combat/Presentation/EffectTint.h"
#include "Combat/Presentation/SkillSounds.h"
#include "Combat/Presentation/WeaponTrail.h"
#include "ActionExecutorInternal.h"
#include "MotionWarpingComponent.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "TimerManager.h"
#include "WoRLog.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CharacterData.h"
#include "AI/AIDecisionManager.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Skills/Effects/StatusBuildupManager.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/EffectIdentity.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Definitions/AbilityData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/ESpellSource.h"
#include "Combat/CombatConstants.h"
#include "Infusion/InfusionConstants.h"
#include "Inventory/ItemExecutor.h"
#include "Equipment/Crystals/CrystalManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Defense/GuardRules.h"
#include "Combat/Defense/LuckDodge.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Combat/Mechanics/BattleRandomSubsystem.h"
#include "Infusion/HybridSpellColors.h"
#include "Combat/Projectile/SkillProjectile.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Infusion/EInfusionSourceOption.h"
#include "Equipment/Rings/RingData.h"
#include "Infusion/InfusionVFXComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Combat/Damage/TierGapConstants.h"
#include "Combat/Damage/TierPowerConstants.h"
#include "Debug/Combat/TierGapDamageDebug.h"

#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Combat/CombatAnimInstance.h"
#include "Combat/CombatNotify.h"
#include "Animation/AnimMontage.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Combat/TurnManager.h"
#include "Combat/Mechanics/RealityBoost.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "GameFramework/Character.h"
#include "Combat/CombatControl.h"
#include "Combat/Tuning/CombatTuningData.h"
#include "GAS/Abilities/WoRSkillAbilities.h"
#include "Combat/Actions/ApproachWarp.h"

namespace
{
	FApproachBurst LogWarpBurst(const AActor *Actor, const UAnimMontage *Montage, float PlayRate, const TCHAR *Leg, float BurstSeconds = 0.0f)
	{
		const UMotionWarpingComponent *Warp = Actor ? Actor->FindComponentByClass<UMotionWarpingComponent>() : nullptr;
		const FMotionWarpingTarget *Target = Warp ? Warp->FindWarpTarget(CombatConstants::WARP_TARGET_NAME) : nullptr;
		if (!Target || !Montage)
		{
			return FApproachBurst();
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Target->GetLocation()));
		const FApproachBurst Burst = ApproachWarp::Measure(Montage, Distance, PlayRate, BurstSeconds);
		if (Burst.bHasWindow)
		{
			UE_LOG(LogWoRCombat, Log, TEXT("[Warp] %s %s %s: %s"), *Actor->GetName(), Leg, *Montage->GetName(), *Burst.ToString());
		}
		return Burst;
	}

	// shortcut: the server's copy only (co-op clients see the clip's own hop), until the presentation sends rate changes.
	// S-17b: timers set from the clip's notify times read ApproachWarp::GetStretchedSeconds with this same Burst.
	void StretchHop(AActor *Actor, UAnimMontage *Montage, float PlayRate, const FApproachBurst &Burst)
	{
		const ACharacter *Character = Cast<ACharacter>(Actor);
		UAnimInstance *Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
		if (!Burst.bHasWindow || !Anim || FMath::IsNearlyEqual(Burst.HopRateScale, 1.0f))
		{
			return;
		}
		TWeakObjectPtr<UAnimInstance> WeakAnim(Anim);
		TWeakObjectPtr<UAnimMontage> WeakMontage(Montage);
		auto SetRateAfter = [&](float Seconds, float Rate)
		{
			FTimerHandle Handle;
			Actor->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakAnim, WeakMontage, Rate]()
			{
				UAnimInstance *Instance = WeakAnim.Get();
				UAnimMontage *Playing = WeakMontage.Get();
				if (Instance && Playing && Instance->Montage_IsPlaying(Playing))
				{
					Instance->Montage_SetPlayRate(Playing, Rate);
				}
			}), FMath::Max(Seconds, UE_KINDA_SMALL_NUMBER), false);
		};
		SetRateAfter(Burst.WindowStart, PlayRate * Burst.HopRateScale);
		SetRateAfter(Burst.WindowEnd, PlayRate);
	}
}

void UActionExecutor::BindCombatNotify(AActor *Actor)
{
	if (UCombatAnimInstance *CombatAnim = GetCombatAnimInstance(Actor))
	{
		CombatAnim->OnCombatNotify.RemoveDynamic(this, &UActionExecutor::OnCombatNotifyReceived);
		CombatAnim->OnCombatNotify.AddDynamic(this, &UActionExecutor::OnCombatNotifyReceived);
	}
}

void UActionExecutor::UnbindCombatNotify(AActor *Actor)
{
	if (UCombatAnimInstance *CombatAnim = GetCombatAnimInstance(Actor))
	{
		CombatAnim->OnCombatNotify.RemoveDynamic(this, &UActionExecutor::OnCombatNotifyReceived);
	}
}

UMotionWarpingComponent *UActionExecutor::GetOrCreateWarpComponent(AActor *Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	if (UMotionWarpingComponent *Existing = Actor->FindComponentByClass<UMotionWarpingComponent>())
	{
		return Existing;
	}

	UMotionWarpingComponent *Warp = NewObject<UMotionWarpingComponent>(Actor, TEXT("CombatWarp"));
	if (Warp)
	{
		Warp->RegisterComponent();
	}
	return Warp;
}

void UActionExecutor::BeginMontageChain(AActor *Actor, USkillDataBase *Skill, float PlayRate)
{
	if (!Actor || !Skill)
	{
		return;
	}

	ChainActor = Actor;
	ChainSkill = Skill;
	SkillCuesGivenUntil = 0.0f;  // S-136
	ReturnStartLocation.Reset();
	if (UCombatAnimInstance *Anim = GetCombatAnimInstance(Actor))
	{
		Anim->SetHoldDowned(true); // S-40: a fall on this action waits until it is back at its slot
	}

	const bool bDeferredFire = CurrentExecutionContext.IsSet() &&
							   CurrentExecutionContext->Action.bIsDeferredFire;
	PendingMontagePlayRate = PlayRate;
	if (bDeferredFire)
	{
		PlayApproachStep(Actor, Skill);
	}
	else
	{
		PlayRitualStep(Actor, Skill);
	}
}

void UActionExecutor::PlayRitualStep(AActor *Actor, USkillDataBase *Skill)
{
	if (!Actor || !Skill)
	{
		return;
	}

	if (Skill->RitualCastMontage)
	{
		MontagePhase = EMontagePhase::Ritual;
		CurrentChainMontage = Skill->RitualCastMontage;
		UE_LOG(LogTemp, Verbose, TEXT("[Montage] PlayRitual %s"), *Skill->RitualCastMontage->GetName());
		PlayActionMontageOnActor(Actor, Skill->RitualCastMontage, PendingMontagePlayRate);
		return;
	}

	PlayApproachStep(Actor, Skill);
}

void UActionExecutor::PlayApproachStep(AActor *Actor, USkillDataBase *Skill)
{
	if (!Actor || !Skill)
	{
		return;
	}
	if (!Skill->ApproachMontage)
	{
		PlaySkillStep(Actor, Skill);
		return;
	}

	MontagePhase = EMontagePhase::Approach;
	CurrentChainMontage = Skill->ApproachMontage;
	UE_LOG(LogTemp, Verbose, TEXT("[Montage] PlayApproach %s"), *Skill->ApproachMontage->GetName());
	const FApproachBurst Burst = LogWarpBurst(Actor, Skill->ApproachMontage, PendingMontagePlayRate, TEXT("approach"), ApproachWarp::GetApproachBurstSeconds());
	PlayActionMontageOnActor(Actor, Skill->ApproachMontage, PendingMontagePlayRate, &Burst);
	StretchHop(Actor, Skill->ApproachMontage, PendingMontagePlayRate, Burst);
	// S-136: a skill leg whose first hit comes right as it starts (CrossCut: 0.03 s in) gets that hit's cue during the dash,
	// the usual lead before it, instead of a 30 ms flash
	if (Skill->SkillMontage)
	{
		const float Rate = FMath::Max(0.1f, PendingMontagePlayRate);
		const float ApproachSeconds = ApproachWarp::GetStretchedSeconds(Burst, Skill->ApproachMontage->GetPlayLength() / Rate);
		for (const FAnimNotifyEvent &Event : Skill->SkillMontage->Notifies)
		{
			const UCombatNotify *CN = Cast<UCombatNotify>(Event.Notify);
			const float NotifySeconds = Event.GetTriggerTime() / Rate;
			if (CN && IsDefendableNotify(*CN) && NotifySeconds < DefenseCueRules::DEFENSE_ICON_LEAD_SECONDS)
			{
				ScheduleDefenseCue(nullptr, ApproachSeconds + NotifySeconds);
				UE_LOG(LogWoRCombat, Log, TEXT("[DefenseCue] %s %s: skill impact %d cued during the dash, due in %.2f s"), *Actor->GetName(),
					   *Skill->SkillMontage->GetName(), CN->Index, ApproachSeconds + NotifySeconds);
			}
		}
		SkillCuesGivenUntil = DefenseCueRules::DEFENSE_ICON_LEAD_SECONDS;
	}
}

void UActionExecutor::PlaySkillStep(AActor *Actor, USkillDataBase *Skill)
{
	if (!Actor || !Skill)
	{
		return;
	}

	const bool bApproached = MontagePhase == EMontagePhase::Approach;
	MontagePhase = EMontagePhase::Skill;
	CurrentChainMontage = Skill->SkillMontage;
	UE_LOG(LogTemp, Verbose, TEXT("[Montage] PlaySkill %s"),
		   Skill->SkillMontage ? *Skill->SkillMontage->GetName() : TEXT("None"));
	FApproachBurst Burst;
	if (bApproached)
	{
		// S-115: the approach leg brought it to the strike point; a warp window here now holds it where it stands (no second warp)
		if (UMotionWarpingComponent *Warp = GetOrCreateWarpComponent(Actor))
		{
			Warp->AddOrUpdateWarpTargetFromLocationAndRotation(CombatConstants::WARP_TARGET_NAME, Actor->GetActorLocation(), Actor->GetActorRotation());
		}
	}
	else
	{
		Burst = LogWarpBurst(Actor, Skill->SkillMontage, PendingMontagePlayRate, TEXT("approach"), ApproachWarp::GetApproachBurstSeconds());
	}
	PlayActionMontageOnActor(Actor, Skill->SkillMontage, PendingMontagePlayRate, &Burst);
	StretchHop(Actor, Skill->SkillMontage, PendingMontagePlayRate, Burst);
	if (CurrentExecutionContext.IsSet() && CurrentExecutionContext->Action.ActionType == EActionType::Ability)
	{
		WeaponTrail::ScheduleFallback(Actor, Skill->SkillMontage, PendingMontagePlayRate, TelegraphTimerHandles, &Burst);
	}
}

void UActionExecutor::PlayReturnStep(AActor *Actor, USkillDataBase *Skill)
{
	if (!Actor || !Skill)
	{
		return;
	}

	const UCharacterDataComponent *ActorComp = GetCharacterDataComponent(Actor);
	const bool bFallen = ActorComp && !ActorComp->bIsAlive;
	if (!Skill->ReturnMontage || bFallen)
	{
		// S-22, S-40: an attacker that fell mid-attack skips the return animation; FinishMontageChain moves it back to its slot.
		FinishMontageChain(Actor);
		return;
	}

	MontagePhase = EMontagePhase::Return;

	if (bHasGridPosition)
	{
		if (GridPositionOwner.Get() == Actor)
		{
			ReturnStartLocation = Actor->GetActorLocation();
			// S-118c: face the slot's way before the return plays. The warp takes the clip's motion after its window (83 cm) off its
			// target in the facing it has at that moment, and its turn to the slot's facing is rate-clamped: still turned 15-25
			// degrees from the strike (or a spin), the Reaver ended 21-37 cm off its slot (the editor's S-118 PIE log)
			Actor->SetActorRotation(GridRotation);
		}
		if (UMotionWarpingComponent *Warp = GetOrCreateWarpComponent(Actor))
		{
			Warp->AddOrUpdateWarpTargetFromLocationAndRotation(
				CombatConstants::WARP_TARGET_NAME, GridPosition, GridRotation);
			UE_LOG(LogTemp, Verbose, TEXT("[Warp] return target %s"),
				   *GridPosition.ToCompactString());
		}
	}

	CurrentChainMontage = Skill->ReturnMontage;
	UE_LOG(LogTemp, Verbose, TEXT("[Montage] PlayReturn %s"), *Skill->ReturnMontage->GetName());
	LogWarpBurst(Actor, Skill->ReturnMontage, 1.0f, TEXT("return"));
	PlayActionMontageOnActor(Actor, Skill->ReturnMontage, 1.0f);
	OnReturnStarted.Broadcast(Actor, bHasGridPosition ? GridPosition : Actor->GetActorLocation());
}

void UActionExecutor::FinishArmTurn(AActor *Actor)
{
	bArmingRitual = false;
	BringFallenHome(Actor);

	if (Actor)
	{
		UnbindActionAnimationEnd(Actor);
		UnbindCombatNotify(Actor);
	}

	CurrentExecutionContext.Reset();

	FOnActionComplete PendingCallback = AsyncActionCallback;
	AsyncActionCallback.Unbind();
	if (PendingCallback.IsBound())
	{
		const FActionResult ArmResult = PendingFinalResult;
		PendingCallback.Execute(ArmResult);
	}
}

void UActionExecutor::PlayItemMontage(AActor *Actor, UAnimMontage *Montage)
{
	MontagePhase = EMontagePhase::Return;  // the last leg: its end finishes the chain (no skill: no further leg)
	CurrentChainMontage = Montage;
	ChainActor = Actor;
	ChainSkill = nullptr;
	PlayActionMontageOnActor(Actor, Montage, 1.0f);
}

void UActionExecutor::FinishMontageChain(AActor *Actor)
{
	MontagePhase = EMontagePhase::Done;
	CurrentChainMontage = nullptr;
	ChainActor = nullptr;
	const USkillDataBase *EndedSkill = ChainSkill;
	ChainSkill = nullptr;

	UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Action animation ended - finalizing"));

	if (CurrentExecutionContext.IsSet())
	{
		ReconcileCountBasedDefenseWindows(*CurrentExecutionContext, GetDefenseSystem());
	}

	BringFallenHome(Actor);
	BringStandingHome(Actor, EndedSkill);
	ReturnStartLocation.Reset();

	const UCharacterDataComponent *FacingComp = Actor ? GetCharacterDataComponent(Actor) : nullptr;
	if (Actor && (!FacingComp || FacingComp->bIsAlive))
	{
		const UGameInstance *GI = GetWorld()->GetGameInstance();
		UCombatGridSubsystem *Grid = WoRFight::Get<UCombatGridSubsystem>(GI);
		if (Grid)
		{
			Grid->UpdateActorFacing(Actor, CachedArenaCenter);
			UE_LOG(LogTemp, Verbose, TEXT("[ActionExecutor] Restored facing for %s after animation"),
				   *Actor->GetName());
		}
	}

	if (Actor)
	{
		UnbindActionAnimationEnd(Actor);
		UnbindCombatNotify(Actor);
	}
	else
	{
		bWaitingForAnimationEnd = false;
	}

	ClearPendingSpellData();

	TryFinalizeAsyncAction();
}

void UActionExecutor::BringFallenHome(AActor *Actor)
{
	if (!Actor || FallenDashActor.Get() == Actor)
	{
		return; // its move back is already under way
	}
	const UCharacterDataComponent *ActorComp = GetCharacterDataComponent(Actor);
	const bool bFallen = ActorComp && !ActorComp->bIsAlive;
	const bool bAwayFromSlot = bHasGridPosition && GridPositionOwner.Get() == Actor &&
							   !Actor->GetActorLocation().Equals(GridPosition, FALLEN_HOME_TOLERANCE);
	if (!bFallen || !bAwayFromSlot)
	{
		if (UCombatAnimInstance *Anim = GetCombatAnimInstance(Actor))
		{
			Anim->SetHoldDowned(false);
		}
		return;
	}

	UE_LOG(LogWoRCombat, Log, TEXT("[ActionExecutor] %s fell %.0f away from its slot - moving it back to %s"), *Actor->GetName(),
		   FVector::Dist(Actor->GetActorLocation(), GridPosition), *GridPosition.ToCompactString());
	StartHomeDash(Actor, true);
}

void UActionExecutor::BringStandingHome(AActor *Actor, const USkillDataBase *EndedSkill)
{
	if (!Actor || FallenDashActor.Get() == Actor || !bHasGridPosition || GridPositionOwner.Get() != Actor)
	{
		return;
	}
	const UCharacterDataComponent *ActorComp = GetCharacterDataComponent(Actor);
	const float Away = FVector::Dist(Actor->GetActorLocation(), GridPosition);
	if ((ActorComp && !ActorComp->bIsAlive) || Away <= STANDING_HOME_TOLERANCE)
	{
		return;
	}
	const FString SkillName = EndedSkill ? EndedSkill->GetName() : FString(TEXT("its action"));
	if (ReturnStartLocation.IsSet())
	{
		// S-118c: a return animation played and ended off the slot: say which way, along the way home and to the side
		const FVector Home = (GridPosition - ReturnStartLocation.GetValue()).GetSafeNormal2D();
		const FVector Off = Actor->GetActorLocation() - GridPosition;
		const float Along = FVector::DotProduct(Off, Home);
		const float Side = FVector::DotProduct(Off, FVector::CrossProduct(FVector::UpVector, Home));
		UE_LOG(LogWoRCombat, Warning, TEXT("[ActionExecutor] %s ended %s %.0f cm %s its slot (%.0f cm to the side) after its return animation - moving it back (check the skill's ReturnMontage warp window)"),
			   *Actor->GetName(), *SkillName, FMath::Abs(Along), Along > 0.0f ? TEXT("past") : TEXT("short of"), Side);
	}
	else
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[ActionExecutor] %s ended %s %.0f away from its slot - moving it back (no return animation brought it home: check the skill's ReturnMontage)"),
			   *Actor->GetName(), *SkillName, Away);
	}
	StartHomeDash(Actor, false);
}

void UActionExecutor::StartHomeDash(AActor *Actor, bool bFallen)
{
	EndFallenHomeDash(); // another actor still on its way lands now
	FallenDashActor = Actor;
	bDashForFallen = bFallen;
	FallenDashStart = Actor->GetActorLocation();
	FallenDashEnd = GridPosition;
	Actor->SetActorRotation(GridRotation); // it backs away facing the field, as the return animation does
	const UWorld *World = GetWorld();
	FallenDashStartTime = World ? World->GetTimeSeconds() : 0.0f;
	StepFallenHomeDash();
}

float UActionExecutor::GetHomeDashSecondsLeft(const AActor *Actor) const
{
	const UWorld *World = GetWorld();
	if (!Actor || !World || FallenDashActor.Get() != Actor)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, FALLEN_HOME_DASH_SECONDS - static_cast<float>(World->GetTimeSeconds() - FallenDashStartTime));
}

void UActionExecutor::StepFallenHomeDash()
{
	AActor *Actor = FallenDashActor.Get();
	UWorld *World = GetWorld();
	const float Alpha = World ? (World->GetTimeSeconds() - FallenDashStartTime) / FALLEN_HOME_DASH_SECONDS : 1.0f;
	const UCharacterDataComponent *ActorComp = Actor ? GetCharacterDataComponent(Actor) : nullptr;
	const bool bRevived = bDashForFallen && ActorComp && ActorComp->bIsAlive;
	if (!Actor || Alpha >= 1.0f || bRevived)
	{
		EndFallenHomeDash();
		return;
	}
	Actor->SetActorLocation(FMath::Lerp(FallenDashStart, FallenDashEnd, FMath::Max(Alpha, 0.0f)), false, nullptr,
							ETeleportType::TeleportPhysics);
	World->GetTimerManager().SetTimerForNextTick(this, &UActionExecutor::StepFallenHomeDash);
}

void UActionExecutor::EndFallenHomeDash()
{
	AActor *Actor = FallenDashActor.Get();
	FallenDashActor = nullptr;
	if (!Actor)
	{
		return;
	}
	Actor->SetActorLocation(FallenDashEnd, false, nullptr, ETeleportType::TeleportPhysics);
	UCombatAnimInstance *Anim = ChainActor.Get() != Actor ? GetCombatAnimInstance(Actor) : nullptr; // a new action of its own keeps its hold
	if (Anim)
	{
		Anim->SetHoldDowned(false); // home: the downed pose plays here
	}
}

const FSkillVFXEntry *UActionExecutor::GetVFXEntryByRole(const USkillDataBase *Skill, EVFXRole Role)
{
	if (!Skill)
	{
		return nullptr;
	}
	for (const FSkillVFXEntry &Entry : Skill->VFXArray)
	{
		if (Entry.Role == Role && !Entry.VFX.IsNull())
		{
			return &Entry;
		}
	}
	return nullptr;
}

USkillDataBase *UActionExecutor::GetCurrentSkillData() const
{
	if (!CurrentExecutionContext.IsSet())
	{
		return nullptr;
	}

	const FAction &Action = CurrentExecutionContext->Action;
	switch (Action.ActionType)
	{
	case EActionType::Spell:
		return Action.SpellData;
	case EActionType::Ability:
		return ResolveActionSkill(Action);
	default:
		return nullptr;
	}
}

void UActionExecutor::ResolveImpactFrame(int32 Index)
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
	{
		return;
	}
	AActor *Executor = ChainActor.IsValid() ? ChainActor.Get() : CurrentExecutionContext->Executor.Get();
	USkillDataBase *Skill = GetCurrentSkillData();
	const int32 HitCount = Skill ? Skill->HitCount : 0;
	UE_LOG(LogTemp, Verbose, TEXT("[ImpactFrame] impact %d of %d for %s"),
		   Index, HitCount, *GetNameSafe(Executor));
	if (Index == 0)
	{
		// S-2: the hit end of the [TurnPace] lines (AIDecisionManager.cpp).
		UE_LOG(LogWoRCombat, Log, TEXT("[TurnPace] %.2f: %s's first impact"),
			   GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0, *GetNameSafe(Executor));
	}
	OnImpactFrame.Broadcast(Executor, Index);

	if (UDefenseSystem *DefenseSys = GetDefenseSystem())
	{
		const bool bAnimationFinished = CurrentExecutionContext->bAnimationFinished;
		TArray<AActor *> DefendersToApply;
		TArray<AActor *> DefendersToClose;
		for (auto &Pair : CurrentExecutionContext->PendingDefenses)
		{
			FPendingDefenseContext &Ctx = Pair.Value;
			if (Ctx.ExpectedImpacts <= 0)
			{
				continue;
			}
			AActor *Defender = Pair.Key.Get();
			if (!Defender)
			{
				continue;
			}
			if (Index != Ctx.ImpactsLanded)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Stage2] impact index %d != drain pointer %d for %s — out-of-order/gapped notify (authoring-contract)"),
					   Index, Ctx.ImpactsLanded, *Defender->GetName());
			}
			DefendersToApply.Add(Defender);
			if (++Ctx.ImpactsLanded >= Ctx.ExpectedImpacts && bAnimationFinished)
			{
				DefendersToClose.Add(Defender);
			}
		}
		const double ImpactTime = UDefenseSystem::GetDefenseClockSeconds(this);
		for (AActor *Defender : DefendersToApply)
		{
			FPendingDefenseContext *Ctx = CurrentExecutionContext->PendingDefenses.Find(Defender);
			if (!Ctx)
			{
				continue;
			}
			const FDefenseDifficultyTriple MeleeDifficulty =
				CurrentExecutionContext->ResolvedDifficulty.IsValidIndex(Index)
					? CurrentExecutionContext->ResolvedDifficulty[Index]
					: FDefenseDifficultyTriple();
			ResolveImpactDefense(Defender, Index, ImpactTime, MeleeDifficulty);
			StashHitFlags(*Ctx, CurrentExecutionContext->ResolvedHitFlags, Index);
			ApplyOneImpact(Ctx->Attacker.Get(), Defender, *Ctx, Index);
		}
		if (CurrentExecutionContext->ResolvedHitFlags.IsValidIndex(Index) &&
			CurrentExecutionContext->ResolvedHitFlags[Index].bInterruptable &&
			AllInterruptSucceeded())
		{
			InterruptAsyncAction(Executor, ChainSkill ? ChainSkill : Skill);
			return;
		}
		for (AActor *Defender : DefendersToClose)
		{
			UE_LOG(LogTemp, Verbose, TEXT("[ImpactFrame] impacts + animation done for %s — closing window"),
				   *GetNameSafe(Defender));
			DefenseSys->CloseDefenseWindow(Defender);
		}
	}
}

void UActionExecutor::RouteImpactFrame(int32 Index)
{
	AActor *Actor = ChainActor.IsValid() ? ChainActor.Get()
				  : CurrentExecutionContext.IsSet() ? CurrentExecutionContext->Executor.Get()
													: nullptr;
	if (WoRSkillAbilities::SendImpactEvent(Actor, Index))
	{
		return;
	}
	ResolveImpactFrame(Index);
}

void UActionExecutor::OnCombatNotifyReceived(ECombatNotifyFamily Family, int32 Index)
{
	if (!CurrentExecutionContext.IsSet() || !CurrentExecutionContext->bInProgress)
	{
		return;
	}
	if (MontagePhase == EMontagePhase::Approach && (Family == ECombatNotifyFamily::Impact || Family == ECombatNotifyFamily::Cast))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Runner] %s notify %d ignored: the approach leg is a dash, not a hit (S-115)"),
			   *UEnum::GetValueAsString(Family), Index);
		return;
	}

	switch (Family)
	{
	case ECombatNotifyFamily::VFX:
	{
		USkillDataBase *Skill = GetCurrentSkillData();
		if (!Skill)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Runner] VFX notify %d with no skill data — skipping"), Index);
			return;
		}
		if (!Skill->VFXArray.IsValidIndex(Index))
		{
			// S-108b: a skill with no VFX entries sharing a montage that carries VFX notifies is normal, not a data gap
			if (Skill->VFXArray.IsEmpty())
			{
				UE_LOG(LogTemp, Verbose, TEXT("[Runner] VFX notify %d skipped: %s has no VFX entries"), Index,
					   *GetNameSafe(Skill));
				return;
			}
			UE_LOG(LogTemp, Warning, TEXT("[Runner] VFX index %d out of range on %s (%d entries)"), Index,
				   *GetNameSafe(Skill), Skill->VFXArray.Num());
			return;
		}
		const EVFXRole Role = Skill->VFXArray[Index].Role;
		if (Role == EVFXRole::Impact || Role == EVFXRole::CritImpact)
		{
			// Q-369b
			UE_LOG(LogTemp, Warning, TEXT("[Runner] VFX notify %d on %s plays the %s entry: remove the notify (B-369)"),
				   Index, *GetNameSafe(Skill), Role == EVFXRole::CritImpact ? TEXT("CritImpact") : TEXT("Impact"));
		}
		SpawnVFXArrayEntry(Skill->VFXArray[Index], Index);
		return;
	}

	case ECombatNotifyFamily::Impact:
	{
		double PredictedAt = 0.0;
		if (PredictedImpacts.RemoveAndCopyValue(Index, PredictedAt) && GetWorld())  // S-17b, S-17c
		{
			UE_LOG(LogWoRCombat, Log, TEXT("[DefenseCue] impact %d landed %+.2f s from the cue's prediction"), Index,
				   GetWorld()->GetTimeSeconds() - PredictedAt);
		}
		RouteImpactFrame(Index);
		return;
	}

	case ECombatNotifyFamily::Cast:
	{
		USkillDataBase *CurrentSkill = GetCurrentSkillData();
		AActor *CurrentCaster = PendingExecutionActor;
		ESpellElement ActionElement = CurrentExecutionContext.IsSet()
										  ? CurrentExecutionContext->PartialResult.AttackElement
										  : ESpellElement::None;

		if (!CurrentSkill || !CurrentCaster)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Runner] Cast notify %d — no active skill or caster"), Index);
			return;
		}

		// S-99: the pending spell fields belong to this cast only when it is that spell. An ability (Force Strike) never sets
		// them, and a spell that never reached its animation end leaves its targets there (an enemy's spell at our Spirit),
		// so an ability's projectile flew at our own ally. Others fall back to the action's own targets and damage.
		const bool bPendingSpellIsThisCast = PendingSpellCaster == CurrentCaster && PendingSpellData == CurrentSkill;
		if (!bPendingSpellIsThisCast && PendingSpellTargets.Num() > 0)
		{
			UE_LOG(LogWoRCombat, Log, TEXT("[Runner] %s's Cast notify %d ignores %s's stale spell targets (%d)"),
				   *CurrentCaster->GetName(), Index, *GetNameSafe(PendingSpellCaster), PendingSpellTargets.Num());
		}

		// S-149: a no-hit cast (a heal, a buff) has no last hit to cut its recovery after; its last Cast notify is that moment (its effects land at the
		// cut's finish). Not a projectile still to fly: its effects would land before it arrives.
		const bool bLastCast = CurrentSkill->CastArray.IsEmpty() ||
							   (Index == CurrentSkill->CastArray.Num() - 1 && CurrentSkill->CastArray[Index].DeliveryType != ESpellDeliveryType::Projectile);
		if (bLastCast && SupportSkillRules::IsFriendlyNoDamageSkill(CurrentSkill))
		{
			ScheduleSpellRecoveryCut();
		}
		if (CurrentSkill->CastArray.IsEmpty())
		{
			if (USpellData *AsSpell = Cast<USpellData>(CurrentSkill))
			{
				SpawnSpellVFX(CurrentCaster, AsSpell, bPendingSpellIsThisCast ? PendingSpellSize : 1.0f,
							  bPendingSpellIsThisCast ? PendingSpellTargets : TArray<AActor *>(),
							  bPendingSpellIsThisCast ? PendingSpellDamage : 0);
			}
			return;
		}
		if (!CurrentSkill->CastArray.IsValidIndex(Index))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Runner] Cast index %d out of range (%d entries)"),
				   Index, CurrentSkill->CastArray.Num());
			return;
		}
		DispatchSpellCast(CurrentCaster, CurrentSkill, ActionElement, CurrentSkill->CastArray[Index],
						  bPendingSpellIsThisCast ? PendingSpellSize : 1.0f,
						  bPendingSpellIsThisCast ? PendingSpellTargets : TArray<AActor *>(),
						  bPendingSpellIsThisCast ? PendingSpellDamage : 0, Index);
		return;
	}

	case ECombatNotifyFamily::SFX:
	{
		const USkillDataBase *Skill = GetCurrentSkillData();
		AActor *Caster = PendingExecutionActor;
		if (!Skill || !Caster || !Skill->SFXArray.IsValidIndex(Index))
		{
			UE_LOG(LogWoR, Verbose, TEXT("[Runner] SFX notify %d: no entry (%d sounds)"), Index, Skill ? Skill->SFXArray.Num() : 0);
			return;
		}
		const FSkillSFXEntry &Entry = Skill->SFXArray[Index];
		if (Entry.Role != ESFXRole::Notify)
		{
			UE_LOG(LogWoR, Warning, TEXT("[Runner] SFX notify %d on %s: '%s' is an Impact sound (it plays on each hit, not from a notify)"),
				   Index, *GetNameSafe(Skill), *Entry.Label);
			return;
		}
		const ACharacter *Character = Cast<ACharacter>(Caster);
		if (Entry.Attach == EVFXAttach::CasterSocket && Character && Character->GetMesh() &&
			Character->GetMesh()->DoesSocketExist(Entry.SocketName))
		{
			SkillSounds::PlayAttached(Entry, Character->GetMesh(), Entry.SocketName);
			return;
		}
		FVector Location;
		if (ResolveVFXAttachLocation(Entry.Attach, Entry.SocketName, Index, Location))
		{
			SkillSounds::PlayAtLocation(Caster, Entry, Location);
		}
		return;
	}
	}
}

void UActionExecutor::SpawnVFXArrayEntry(const FSkillVFXEntry &Entry, int32 Index)
{
	AActor *Caster = PendingExecutionActor;
	if (!Caster)
	{
		return;
	}

	// D-170
	TSoftObjectPtr<UNiagaraSystem> EntryVFX = Entry.VFX;
	if (Entry.Role == EVFXRole::Muzzle)
	{
		const FAction *CastAction = (CurrentExecutionContext.IsSet() && CurrentExecutionContext->Executor.Get() == Caster)
										? &CurrentExecutionContext->Action
										: nullptr;
		const FCastVisualChoice CastChoice = CastVisuals::ResolveForCaster(
			Caster, CastAction, Cast<USpellData>(GetCurrentSkillData()) != nullptr, Entry.VFX);
		UE_LOG(LogWoR, Verbose, TEXT("[CastVFX] %s VFX[%d]: %s"), *GetNameSafe(Caster), Index, *CastVisuals::GetChoiceString(CastChoice));
		EntryVFX = CastChoice.VFX;
	}
	UNiagaraSystem *System = EntryVFX.LoadSynchronous();
	if (!System)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Runner] VFX[%d] '%s' has no asset"), Index, *Entry.Label);
		return;
	}

	UNiagaraComponent *Spawned = nullptr;
	FCosmeticVFX ForClients;
	ForClients.System = System;
	ForClients.Scale = Entry.Scale;

	if (Entry.Attach == EVFXAttach::CasterSocket)
	{
		ACharacter *Character = Cast<ACharacter>(Caster);
		if (Character && Character->GetMesh() && Character->GetMesh()->DoesSocketExist(Entry.SocketName))
		{
			ForClients.bAttached = true;
			ForClients.Socket = Entry.SocketName;
			ForClients.Location = Caster->GetActorLocation();
			Spawned = UNiagaraFunctionLibrary::SpawnSystemAttached(
				System, Character->GetMesh(), Entry.SocketName,
				FVector::ZeroVector, FRotator::ZeroRotator, FVector(Entry.Scale),
				EAttachLocation::SnapToTarget, true, ENCPoolMethod::None);
		}
	}

	if (!Spawned)
	{
		FVector SpawnLoc;
		if (!ResolveVFXAttachLocation(Entry.Attach, Entry.SocketName, Index, SpawnLoc))
		{
			return;
		}
		ForClients.Location = SpawnLoc;
		Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(), System, SpawnLoc, FRotator::ZeroRotator, FVector(Entry.Scale),
			true, true);
	}

	if (Spawned && Entry.bElementTinted)
	{
		const bool bIsBD = UBrokenDarknessManager::IsInBDForm(Caster);
		const ESpellElement Element = CurrentExecutionContext->PartialResult.AttackElement;
		const FHybridSpellColorData Colors = UHybridSpellColors::GetInfusionColors(Element, bIsBD);
		Spawned->SetColorParameter(FName("CoreColor"), Colors.PrimaryColor);
		Spawned->SetColorParameter(FName("EdgeColor"), Colors.BlendedColor);
		ForClients.bTinted = true;
		ForClients.CoreColor = Colors.PrimaryColor;
		ForClients.EdgeColor = Colors.BlendedColor;
		if (EffectTint::ShouldSetSoftTofuColour(Element))
		{
			EffectTint::SetSoftTofuColour(*Spawned, Colors.PrimaryColor);
			ForClients.bSoftTofuColour = true;
		}
	}
	if (Spawned)
	{
		if (UCombatPresentationComponent *Presentation = UCombatPresentationComponent::Find(Caster))
		{
			Presentation->SendVFX(ForClients);
		}
	}

	UE_LOG(LogTemp, Verbose, TEXT("[Runner] VFX[%d] '%s' spawned (attach=%d, scale=%.2f)"),
		   Index, *Entry.Label, (int32)Entry.Attach, Entry.Scale);
}

bool UActionExecutor::ResolveVFXAttachLocation(EVFXAttach Attach, FName SocketName, int32 Index, FVector &OutLoc) const
{
	AActor *Caster = PendingExecutionActor;
	if (!Caster)
	{
		return false;
	}

	AActor *Target = nullptr;
	if (CurrentExecutionContext.IsSet())
	{
		for (AActor *Candidate : CurrentExecutionContext->Action.Targets)
		{
			if (IsValid(Candidate))
			{
				Target = Candidate;
				break;
			}
		}
	}

	switch (Attach)
	{
	case EVFXAttach::Target:
		if (!Target)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Runner] VFX[%d] wants Target, none available — skipping"), Index);
			return false;
		}
		OutLoc = Target->GetActorLocation();
		return true;

	case EVFXAttach::ImpactPoint:
		OutLoc = Target ? Target->GetActorLocation() : Caster->GetActorLocation();
		return true;

	case EVFXAttach::CasterSocket:
		UE_LOG(LogTemp, Warning, TEXT("[Runner] VFX[%d] socket '%s' invalid, using caster location"),
			   Index, *SocketName.ToString());
		OutLoc = Caster->GetActorLocation();
		return true;

	case EVFXAttach::Caster:
	case EVFXAttach::World: // TODO: no authored world point yet — caster loc
	default:
		OutLoc = Caster->GetActorLocation();
		return true;
	}
}
