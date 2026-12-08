
#include "Combat/Camera/CombatCameraDirector.h"
#include "Combat/Camera/CombatCameraComponent.h"
#include "Combat/Camera/CameraFramingChecks.h"
#include "Combat/Camera/SignatureCameraCap.h"
#include "Debug/Perf/FrameTimeDebug.h"
#include "HAL/IConsoleManager.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Actions/ActionStructs.h"
#include "Combat/Actions/ApproachWarp.h"
#include "Combat/Defense/DefenseSystem.h"
#include "Combat/WoRFightSubsystem.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatAnimInstance.h"
#include "GameFramework/Character.h"
#include "Combat/Boss/BossData.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Engine/LocalPlayer.h"
#include "Character/CharacterData.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/ShapeComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "SceneView.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Save/SaveSubsystem.h"
#include "Skills/Definitions/SupportSkillRules.h"
#include "Combat/WoRFightSubsystem.h"
#include "UI/Combat/BossTitleWidget.h"
#include "UI/Combat/Battle/BattleHUDView.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/Engine.h"
#include "TimerManager.h"
#include "WoRLog.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"

namespace CombatCameraTiming
{
	// TODO: tune in PIE (B-157).
	constexpr float TurnBlendSeconds = 0.6f;
	// TODO: tune in PIE (B-370).
	constexpr float DefenceBlendSeconds = 0.25f;
	// TODO: tune in PIE (B-157).
	constexpr float ShotStepSeconds = 1.0f / 60.0f;
	constexpr float ShotCutSeconds = 0.2f;
	// TODO: tune (debug only).
	constexpr float BossCinematicPreviewDefaultSeconds = 3.0f;
	// TODO: tune in PIE (study estimate ~0.3 s).
	constexpr float MenuStepSeconds = 0.3f;
}

namespace CombatCameraTurnStart
{
	// S-123: faster than this at its turn start, a fighter is still moving (logged)
	constexpr float MovingSpeed = 10.0f;
}

namespace CombatCameraTargetShape
{
	// TODO: tune in PIE.
	constexpr float DefaultTargetHeight = 180.0f;
}

namespace
{
	const USkillDataBase *GetActionSkill(const FAction &Action)
	{
		return Action.ActionType == EActionType::Spell ? static_cast<const USkillDataBase *>(Action.SpellData) : Action.SkillData;
	}

	USaveSubsystem *FindSaveSubsystem(const UActorComponent *Component)
	{
		const UWorld *World = Component ? Component->GetWorld() : nullptr;
		UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
	}

	/** S-107c/d: a front push's subject (arm beat, boss entrance), as its capsule centre and half-height (its colliding bounds without a capsule). */
	struct FBodyFit
	{
		FVector Centre = FVector::ZeroVector;
		float HalfHeight = 0.0f;
	};

	FBodyFit GetBodyFit(const AActor &Subject)
	{
		FBodyFit Fit;
		if (const UCapsuleComponent *Capsule = Subject.FindComponentByClass<UCapsuleComponent>())
		{
			Fit.Centre = Capsule->GetComponentLocation();
			Fit.HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			return Fit;
		}
		FVector Extent = FVector::ZeroVector;
		Subject.GetActorBounds(/*bOnlyCollidingComponents=*/true, Fit.Centre, Extent);
		Fit.HalfHeight = Extent.Z;
		return Fit;
	}

	/** S-107e: the shot's vertical half-angle tangent through Camera's own lens on the viewer's viewport (S-107d read the viewer's
	 *  projection, which at the boss entrance was still the field camera's). A camera not spawned yet uses ACameraActor's lens. */
	float GetShotVerticalHalfTan(const APlayerController *Viewer, const UCombatCameraComponent *Camera, float ShotFov, bool &bOutFromProjection)
	{
		const ULocalPlayer *Local = Viewer ? Viewer->GetLocalPlayer() : nullptr;
		const FViewport *Viewport = Local && Local->ViewportClient ? Local->ViewportClient->Viewport : nullptr;
		const ACameraActor *Actor = Camera && Camera->GetCameraActor() ? Camera->GetCameraActor() : GetDefault<ACameraActor>();
		const UCameraComponent *Lens = Actor->GetCameraComponent();
		const FIntPoint ViewSize = Viewport ? Viewport->GetSizeXY() : FIntPoint::ZeroValue;
		bOutFromProjection = Local && Lens && ViewSize.X > 0 && ViewSize.Y > 0;
		return bOutFromProjection
				   ? FCombatCameraRules::GetLensVerticalHalfTan(ShotFov, Lens->AspectRatio, ViewSize, Local->AspectRatioAxisConstraint)
				   : FCombatCameraRules::GetVerticalHalfTan(ShotFov, FCombatCameraRules::FallbackAspectRatio, /*bKeepsHorizontalFov=*/true);
	}

	bool MeasureApproach(const AActor *Caster, const AActor *Target, const USkillDataBase *Skill, bool bRitualFire, FVector &OutStrike,
						 FApproachBurst &OutBurst);

	/** S-113: each actor's share of the frame height from View, for the editor to measure ("Boss 24%, Hero 61%"); Moved is measured at MovedTo. */
	FString GetHeightShareString(const FTransform &View, float VerticalHalfTan, TConstArrayView<const AActor *> Actors, const AActor *Moved = nullptr,
								 const FVector &MovedTo = FVector::ZeroVector)
	{
		TArray<FString> Parts;
		for (const AActor *Actor : Actors)
		{
			if (!IsValid(Actor))
			{
				continue;
			}
			FBodyFit Fit = GetBodyFit(*Actor);
			if (Actor == Moved)
			{
				Fit.Centre += MovedTo - Actor->GetActorLocation();
			}
			constexpr float PERCENT = 100.0f;
			Parts.Add(FString::Printf(TEXT("%s %.0f%%"), *Actor->GetName(),
									  PERCENT * FCombatCameraRules::GetHeightShare(View, Fit.Centre, Fit.HalfHeight, VerticalHalfTan)));
		}
		return FString::Join(Parts, TEXT(", "));
	}

	void LogBodyFit(const TCHAR *Shot, const AActor &Subject, const FBodyFit &Fit, float VerticalHalfTan, bool bFromProjection)
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[CameraDirector] %s on %s: half-height %.0f, vertical half-tan %.3f (%s)"), Shot, *Subject.GetName(),
			   Fit.HalfHeight, VerticalHalfTan, bFromProjection ? TEXT("the combat lens on the viewport") : TEXT("fallback, horizontal FOV at 16:9"));
	}
}

namespace CombatCameraBindings
{
	const FName CasterTag(TEXT("Caster"));
	const FName TargetsTag(TEXT("Targets"));
	const FName BossTag(TEXT("Boss"));
	const FName PartyTag(TEXT("Party"));
	// S-88: above the hidden HUD
	constexpr int32 BossTitleZOrder = 50;
}

void UCombatCameraDirector::BeginCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, UActionExecutor *Executor)
{
	EndCombat();
	if (const USaveSubsystem *Save = FindSaveSubsystem(this))
	{
		TurnViewStyle = Save->GetTurnViewStyle();
		bCameraMovementOff = Save->IsFightCameraMovementOff();  // D-190, D-078
	}
	bInCombat = true;
	bActedSinceTurnStart = false;
	WideShownAt = -1.0;
	HandoverCount = 0;
	DefencePunchesDropped = 0;
	bActedSinceAsked = false;
	SameTurnReturnCount = 0;
	ComboRecutCount = 0;
	LocalCombatants.Append(LocalParty);
	OpposingCombatants.Append(OpposingParty);

	for (const TArray<TObjectPtr<AActor>> *Team : {&LocalCombatants, &OpposingCombatants})
	{
		for (AActor *Actor : *Team)
		{
			if (!IsValid(Actor))
			{
				continue;
			}
			UCombatCameraComponent *Camera = Actor->FindComponentByClass<UCombatCameraComponent>();
			if (!Camera)
			{
				Camera = NewObject<UCombatCameraComponent>(Actor, MakeUniqueObjectName(Actor, UCombatCameraComponent::StaticClass(), TEXT("CombatCamera")));
				Camera->RegisterComponent();
			}
			Cameras.Add(Camera);
		}
	}

	for (AActor *Actor : OpposingCombatants)
	{
		if (UBossPhaseComponent *Phases = IsValid(Actor) ? Actor->FindComponentByClass<UBossPhaseComponent>() : nullptr)
		{
			Phases->OnBossPhaseReached.AddUniqueDynamic(this, &UCombatCameraDirector::HandleBossPhaseReached);
			BoundBossPhases.Add(Phases);
		}
	}

	if (ACombatOrchestrator *Orchestrator = Cast<ACombatOrchestrator>(GetOwner()))
	{
		Orchestrator->OnActorTurnStarted.AddUniqueDynamic(this, &UCombatCameraDirector::HandleActorTurnStarted);
		Orchestrator->OnActionRequested.AddUniqueDynamic(this, &UCombatCameraDirector::HandleActionRequested);
	}
	if (Executor)
	{
		Executor->OnActionStarted.AddUniqueDynamic(this, &UCombatCameraDirector::HandleActionStarted);
		Executor->OnDamageDealt.AddUniqueDynamic(this, &UCombatCameraDirector::HandleDamageDealt);
		Executor->OnProjectileLaunched.AddUniqueDynamic(this, &UCombatCameraDirector::HandleProjectileLaunched);
		Executor->OnReturnStarted.AddUniqueDynamic(this, &UCombatCameraDirector::HandleReturnStarted);
		BoundExecutor = Executor;
	}
	if (UDefenseSystem *Defense = WoRFight::Get<UDefenseSystem>(this))
	{
		Defense->OnDefenseResolved.AddUniqueDynamic(this, &UCombatCameraDirector::HandleDefenseResolved);
		BoundDefense = Defense;
	}
	MenuDepth = CommandMenuRules::MAIN_MENU_DEPTH;
	MenuStepCount = 0;
	HighlightedTarget.Reset();
	HighlightTargetCount = 0;
	bTargetViewShowing = false;
	TargetMoveCount = 0;
	IntelSubject.Reset();
	bIntelViewShowing = false;
	IntelMoveCount = 0;
	if (UCombatCommandMenuSubsystem *Menu = WoRFight::Get<UCombatCommandMenuSubsystem>(this))
	{
		Menu->OnMenuDepthChanged.AddUniqueDynamic(this, &UCombatCameraDirector::HandleMenuDepthChanged);
		Menu->OnTargetHighlighted.AddUniqueDynamic(this, &UCombatCameraDirector::HandleTargetHighlighted);
		BoundMenu = Menu;
	}

	if (APlayerController *Viewer = GetViewer())
	{
		ViewTargetBeforeCombat = Viewer->GetViewTarget();
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Fight started: %d cameras, turn view %s"), Cameras.Num(), *UEnum::GetValueAsString(TurnViewStyle));
}

void UCombatCameraDirector::EndCombat()
{
	if (!bInCombat)
	{
		return;
	}
	bInCombat = false;
	WideShownAt = -1.0;
	ClearDefenceHandOff();
	EndBossCinematic(false);
	for (const TWeakObjectPtr<UBossPhaseComponent> &Phases : BoundBossPhases)
	{
		if (UBossPhaseComponent *Component = Phases.Get())
		{
			Component->OnBossPhaseReached.RemoveDynamic(this, &UCombatCameraDirector::HandleBossPhaseReached);
		}
	}
	BoundBossPhases.Reset();
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BreakApartTimer);
		World->GetTimerManager().ClearTimer(KillShotPreviewTimer);
	}
	if (AActor *Victim = KillShotVictim.Get())
	{
		const UCombatCameraComponent *Camera = Victim->FindComponentByClass<UCombatCameraComponent>();
		if (ACameraActor *CameraActor = Camera ? Camera->GetCameraActor() : nullptr)
		{
			SetDarkened(CameraActor->GetCameraComponent(), false);
		}
		Victim->SetActorHiddenInGame(false);
	}
	KillShotVictim.Reset();
	StopSequence();
	StopShotPattern();
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WideBeatTimer);
	}
	bHandoverPending = false;
	HandoverFrom.Reset();
	HandoverTo.Reset();
	bActedSinceAsked = false;
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DeferredTurnTimer);
	}
	bTurnStartDeferred = false;
	DeferredTurnActor.Reset();
	ClearDefendWait();
	PendingActionEndHold = 0.0f;
	ClearArmBeat();

	if (ACombatOrchestrator *Orchestrator = Cast<ACombatOrchestrator>(GetOwner()))
	{
		Orchestrator->OnActorTurnStarted.RemoveDynamic(this, &UCombatCameraDirector::HandleActorTurnStarted);
		Orchestrator->OnActionRequested.RemoveDynamic(this, &UCombatCameraDirector::HandleActionRequested);
	}
	if (UActionExecutor *Executor = BoundExecutor.Get())
	{
		Executor->OnActionStarted.RemoveDynamic(this, &UCombatCameraDirector::HandleActionStarted);
		Executor->OnDamageDealt.RemoveDynamic(this, &UCombatCameraDirector::HandleDamageDealt);
		Executor->OnProjectileLaunched.RemoveDynamic(this, &UCombatCameraDirector::HandleProjectileLaunched);
		Executor->OnReturnStarted.RemoveDynamic(this, &UCombatCameraDirector::HandleReturnStarted);
	}
	if (UDefenseSystem *Defense = BoundDefense.Get())
	{
		Defense->OnDefenseResolved.RemoveDynamic(this, &UCombatCameraDirector::HandleDefenseResolved);
	}
	BoundDefense.Reset();
	BoundExecutor.Reset();
	if (UCombatCommandMenuSubsystem *Menu = BoundMenu.Get())
	{
		Menu->OnMenuDepthChanged.RemoveDynamic(this, &UCombatCameraDirector::HandleMenuDepthChanged);
		Menu->OnTargetHighlighted.RemoveDynamic(this, &UCombatCameraDirector::HandleTargetHighlighted);
	}
	BoundMenu.Reset();
	MenuDepth = CommandMenuRules::MAIN_MENU_DEPTH;
	HighlightedTarget.Reset();
	HighlightTargetCount = 0;
	bTargetViewShowing = false;
	IntelSubject.Reset();
	bIntelViewShowing = false;

	if (APlayerController *Viewer = GetViewer())
	{
		AActor *Restore = ViewTargetBeforeCombat.IsValid() ? ViewTargetBeforeCombat.Get() : Viewer->GetPawn();
		if (Restore)
		{
			Viewer->SetViewTargetWithBlend(Restore, 0.0f);
		}
	}

	for (UCombatCameraComponent *Camera : Cameras)
	{
		if (IsValid(Camera))
		{
			Camera->ReleaseCamera();
			Camera->DestroyComponent();
		}
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Fight ended: %d cameras removed"), Cameras.Num());
	Cameras.Empty();
	LocalCombatants.Empty();
	OpposingCombatants.Empty();
	ViewedActor.Reset();
	ViewTargetBeforeCombat.Reset();
	CurrentMode = ECombatCameraMode::None;
}

void UCombatCameraDirector::SetTurnViewStyle(ETurnViewStyle NewStyle)
{
	TurnViewStyle = NewStyle;
	if (USaveSubsystem *Save = FindSaveSubsystem(this))
	{
		Save->SetTurnViewStyle(NewStyle);
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Turn view: %s"), *FCombatCameraRules::GetTurnViewStyleName(NewStyle).ToString());
	if (bInCombat && !PlayingSequence && !IsShotPlaying())
	{
		ShowTurnView();
		ReapplyHighlightedTarget();
	}
}

void UCombatCameraDirector::SetCameraMovementOff(bool bOff)
{
	bCameraMovementOff = bOff;
	if (USaveSubsystem *Save = FindSaveSubsystem(this))
	{
		Save->SetFightCameraMovementOff(bOff);
	}
	if (bOff)
	{
		ClearDefenceHandOff();  // D-078
	}
	StopCinematicIfNowSkipped();
	if (bInCombat && !PlayingSequence && !IsShotPlaying())
	{
		ShowTurnView();
		ReapplyHighlightedTarget();
	}
}

void UCombatCameraDirector::SetSkillCinematics(ESkillCinematics NewSetting)
{
	SkillCinematics = NewSetting;
	StopCinematicIfNowSkipped();
}

void UCombatCameraDirector::SetEnemySkillCinematics(bool bOn)
{
	bEnemySkillCinematics = bOn;
	StopCinematicIfNowSkipped();
}

void UCombatCameraDirector::StopCinematicIfNowSkipped()
{
	if (!bInCombat || (!PlayingSequence && !IsShotPlaying()))
	{
		return;
	}
	const AActor *Caster = PlayingSequence ? SequenceCaster.Get() : ShotCaster.Get();
	const bool bStillPlays = FCombatCameraRules::ShouldPlayCinematic(
		SkillCinematics, bCameraMovementOff, OpposingCombatants.Contains(Caster), bEnemySkillCinematics);
	if (!bStillPlays)
	{
		StopSequence();
		ShowTurnView();
	}
}

void UCombatCameraDirector::SetSkipCinematicAfterHit(bool bSkip)
{
	bSkipCinematicAfterHit = bSkip;
}

void UCombatCameraDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndCombat();
	Super::EndPlay(EndPlayReason);
}

void UCombatCameraDirector::HandleActorTurnStarted(AActor *Actor, int32 TurnNumber)
{
	if (bTurnStartDeferred)
	{
		PlayDeferredTurnStart();
	}
	UWorld *World = GetWorld();
	if (World && DefendAttacker.IsValid() && Actor != DefendAttacker.Get())
	{
		const bool bHitLanded = DefendHitTime >= 0.0;
		const TOptional<float> Wait = FCombatCameraRules::GetDefendTurnWait(
			true, bHitLanded, bHitLanded ? static_cast<float>(World->GetTimeSeconds() - DefendHitTime) : 0.0f);
		const float Seconds = Wait.Get(FCombatCameraRules::DefendHitWaitLimitSeconds);
		if (Seconds > 0.0f)
		{
			DeferTurnStart(Actor, TurnNumber, Seconds);
			UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's turn: the defend camera holds %s's %s (up to %.2f s)"), *GetNameSafe(Actor),
				   *GetNameSafe(DefendAttacker.Get()), bHitLanded ? TEXT("hit") : TEXT("coming hit"), Seconds);
			return;
		}
	}
	ClearDefendWait();
	// S-104: the arm beat plays out; S-122: so does a hit reaction (the next turn's menu opened over a guarded Shockwave hit)
	const float HitReactionLeft = GetHitReactionSecondsLeft();
	const float HomeMoveLeft = GetHomeMoveSecondsLeft(Actor);  // S-123: a fighter acting again waits until it is home
	const float ActionEndHold = FMath::Max(FMath::Max3(PendingActionEndHold, GetArmBeatSecondsLeft(), HitReactionLeft), HomeMoveLeft);
	PendingActionEndHold = 0.0f;
	const bool bHoldTurn = World && ActionEndHold > 0.0f;
	ClearArmBeat(/*bKeepHudHidden=*/bHoldTurn);  // the hold covers the rest of the beat; its own timer would cut the turn change
	if (bHoldTurn)
	{
		DeferTurnStart(Actor, TurnNumber, ActionEndHold);
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's turn: %s for %.2f s"), *GetNameSafe(Actor),
			   HomeMoveLeft >= ActionEndHold ? TEXT("it finishes its move home")
			   : HitReactionLeft >= ActionEndHold ? TEXT("a hit reaction plays out")
											: TEXT("the last action holds (an attacker home, a support cast's effect)"),
			   ActionEndHold);
		return;
	}
	if (const float Speed = Actor ? Actor->GetVelocity().Size2D() : 0.0f; Speed > CombatCameraTurnStart::MovingSpeed)
	{
		// S-123: the editor saw a menu open while its fighter still walked home; says whether it was still moving
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's turn starts while it still moves (%.0f cm/s)"), *GetNameSafe(Actor), Speed);
	}
	FlushPendingHandover();
	AActor *From = ViewedActor.Get();
	const bool bSomeoneActed = bActedSinceTurnStart;
	bActedSinceTurnStart = false;
	bActedSinceAsked = false;
	ViewedActor = Actor;
	MenuDepth = CommandMenuRules::MAIN_MENU_DEPTH;
	HighlightedTarget.Reset();
	HighlightTargetCount = 0;
	ClearDefenceHandOff();
	if (IsBossCinematicPlaying())
	{
		BroadcastHandover(From, Actor);
		return;
	}
	StopSequence();
	StartTurnChange(From, Actor, bSomeoneActed, true);
}

void UCombatCameraDirector::HandleMenuDepthChanged(AActor *Actor, int32 NewDepth)
{
	if (!bInCombat)
	{
		return;
	}
	if (bTurnStartDeferred && Actor && Actor == DeferredTurnActor.Get())
	{
		PlayDeferredTurnStart();
	}
	if (Actor != ViewedActor.Get())
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Menu depth %d for %s, not the viewed %s: ignored"), NewDepth,
			   *GetNameSafe(Actor), *GetNameSafe(ViewedActor.Get()));
		return;
	}
	SetMenuDepth(NewDepth);
}

void UCombatCameraDirector::SetMenuDepth(int32 NewDepth)
{
	const int32 Depth = FMath::Clamp(NewDepth, 0, FCombatCameraRules::MaxMenuDepth);
	if (Depth == MenuDepth)
	{
		return;
	}
	MenuDepth = Depth;
	const bool bTurnViewShowing = CurrentMode == ECombatCameraMode::Turn && !PlayingSequence && !IsShotPlaying();
	if (!bInCombat || !bTurnViewShowing)
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Menu depth %d: camera holds (mode %s)"), Depth, *UEnum::GetValueAsString(CurrentMode));
		return;
	}
	StepTurnViewForMenu();
}

void UCombatCameraDirector::StepTurnViewForMenu()
{
	AActor *Actor = ViewedActor.Get();
	if (!Actor || !MoveTurnCamera(GetTurnViewWithHeight(BuildFrame(Actor)), CombatCameraTiming::MenuStepSeconds))
	{
		return;
	}
	bTargetViewShowing = false;
	bIntelViewShowing = false;
	++MenuStepCount;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Menu depth %d: %s (%.2f s, move %d)"), MenuDepth,
		   MenuDepth > CommandMenuRules::MAIN_MENU_DEPTH ? TEXT("one step closer") : TEXT("back to the turn view"),
		   CombatCameraTiming::MenuStepSeconds, MenuStepCount);
}

bool UCombatCameraDirector::MoveTurnCamera(const FTransform &End, float Seconds)
{
	AActor *Actor = ViewedActor.Get();
	UCombatCameraComponent *Camera = Actor ? Actor->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	ACameraActor *CameraActor = Camera ? Camera->GetCameraActor() : nullptr;
	UWorld *World = GetWorld();
	if (!CameraActor || !World)
	{
		return false;
	}
	World->GetTimerManager().ClearTimer(ShotTimer);
	if (Seconds <= 0.0f)
	{
		CameraActor->SetActorTransform(End);  // S-113: keeps the turn view's lens
		return true;
	}
	ShotCamera = Camera;
	ShotMoment = ECameraShotMoment::WindUp;
	ShotProjectile.Reset();
	ActiveShot = FCameraShot();
	ActiveShot.Start = CameraActor->GetActorTransform();
	ActiveShot.End = End;
	ActiveShot.BlendSeconds = Seconds;
	ActiveShot.FieldOfView = CameraActor->GetCameraComponent()->FieldOfView;
	ShotElapsed = 0.0f;
	World->GetTimerManager().SetTimer(ShotTimer, this, &UCombatCameraDirector::StepShot, CombatCameraTiming::ShotStepSeconds, true);
	return true;
}

void UCombatCameraDirector::HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount)
{
	if (!bInCombat)
	{
		return;
	}
	if (bTurnStartDeferred && Actor && Actor == DeferredTurnActor.Get())
	{
		PlayDeferredTurnStart();
	}
	if (Actor != ViewedActor.Get())
	{
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Target %s highlighted for %s, not the viewed %s: ignored"), *GetNameSafe(Target),
			   *GetNameSafe(Actor), *GetNameSafe(ViewedActor.Get()));
		return;
	}
	SetHighlightedTarget(Target, TargetCount);
}

void UCombatCameraDirector::ReapplyHighlightedTarget()
{
	if (AActor *Target = HighlightedTarget.Get())
	{
		SetHighlightedTarget(Target, HighlightTargetCount);
	}
}

void UCombatCameraDirector::SetHighlightedTarget(AActor *Target, int32 TargetCount)
{
	HighlightedTarget = Target;
	HighlightTargetCount = Target ? TargetCount : 0;
	AActor *Actor = ViewedActor.Get();
	const bool bTurnViewShowing = bInCombat && Actor && CurrentMode == ECombatCameraMode::Turn && !PlayingSequence && !IsShotPlaying();
	if (!bTurnViewShowing)
	{
		bTargetViewShowing = false;
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Target %s: camera holds (mode %s)"), *GetNameSafe(Target), *UEnum::GetValueAsString(CurrentMode));
		return;
	}
	const float Seconds = FCombatCameraRules::GetTargetViewBlendSeconds(TurnViewStyle);
	const FCombatCameraFrame Frame = BuildFrame(Actor);
	if (Target && TargetCount >= FCombatCameraRules::MinTargetsForTargetView)
	{
		FVector Feet;
		float Height = 0.0f;
		GetTargetShape(Target, Feet, Height);
		if (MoveTurnCamera(FCombatCameraRules::ComputeTargetViewFrom(TurnViewStyle, Frame, GetTurnViewWithHeight(Frame), Feet, Height, TargetCount), Seconds))
		{
			bTargetViewShowing = true;
			bIntelViewShowing = false;
			++TargetMoveCount;
			UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Target view: %s of %d (%s, move %d)"), *Target->GetName(), TargetCount,
				   Seconds > 0.0f ? TEXT("re-aim") : TEXT("cut"), TargetMoveCount);
		}
		return;
	}
	if (!bTargetViewShowing)
	{
		return;
	}
	bTargetViewShowing = false;
	if (MoveTurnCamera(GetTurnViewWithHeight(Frame), Seconds))
	{
		++TargetMoveCount;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Target picker closed: back to the turn view (move %d)"), TargetMoveCount);
	}
}

void UCombatCameraDirector::CutBackFromTargetView()
{
	if (!bTargetViewShowing)
	{
		return;
	}
	bTargetViewShowing = false;
	if (AActor *Actor = ViewedActor.Get())
	{
		MoveTurnCamera(GetTurnViewWithHeight(BuildFrame(Actor)), 0.0f);
	}
}

void UCombatCameraDirector::SetIntelSubject(AActor *Subject)
{
	IntelSubject = Subject;
	AActor *Actor = ViewedActor.Get();
	// D-262
	const bool bTurnViewShowing = bInCombat && Actor && CurrentMode == ECombatCameraMode::Turn && !PlayingSequence && !IsShotPlaying();
	if (!bTurnViewShowing)
	{
		bIntelViewShowing = false;
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Intel %s: camera holds (mode %s)"), *GetNameSafe(Subject), *UEnum::GetValueAsString(CurrentMode));
		return;
	}
	const FCombatCameraFrame Frame = BuildFrame(Actor);
	if (Subject)
	{
		if (MoveTurnCamera(ComputeIntelViewOf(Subject, Frame), 0.0f))  // D-262
		{
			bIntelViewShowing = true;
			bTargetViewShowing = false;
			++IntelMoveCount;
			UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Intel close-up: %s (move %d)"), *Subject->GetName(), IntelMoveCount);
		}
		return;
	}
	if (!bIntelViewShowing)
	{
		return;
	}
	bIntelViewShowing = false;
	if (MoveTurnCamera(GetTurnViewWithHeight(Frame), 0.0f))
	{
		++IntelMoveCount;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Intel closed: back to the turn view (move %d)"), IntelMoveCount);
	}
	ReapplyHighlightedTarget();
}

FTransform UCombatCameraDirector::ComputeIntelViewOf(const AActor *Subject, const FCombatCameraFrame &Frame) const
{
	FVector Feet;
	float Height = 0.0f;
	GetTargetShape(Subject, Feet, Height);
	TArray<FVector> OtherBodies;
	for (const UCombatCameraComponent *Camera : Cameras)
	{
		const AActor *Other = Camera ? Camera->GetOwner() : nullptr;
		const UCharacterDataComponent *OtherData = Other ? Other->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		const bool bGone = !IsValid(Other) || Other->IsHidden() || (OtherData && !OtherData->bIsAlive);
		if (!bGone && Other != Subject)
		{
			FVector OtherFeet;
			float OtherHeight = 0.0f;
			GetTargetShape(Other, OtherFeet, OtherHeight);
			OtherBodies.Add(OtherFeet + FVector::UpVector * OtherHeight * 0.5f);
		}
	}
	return FCombatCameraRules::ComputeIntelView(Frame, Feet, Height, OtherBodies);
}

bool UCombatCameraDirector::GetIntelViewLocation(AActor *Subject, FVector &OutLocation) const
{
	if (!bInCombat || !Subject)
	{
		return false;
	}
	AActor *Focus = ViewedActor.IsValid() ? ViewedActor.Get() : Subject;
	OutLocation = ComputeIntelViewOf(Subject, BuildFrame(Focus)).GetLocation();
	return true;
}

void UCombatCameraDirector::GetTargetShape(const AActor *Target, FVector &OutFeet, float &OutHeight)
{
	OutFeet = Target ? Target->GetActorLocation() : FVector::ZeroVector;
	OutHeight = CombatCameraTargetShape::DefaultTargetHeight;
	if (!Target)
	{
		return;
	}
	FBox Body(ForceInit);
	Target->ForEachComponent<UPrimitiveComponent>(false, [Target, &Body](const UPrimitiveComponent *Primitive)
	{
		const bool bTrigger = Primitive->IsA<UShapeComponent>() && Primitive != Target->GetRootComponent() &&
							  Primitive->GetCollisionEnabled() == ECollisionEnabled::QueryOnly;
		if (Primitive->IsRegistered() && Primitive->IsCollisionEnabled() && !bTrigger)
		{
			Body += Primitive->Bounds.GetBox();
		}
	});
	if (Body.IsValid && Body.GetExtent().Z > UE_KINDA_SMALL_NUMBER)
	{
		const FVector Centre = Body.GetCenter();
		OutFeet = FVector(Centre.X, Centre.Y, Body.Min.Z);
		OutHeight = static_cast<float>(Body.GetSize().Z);
	}
}

FString UCombatCameraDirector::GetTargetViewString() const
{
	const AActor *Target = HighlightedTarget.Get();
	const FString Intel = FString::Printf(TEXT("intel close-up %s (%d moves)"), bIntelViewShowing ? TEXT("showing") : TEXT("off"), IntelMoveCount);
	if (!Target)
	{
		return FString::Printf(TEXT("target view: none (%d moves), %s"), TargetMoveCount, *Intel);
	}
	return FString::Printf(TEXT("target view: %s of %d (%s, re-aim %.2f s, %d moves), %s"), *Target->GetName(), HighlightTargetCount,
						   bTargetViewShowing ? TEXT("showing") : TEXT("held"), FCombatCameraRules::GetTargetViewBlendSeconds(TurnViewStyle),
						   TargetMoveCount, *Intel);
}

void UCombatCameraDirector::HandleActionStarted(AActor *Executor, const FAction &Action, int32 EnergyCost)
{
	if (!bInCombat)
	{
		return;
	}
	if (bTurnStartDeferred)
	{
		PlayDeferredTurnStart();
	}
	ClearDefendWait();
	// S-129: a self / ally support cast's effect reads on its caster before the turn hands over
	PendingActionEndHold = SupportSkillRules::IsFriendlyNoDamageSkill(GetActionSkill(Action)) ? FCombatCameraRules::SupportCastHoldSeconds : 0.0f;
	FlushPendingHandover();
	bActedSinceTurnStart = true;
	WideShownAt = -1.0;
	bActedSinceAsked = true;
	ClearDefenceHandOff();
	ClearArmBeat();
	CutBackFromTargetView();
	const bool bNewActor = Executor && Executor != ViewedActor.Get();
	if (bNewActor)
	{
		ViewedActor = Executor;
		MenuDepth = CommandMenuRules::MAIN_MENU_DEPTH;
	}
	if (IsBossCinematicPlaying())
	{
		return;
	}
	if (PlayArmBeat(Executor, Action))
	{
		return;
	}
	if (ScheduleDefenceHandOff(Executor, Action))
	{
		return;
	}
	const bool bPlayCinematic = FCombatCameraRules::ShouldPlayCinematic(
		SkillCinematics, bCameraMovementOff, OpposingCombatants.Contains(Executor), bEnemySkillCinematics);
	const USkillDataBase *Skill = GetActionSkill(Action);
	const bool bSkillAction = Action.ActionType == EActionType::Spell || Action.ActionType == EActionType::Ability;
	if (bPlayCinematic && bSkillAction && FCombatCameraRules::UsesShotPatterns(Skill, OpposingCombatants.Contains(Executor)))
	{
		// Q-371
		const bool bShots = StartShotPattern(Executor, Action, Skill);
		PendingActionEndHold = FMath::Max(PendingActionEndHold, FCombatCameraRules::GetActionEndHold(!OpposingCombatants.Contains(Executor), bShots));
		if (!bShots && bNewActor)
		{
			ShowTurnView();
		}
		return;
	}
	ULevelSequence *Sequence = bPlayCinematic ? ResolveSequence(Action) : nullptr;
	if (!Sequence)
	{
		const bool bShotsWerePlaying = IsShotPlaying();
		if (bShotsWerePlaying)
		{
			StopShotPattern();
		}
		if (bNewActor || bShotsWerePlaying)
		{
			ShowTurnView();
		}
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] No sequence for %s's action; keeping the turn view"), *GetNameSafe(Executor));
		return;
	}
	PlaySequence(Sequence, Executor, Action.Targets);
}

void UCombatCameraDirector::HandleActionRequested(AActor *Actor)
{
	// Q-401
	const bool bActed = bActedSinceAsked;
	bActedSinceAsked = false;
	if (!bInCombat || !bActed || !Actor || Actor != ViewedActor.Get())
	{
		return;
	}
	if (PlayingSequence || DefenceHandOffTimer.IsValid() || IsBossCinematicPlaying() || CurrentMode == ECombatCameraMode::KillShot)
	{
		return;
	}
	const UWorld *World = GetWorld();
	if (IsShotPlaying() && World && World->GetTimerManager().IsTimerActive(ShotTimer))
	{
		bSameTurnReturnPending = true;
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Same-turn return for %s waits for the shot to end"), *Actor->GetName());
		return;
	}
	ReturnToTurnView(Actor);
}

void UCombatCameraDirector::ReturnToTurnView(AActor *Actor)
{
	const ECombatCameraMode Mode = FCombatCameraRules::SelectMode(IsViewersCharacter(Actor), false, bCameraMovementOff);
	const FSameTurnReturnPlan Plan = FCombatCameraRules::PlanSameTurnReturn(true, Mode, TurnViewStyle, BuildFrame(Actor));
	UCombatCameraComponent *Camera = Actor->FindComponentByClass<UCombatCameraComponent>();
	APlayerController *Viewer = GetViewer();
	if (!Plan.bReturn || !Camera || !Viewer)
	{
		return;
	}
	FlushPendingHandover();
	StartTurnChange(Actor, Actor, /*bSomeoneActed=*/true, /*bBroadcast=*/false);
	++SameTurnReturnCount;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Same-turn return: %s acts again, the wide then a %.2f s sweep to its turn view (%d this fight)"),
		   *Actor->GetName(), Plan.BlendSeconds, SameTurnReturnCount);
}

void UCombatCameraDirector::HandleSequenceFinished()
{
	StopSequence(true);
	if (bInCombat && !DefenceHandOffTimer.IsValid())
	{
		ShowTurnView();
	}
}

void UCombatCameraDirector::HandleDamageDealt(AActor *Attacker, AActor *Target, int32 Damage, bool bCritical)
{
	MarkDefendHit(Attacker);
	if (IsShotPlaying() && Attacker == ShotCaster.Get() && bShotImpactShown &&
		FCombatCameraRules::RecutsOnLaterHit(ShotStyle, ShotTuning, GFrameCounter == LastShotHitFrame))
	{
		// Q-600i
		LastShotHitFrame = GFrameCounter;
		++ShotHitIndex;
		++ComboRecutCount;
		PlayShot(ShotCamera.Get(), ECameraShotMoment::Impact, FCombatCameraRules::ComputeComboHitShot(BuildShotContext(bCritical), ShotTuning, ShotHitIndex));
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's hit %d: re-cut to angle %d"), *GetNameSafe(Attacker), ShotHitIndex + 1,
			   ShotHitIndex % FCombatCameraRules::ComboRecutAngles);
		return;
	}
	if (IsShotPlaying() && Attacker == ShotCaster.Get() && !bShotImpactShown)
	{
		bShotImpactShown = true;
		LastShotHitFrame = GFrameCounter;
		ShotProjectile.Reset();
		if (bSkipCinematicAfterHit && GFrameCounter != ShotStartFrame)
		{
			ShowTurnView();
			return;
		}
		const ECameraShotMoment Moment = FCombatCameraRules::ImpactMomentFor(ShotTargets.Num());
		TOptional<FCameraShot> HitShot = FCombatCameraRules::ComputeStyledShot(ShotStyle, Moment, BuildShotContext(bCritical), ShotTuning);
		if (!HitShot.IsSet())
		{
			return;
		}
		if (bArrivedOnSide)
		{
			HitShot->Start = ActiveShot.End;
			HitShot->End = ActiveShot.End;
		}
		UCombatCameraComponent *Camera = !bArrivedOnSide && FCombatCameraRules::PlaysStandardShots(ShotStyle) && IsValid(Target)
											 ? Target->FindComponentByClass<UCombatCameraComponent>()
											 : nullptr;
		PlayShot(Camera ? Camera : ShotCamera.Get(), Moment, HitShot.GetValue());
		return;
	}
	if (!bSkipCinematicAfterHit || !PlayingSequence || Attacker != SequenceCaster.Get() || GFrameCounter == SequenceStartFrame)
	{
		return;
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's hit landed: cutting %s"), *GetNameSafe(Attacker), *PlayingSequence->GetName());
	StopSequence();
	ShowTurnView();
}

void UCombatCameraDirector::ShowTurnView()
{
	if (IsBossCinematicPlaying())
	{
		return;
	}
	StopShotPattern();
	WideShownAt = -1.0;
	bTargetViewShowing = false;
	bIntelViewShowing = false;
	AActor *Actor = ViewedActor.Get();
	APlayerController *Viewer = GetViewer();
	UCombatCameraComponent *Camera = Actor ? Actor->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	if (!Viewer || !Camera)
	{
		return;
	}
	CurrentMode = FCombatCameraRules::SelectMode(IsViewersCharacter(Actor), false, bCameraMovementOff);
	const FCombatCameraFrame Frame = BuildFrame(Actor);
	FTransform View = FCombatCameraRules::ComputeView(CurrentMode, TurnViewStyle, Frame, MenuDepth);
	float Fov = FCombatCameraRules::DefaultFieldOfView;
	if (CurrentMode == ECombatCameraMode::Turn)
	{
		View = FBossFramingRules::ApplyHeight(View, GetFightCameraHeight(), TurnViewStyle, Frame);
		Fov = GetTurnFieldOfView(Camera, Frame, View);
	}
	if (ACameraActor *CameraActor = Camera->ShowView(CurrentMode, View))
	{
		CameraActor->GetCameraComponent()->SetFieldOfView(Fov);  // eased by the view blend from another camera; a re-show of this one cuts
		const float Blend = CurrentMode == ECombatCameraMode::Static ? 0.0f : CombatCameraTiming::TurnBlendSeconds;
		Viewer->SetViewTargetWithBlend(CameraActor, Blend);
	}
	if (AActor *Subject = IntelSubject.Get())
	{
		SetIntelSubject(Subject);
	}
}

ULevelSequence *UCombatCameraDirector::ResolveSequence(const FAction &Action) const
{
	if (Action.ActionType != EActionType::Spell && Action.ActionType != EActionType::Ability)
	{
		return nullptr;
	}
	const USkillDataBase *Skill = GetActionSkill(Action);
	// Q-371
	const TSoftObjectPtr<ULevelSequence> Soft = Skill ? Skill->CameraSequence : TSoftObjectPtr<ULevelSequence>();
	// S-87: the fight-start preload holds these
	return Soft.IsNull() ? nullptr : WoRHitchLog::LoadNoted(Soft, TEXT("skill camera"));
}

void UCombatCameraDirector::PlaySequence(ULevelSequence *Sequence, AActor *Caster, const TArray<AActor *> &Targets)
{
	StopSequence();
	StopShotPattern();
	FMovieSceneSequencePlaybackSettings Settings;
	ALevelSequenceActor *NewActor = nullptr;
	ULevelSequencePlayer *Player = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, NewActor);
	if (!Player || !NewActor)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[CombatCamera] Could not create a player for %s"), *GetNameSafe(Sequence));
		return;
	}

	TArray<AActor *> ValidTargets;
	for (AActor *Target : Targets)
	{
		if (IsValid(Target))
		{
			ValidTargets.Add(Target);
		}
	}
	NewActor->SetBindingByTag(CombatCameraBindings::CasterTag, {Caster});
	NewActor->SetBindingByTag(CombatCameraBindings::TargetsTag, ValidTargets);

	SequencePlayer = Player;
	SequenceActor = NewActor;
	PlayingSequence = Sequence;
	SequenceCaster = Caster;
	SequenceStartFrame = GFrameCounter;
	CurrentMode = ECombatCameraMode::Action;
	Player->OnFinished.AddDynamic(this, &UCombatCameraDirector::HandleSequenceFinished);
	Player->Play();
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Playing %s (caster %s, %d targets)"),
		   *Sequence->GetName(), *GetNameSafe(Caster), ValidTargets.Num());

	LastSignatureName = Sequence->GetName();
	LastSignatureCaster = GetNameSafe(Caster);
	LastSignatureSeconds = SignatureCameraCap::GetSequenceSeconds(Sequence);
	bLastSignatureEnemy = OpposingCombatants.Contains(Caster);
	LastSignatureCutSeconds = SignatureCameraCap::GetCutSeconds(LastSignatureSeconds, bLastSignatureEnemy);
	bLastSignatureCut = false;
	bLastSignatureStoppedEarly = false;
	UWorld *World = GetWorld();
	if (LastSignatureCutSeconds > 0.0f && World && PlayingSequence)
	{
		World->GetTimerManager().SetTimer(SignatureCapTimer, this, &UCombatCameraDirector::HandleSignatureCapReached, LastSignatureCutSeconds, false);
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s is %.2f s: cutting back at the %.2f s signature cap"),
			   *LastSignatureName, LastSignatureSeconds, LastSignatureCutSeconds);
	}
}

void UCombatCameraDirector::HandleSignatureCapReached()
{
	SignatureCapTimer.Invalidate();
	if (!PlayingSequence)
	{
		return;
	}
	bLastSignatureCut = true;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s reached the signature cap: cutting back"), *PlayingSequence->GetName());
	StopSequence();
	if (bInCombat && !DefenceHandOffTimer.IsValid())
	{
		ShowTurnView();
	}
}

FString UCombatCameraDirector::GetSignatureCapString() const
{
	const FString Cap = FString::Printf(TEXT("cap %.2f s"), SignatureCameraCap::MaxSignatureSeconds);
	if (LastSignatureName.IsEmpty())
	{
		return Cap + TEXT(" | no signature sequence played yet");
	}
	FString Outcome;
	if (bLastSignatureEnemy)
	{
		Outcome = TEXT("enemy caster: not capped");
	}
	else if (LastSignatureCutSeconds <= 0.0f)
	{
		Outcome = TEXT("within the cap");
	}
	else
	{
		Outcome = FString::Printf(TEXT("%s at %.2f s"), bLastSignatureCut ? TEXT("cut") : (bLastSignatureStoppedEarly ? TEXT("stopped before the cap") : TEXT("to be cut")), LastSignatureCutSeconds);
	}
	return FString::Printf(TEXT("%s | last %s %.2f s by %s: %s"), *Cap, *LastSignatureName, LastSignatureSeconds, *LastSignatureCaster, *Outcome);
}

void UCombatCameraDirector::StopSequence(bool bDeferDestroy)
{
	if (UWorld *World = GetWorld())
	{
		bLastSignatureStoppedEarly = bLastSignatureStoppedEarly || World->GetTimerManager().IsTimerActive(SignatureCapTimer);
		World->GetTimerManager().ClearTimer(SignatureCapTimer);
	}
	SignatureCapTimer.Invalidate();
	if (SequencePlayer)
	{
		SequencePlayer->OnFinished.RemoveAll(this);
		if (!bDeferDestroy)
		{
			SequencePlayer->Stop();
		}
	}
	if (IsValid(SequenceActor))
	{
		UWorld *World = GetWorld();
		if (bDeferDestroy && World)
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(SequenceActor.Get(), [Actor = SequenceActor.Get()]()
			{
				Actor->Destroy();
			}));
		}
		else
		{
			SequenceActor->Destroy();
		}
	}
	SequencePlayer = nullptr;
	SequenceActor = nullptr;
	PlayingSequence = nullptr;
	SequenceCaster.Reset();
}

FCombatCameraFrame UCombatCameraDirector::BuildFrame(AActor *Focus) const
{
	return BuildFrame(Focus, Focus->GetActorLocation());
}

FCombatCameraFrame UCombatCameraDirector::BuildFrame(AActor *Focus, const FVector &FocusAt) const
{
	auto Centre = [Focus, &FocusAt](const TArray<TObjectPtr<AActor>> &Team, FVector Fallback)
	{
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0;
		for (const AActor *Actor : Team)
		{
			if (IsValid(Actor))
			{
				Sum += Actor == Focus ? FocusAt : Actor->GetActorLocation();
				++Count;
			}
		}
		return Count > 0 ? Sum / Count : Fallback;
	};

	FCombatCameraFrame Frame;
	Frame.Focus = FocusAt;
	Frame.FocusHalfHeight = GetBodyFit(*Focus).HalfHeight;  // S-117
	const FVector ViewerSide = Centre(LocalCombatants, Frame.Focus);
	const FVector OtherSide = Centre(OpposingCombatants, Frame.Focus + FVector::ForwardVector);
	Frame.TowardEnemies = (OtherSide - ViewerSide).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	Frame.EnemyCentre = OtherSide;
	Frame.ArenaCentre = (ViewerSide + OtherSide) * 0.5f;
	// S-18: a fallen or hidden body never pulls the camera out.
	for (const AActor *Enemy : OpposingCombatants)
	{
		if (IsStandingForFraming(Enemy))
		{
			Frame.Enemies.Add(Enemy->GetActorLocation());
		}
	}
	for (const AActor *Mate : LocalCombatants)
	{
		if (IsStandingForFraming(Mate) && Mate != Focus)
		{
			Frame.PartyMates.Add(Mate->GetActorLocation());
		}
	}
	return Frame;
}

bool UCombatCameraDirector::IsStandingForFraming(const AActor *Actor)
{
	const UCharacterDataComponent *Data = IsValid(Actor) ? Actor->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	return IsValid(Actor) && !Actor->IsHidden() && (!Data || Data->bIsAlive);
}

bool UCombatCameraDirector::IsViewersCharacter(const AActor *Actor) const
{
	// TODO: co-op/PvP (D-065): the viewer's own characters, not the whole local side.
	return LocalCombatants.Contains(Actor);
}

APlayerController *UCombatCameraDirector::GetViewer() const
{
	// TODO: co-op/PvP (D-065).
	UWorld *World = GetWorld();
	if (APlayerController *TestViewer = ViewerForTests.Get())
	{
		return TestViewer;
	}
	return World && GEngine ? GEngine->GetFirstLocalPlayerController(World) : nullptr;
}

bool UCombatCameraDirector::PlayArmBeat(AActor *Caster, const FAction &Action)
{
	const USkillDataBase *Skill = GetActionSkill(Action);
	const bool bEnemy = OpposingCombatants.Contains(Caster);
	const bool bCinematics = FCombatCameraRules::ShouldPlayCinematic(SkillCinematics, bCameraMovementOff, bEnemy, bEnemySkillCinematics);
	UCombatCameraComponent *Camera = IsValid(Caster) ? Caster->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	UWorld *World = GetWorld();
	if (!Skill || !Camera || !World ||
		!FCombatCameraRules::PlaysArmBeat(Skill->ActivationDelay, Action.bIsDeferredFire, bEnemy, bCinematics))
	{
		return false;
	}
	TArray<FVector> Party;
	for (const AActor *Member : LocalCombatants)
	{
		if (IsValid(Member))
		{
			Party.Add(Member->GetActorLocation());
		}
	}
	// S-107c: frame the whole caster; S-107d: with the viewer's real vertical view angle
	const FBodyFit Fit = GetBodyFit(*Caster);
	bool bFromProjection = false;
	const float VerticalHalfTan = GetShotVerticalHalfTan(GetViewer(), Camera, FCombatCameraRules::DefaultFieldOfView, bFromProjection);
	LogBodyFit(TEXT("Arm beat"), *Caster, Fit, VerticalHalfTan, bFromProjection);
	StopShotPattern();
	ShotCaster = Caster;
	if (!PlayShot(Camera, ECameraShotMoment::NamedAttack, FCombatCameraRules::ComputeArmShot(Fit.Centre, Fit.HalfHeight, Party, VerticalHalfTan)))
	{
		ShotCaster.Reset();
		return false;
	}
	CurrentMode = ECombatCameraMode::Action;
	ArmBeatEndsAt = World->GetTimeSeconds() + FCombatCameraRules::ArmBeatSeconds;
	if (!bArmBeatHidHud)
	{
		bArmBeatHidHud = true;  // S-107b: no command menu or turn order over the beat
		OnCinematicHudHidden.Broadcast(true);
	}
	World->GetTimerManager().SetTimer(ArmBeatTimer, this, &UCombatCameraDirector::EndArmBeat, FCombatCameraRules::ArmBeatSeconds, false);
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s arms %s: arm beat (%.1f s)"), *GetNameSafe(Caster), *Skill->Name, FCombatCameraRules::ArmBeatSeconds);
	return true;
}

void UCombatCameraDirector::EndArmBeat()
{
	ArmBeatEndsAt = -1.0;
	if (!bTurnStartDeferred)
	{
		ShowHudAfterArmBeat();  // S-107b: a turn start waiting on a defend hit shows it when it plays
	}
	// a turn change waiting on the beat (PlayDeferredTurnStart) or a boss cinematic moves the camera itself
	if (bInCombat && CurrentMode == ECombatCameraMode::Action && !bTurnStartDeferred && !IsBossCinematicPlaying())
	{
		ShowTurnView();
	}
}

void UCombatCameraDirector::ClearArmBeat(bool bKeepHudHidden)
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ArmBeatTimer);
	}
	ArmBeatEndsAt = -1.0;
	if (!bKeepHudHidden)
	{
		ShowHudAfterArmBeat();
	}
}

void UCombatCameraDirector::ShowHudAfterArmBeat()
{
	if (!bArmBeatHidHud)
	{
		return;
	}
	bArmBeatHidHud = false;
	if (!IsBossCinematicPlaying())
	{
		OnCinematicHudHidden.Broadcast(false);
	}
}

float UCombatCameraDirector::GetArmBeatSecondsLeft() const
{
	const UWorld *World = GetWorld();
	return World && ArmBeatEndsAt > 0.0 ? FMath::Max(0.0f, static_cast<float>(ArmBeatEndsAt - World->GetTimeSeconds())) : 0.0f;
}

bool UCombatCameraDirector::ScheduleDefenceHandOff(AActor *Executor, const FAction &Action)
{
	bHasLastWindow = false;
	LastHandOffMode = ECombatCameraMode::None;
	const USkillDataBase *Skill = GetActionSkill(Action);
	if (!Executor || IsViewersCharacter(Executor) || !Skill)
	{
		return false;
	}
	const bool bArmTurn = Skill->ActivationDelay > 0 && !Action.bIsDeferredFire;
	if (bArmTurn)
	{
		return false;
	}
	TArray<TWeakObjectPtr<AActor>> Defenders;
	for (AActor *Target : Action.Targets)
	{
		if (IsValid(Target) && IsViewersCharacter(Target))
		{
			Defenders.Add(Target);
		}
	}
	float PlayRate = Skill->BaseAnimSpeed;
	if (const UCharacterDataComponent *CasterComp = Executor->FindComponentByClass<UCharacterDataComponent>())
	{
		PlayRate *= Action.ActionType == EActionType::Spell ? CasterComp->GetEffectiveSpellSpeed() : CasterComp->GetEffectiveActionSpeed();
	}
	LastWindowTiming = FCombatCameraRules::ReadWindowTiming(Skill, PlayRate, Action.bIsDeferredFire);
	bHasLastWindow = FCombatCameraRules::ResolveWindowEnd(LastWindowTiming, LastWindowEnd);
	LastHandOffMode = FCombatCameraRules::SelectHandOffMode(!Defenders.IsEmpty(), false, bCameraMovementOff);
	if (!bHasLastWindow || LastHandOffMode != ECombatCameraMode::Defence)
	{
		return false;  // D-078
	}

	HandOffDefenders = MoveTemp(Defenders);
	HandOffAttacker = Executor;
	FVector Strike;
	FApproachBurst Burst;
	const AActor *Approached = Action.Targets.IsEmpty() ? nullptr : Action.Targets[0];  // the runner's warp target
	const bool bMelee = Action.ActionType != EActionType::Spell && Skill->ExecutionType != EAbilityExecutionType::Ranged;
	HandOffStrike.Reset();
	if (bMelee && MeasureApproach(Executor, Approached, Skill, Action.bIsDeferredFire, Strike, Burst))
	{
		HandOffStrike = Strike;
	}
	UWorld *World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (LastWindowEnd <= 0.0f)
	{
		HandleCinematicWindowEnd();
		return true;
	}
	World->GetTimerManager().SetTimer(DefenceHandOffTimer, this, &UCombatCameraDirector::HandleCinematicWindowEnd, LastWindowEnd, false);
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s targets %d of the viewer's characters: Defence view in %.2f s"),
		   *GetNameSafe(Executor), HandOffDefenders.Num(), LastWindowEnd);
	return false;
}

void UCombatCameraDirector::HandleCinematicWindowEnd()
{
	DefenceHandOffTimer.Invalidate();
	if (!bInCombat)
	{
		return;
	}
	StopSequence();
	StopShotPattern();
	ShowDefenceView();
}

FCameraShot UCombatCameraDirector::ComputeDefendShotFor(const AActor *Attacker, const TArray<const AActor *> &Defenders, const FVector &AttackerAt,
													   bool *OutOverShoulder) const
{
	TArray<FVector> DefenderPoints;
	for (const AActor *Defender : Defenders)
	{
		if (Defender)
		{
			DefenderPoints.Add(Defender->GetActorLocation());
		}
	}
	// S-119b: everyone else standing, so the over-the-shoulder shot keeps the attacker clear of them
	TArray<FVector> OtherBodies;
	for (const UCombatCameraComponent *OtherCamera : Cameras)
	{
		const AActor *Other = OtherCamera ? OtherCamera->GetOwner() : nullptr;
		const UCharacterDataComponent *OtherData = Other ? Other->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		const bool bGone = !IsValid(Other) || Other->IsHidden() || (OtherData && !OtherData->bIsAlive);
		if (!bGone && Other != Attacker && !Defenders.Contains(Other))
		{
			OtherBodies.Add(Other->GetActorLocation());
		}
	}
	return FCombatCameraRules::ComputeDefendShot(DefenderPoints, AttackerAt, OtherBodies, OutOverShoulder);
}

void UCombatCameraDirector::ClearDefenceHandOff()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DefenceHandOffTimer);
	}
	DefenceHandOffTimer.Invalidate();
	HandOffDefenders.Reset();
	HandOffAttacker.Reset();
	HandOffStrike.Reset();
}

void UCombatCameraDirector::ShowDefenceView()
{
	if (IsBossCinematicPlaying())
	{
		return;
	}
	AActor *Attacker = HandOffAttacker.Get();
	TArray<const AActor *> Defenders;
	TArray<const AActor *> Framed = {Attacker};
	UCombatCameraComponent *Camera = nullptr;
	for (const TWeakObjectPtr<AActor> &Defender : HandOffDefenders)
	{
		if (AActor *Actor = Defender.Get())
		{
			Defenders.Add(Actor);
			Framed.Add(Actor);
			Camera = Camera ? Camera : Actor->FindComponentByClass<UCombatCameraComponent>();
		}
	}
	APlayerController *Viewer = GetViewer();
	if (!Viewer || !Camera || !Attacker)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[CombatCamera] Defence view skipped: viewer %s, defender camera %s, attacker %s"),
			   Viewer ? TEXT("ok") : TEXT("none"), Camera ? TEXT("ok") : TEXT("none"), *GetNameSafe(Attacker));
		return;
	}
	CurrentMode = ECombatCameraMode::Defence;
	// Q-604d; S-116: a warp-approach melee hit is framed where it lands (the attacker may not have left home yet)
	const FVector AttackerAt = HandOffStrike.Get(Attacker->GetActorLocation());
	// S-119c: the same checked view as the plan (StartShotPattern); recomputed here without the other fighters, it settled on an
	// unchecked angle (the hero 37%, not 30%) with the Ember behind the Breaker and Warden
	bool bOverShoulder = false;
	const FTransform View = ComputeDefendShotFor(Attacker, Defenders, AttackerAt, &bOverShoulder).End;
	SetDefendAttacker(Attacker);
	if (ACameraActor *CameraActor = Camera->ShowView(CurrentMode, View))
	{
		CameraActor->GetCameraComponent()->SetFieldOfView(FCombatCameraRules::DefaultFieldOfView);
		Viewer->SetViewTargetWithBlend(CameraActor, CombatCameraTiming::DefenceBlendSeconds);
	}
	bool bFromLens = false;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Defence view (%s) %s: %d defender(s) against %s: FOV %.0f, %s"),
		   Defenders.Num() > 1 ? TEXT("wide side-on") : bOverShoulder ? TEXT("over the defender's shoulder") : TEXT("side-on two-shot"), HandOffStrike.IsSet() ? TEXT("at the strike point") : TEXT("as they stand"),
		   Defenders.Num(), *GetNameSafe(Attacker), FCombatCameraRules::DefaultFieldOfView,
		   *GetHeightShareString(View, GetShotVerticalHalfTan(Viewer, Camera, FCombatCameraRules::DefaultFieldOfView, bFromLens), Framed, Attacker, AttackerAt));
}

bool UCombatCameraDirector::IsViewerDefending() const
{
	if (CurrentMode == ECombatCameraMode::Defence || DefenceHandOffTimer.IsValid())
	{
		return true;
	}
	const UDefenseSystem *Defense = WoRFight::Get<UDefenseSystem>(this);
	if (!Defense)
	{
		return false;
	}
	for (AActor *Actor : LocalCombatants)
	{
		if (IsValid(Actor) && IsViewersCharacter(Actor) && Defense->IsDefenseWindowOpen(Actor))
		{
			return true;
		}
	}
	return false;
}

FString UCombatCameraDirector::GetCinematicWindowString() const
{
	const FString Steady = FString::Printf(TEXT(" | defending %s, %d punch(es) dropped"), IsViewerDefending() ? TEXT("yes (steady)") : TEXT("no"),
										   DefencePunchesDropped);
	if (!bHasLastWindow)
	{
		return TEXT("window: none (nothing placed and nothing to defend, or no action yet)") + Steady;
	}
	const FString Defendable = LastWindowTiming.bHasDefendable ? FString::Printf(TEXT("%.2f s"), LastWindowTiming.FirstDefendable) : TEXT("none");
	const TCHAR *Source = LastWindowTiming.bHasAuthoredWindow ? TEXT("placed") : LastWindowTiming.bHasWindUpEnd ? TEXT("wind-up end") : TEXT("read time only");
	return FString::Printf(TEXT("window ends %.2f s (%s; first defendable %s; read %.2f s) -> %s%s%s"), LastWindowEnd, Source, *Defendable,
						   FCombatCameraRules::MinDefenseReadSeconds, *UEnum::GetValueAsString(LastHandOffMode),
						   DefenceHandOffTimer.IsValid() ? TEXT(", pending") : TEXT(""), *Steady);
}

float UCombatCameraDirector::GetTurnFieldOfView(const UCombatCameraComponent *Camera, const FCombatCameraFrame &Frame, const FTransform &View) const
{
	const float Fov = FCombatCameraRules::ComputeTurnFieldOfView(Frame, View, TurnViewStyle == ETurnViewStyle::OverTheShoulder);
	TArray<const AActor *> Framed;
	for (const AActor *Actor : LocalCombatants)
	{
		Framed.Add(Actor);
	}
	for (const AActor *Actor : OpposingCombatants)
	{
		Framed.Add(Actor);
	}
	bool bFromLens = false;
	const FString Line = FString::Printf(TEXT("Turn view FOV %.0f: %s"), Fov,
										 *GetHeightShareString(View, GetShotVerticalHalfTan(GetViewer(), Camera, Fov, bFromLens), Framed));
	if (Line != LastTurnViewLog)  // menu steps re-show the same view
	{
		LastTurnViewLog = Line;
		UE_LOG(LogWoRCombat, Log, TEXT("[CameraDirector] %s"), *Line);
	}
	return Fov;
}

FTransform UCombatCameraDirector::GetTurnViewWithHeight(const FCombatCameraFrame &Frame) const
{
	return FBossFramingRules::ApplyHeight(FCombatCameraRules::ComputeTurnView(TurnViewStyle, Frame, MenuDepth), GetFightCameraHeight(),
										  TurnViewStyle, Frame);
}

FString UCombatCameraDirector::GetTurnLayoutString() const
{
	AActor *Actor = ViewedActor.Get();
	if (!bInCombat || !Actor)
	{
		return TEXT("layout: no turn view");
	}
	const FCombatCameraFrame Frame = BuildFrame(Actor);
	const FTransform View = GetTurnViewWithHeight(Frame);
	auto Describe = [&View](const FVector &Point)
	{
		FVector2D Screen;
		return CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Point, Screen)
				   ? CameraFraming::GetThirdsCell(Screen)
				   : FString(TEXT("behind the camera"));
	};
	return FString::Printf(TEXT("layout %s, menu depth %d (%d menu moves): %s %s, enemy centre %s"), *UEnum::GetValueAsString(TurnViewStyle),
						   MenuDepth, MenuStepCount, *Actor->GetName(), *Describe(Frame.Focus), *Describe(Frame.EnemyCentre));
}

namespace
{
	bool MeasureApproach(const AActor *Caster, const AActor *Target, const USkillDataBase *Skill, bool bRitualFire, FVector &OutStrike,
						 FApproachBurst &OutBurst)
	{
		if (!Caster || !Target || !Skill || !Skill->SkillMontage || (Skill->RitualCastMontage && !bRitualFire))
		{
			return false;
		}
		OutStrike = ApproachWarp::GetStrikePosition(Caster->GetActorLocation(), Target->GetActorLocation(),
													Skill->ExecutionRange + ApproachWarp::GetSizeReach(Target));  // S-74, as ActionExecutor
		// TODO: B-424: the action's play rate (Action Speed); the camera reads the montage at 1.0.
		const UAnimMontage *Dash = Skill->ApproachMontage ? Skill->ApproachMontage : Skill->SkillMontage;  // S-115
		OutBurst = ApproachWarp::Measure(Dash, static_cast<float>(FVector::Dist2D(Caster->GetActorLocation(), OutStrike)), 1.0f,
										 ApproachWarp::GetApproachBurstSeconds());
		return OutBurst.bHasWindow;
	}

	FCameraShot TimeRushToApproach(const FCameraShot &Rush, const FCameraShotContext &Context, const FSkillCameraTuning &Tuning,
								   const AActor *Caster, const FVector &Strike, const FApproachBurst &Burst)
	{
		FCameraShotContext AtStrike = Context;
		AtStrike.Caster = Strike;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Rush timed to %s's approach: %s"), *Caster->GetName(), *Burst.ToString());
		return FCombatCameraRules::FollowApproachBurst(Rush, FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, AtStrike, Tuning),
													  Burst.WindowStart, Burst.WindowEnd, Burst.bUseCameraCut);
	}
}

bool UCombatCameraDirector::StartShotPattern(AActor *Caster, const FAction &Action, const USkillDataBase *Skill)
{
	StopSequence();
	StopShotPattern();
	UCombatCameraComponent *Camera = Caster ? Caster->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	if (!Camera || !Skill)
	{
		return false;
	}
	ShotCaster = Caster;
	for (AActor *Target : Action.Targets)
	{
		if (IsValid(Target))
		{
			ShotTargets.Add(Target);
		}
	}
	ShotCamera = Camera;
	ShotTuning = Skill->CameraTuning;
	bShotRanged = Action.ActionType == EActionType::Spell || Skill->ExecutionType == EAbilityExecutionType::Ranged;
	ShotStartFrame = GFrameCounter;
	const bool bEnemy = OpposingCombatants.Contains(Caster);
	const ECameraShotMoment Opening = FCombatCameraRules::OpeningMomentFor(ShotTuning, bEnemy);
	const AActor *FirstTarget = ShotTargets.IsEmpty() ? nullptr : ShotTargets[0].Get();
	FVector Strike;
	FApproachBurst Burst;
	const bool bDashes = Opening == ECameraShotMoment::WindUp && MeasureApproach(Caster, FirstTarget, Skill, Action.bIsDeferredFire, Strike, Burst);
	const ESkillCameraStyle SkillStyle = FCombatCameraRules::GetCameraStyle(Skill, bEnemy);
	ShotStyle = FCombatCameraRules::GetStyleForDash(SkillStyle, bDashes);
	if (ShotStyle != SkillStyle)
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's %s dashes in%s: plays as Melee Rush"), *GetNameSafe(Caster), *GetNameSafe(Skill),
			   Action.bIsDeferredFire ? TEXT(" on its ritual's fire turn") : TEXT(""));
	}
	const FCameraShotContext Context = BuildShotContext(false);
	FCameraShot OpeningShot = FCombatCameraRules::ComputeStyledShot(ShotStyle, Opening, Context, ShotTuning)
								  .Get(FCombatCameraRules::ComputeShot(Opening, Context, ShotTuning));
	// Q-604b, Q-604d
	TArray<FVector> Defenders;
	bool bOnlyPartyTargets = FirstTarget != nullptr;
	for (const TWeakObjectPtr<AActor> &Target : ShotTargets)
	{
		const AActor *Actor = Target.Get();
		bOnlyPartyTargets &= Actor && !OpposingCombatants.Contains(Actor);
		if (Actor)
		{
			Defenders.Add(Actor->GetActorLocation());
		}
	}
	if (UCombatCameraComponent *DefenderCamera = FCombatCameraRules::UsesDefendCamera(bEnemy, Opening, bOnlyPartyTargets)
													 ? FirstTarget->FindComponentByClass<UCombatCameraComponent>()
													 : nullptr)
	{
		// S-113: a melee dash is framed where its hit lands (the attacker runs into frame); ranged from where it stands
		const FVector AttackerAt = bDashes ? Strike : Caster->GetActorLocation();
		TArray<const AActor *> TargetActors;
		for (const TWeakObjectPtr<AActor> &Target : ShotTargets)
		{
			if (const AActor *Actor = Target.Get())
			{
				TargetActors.Add(Actor);
			}
		}
		bool bOverShoulder = false;
		const FCameraShot DefendShot = ComputeDefendShotFor(Caster, TargetActors, AttackerAt, &bOverShoulder);
		bool bFromLens = false;
		TArray<const AActor *> Framed = {Caster};
		for (const TWeakObjectPtr<AActor> &Target : ShotTargets)
		{
			Framed.Add(Target.Get());
		}
		UE_LOG(LogWoRCombat, Log, TEXT("[CameraDirector] Defend two-shot %s: FOV %.0f, %s"), bDashes ? TEXT("at the strike point") : TEXT("as they stand"),
			   DefendShot.FieldOfView,
			   *GetHeightShareString(DefendShot.End, GetShotVerticalHalfTan(GetViewer(), DefenderCamera, DefendShot.FieldOfView, bFromLens), Framed, Caster, AttackerAt));
		if (!PlayShot(DefenderCamera, Opening, DefendShot))
		{
			StopShotPattern();
			return false;
		}
		bArrivedOnSide = true;
		bShotCastShown = true;
		SetDefendAttacker(Caster);
		CurrentMode = ECombatCameraMode::Action;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Defend camera: %s's %s at %s (%d party target(s)), %s"), *GetNameSafe(Caster), *GetNameSafe(Skill),
			   *GetNameSafe(FirstTarget), Defenders.Num(), Defenders.Num() > 1 ? TEXT("wide") : bOverShoulder ? TEXT("over the defender's shoulder") : TEXT("side-on two-shot"));
		return true;
	}
	const bool bRush = Opening == ECameraShotMoment::WindUp && OpeningShot.MotionBlur > 0.0f;
	if (bRush && bDashes)
	{
		if (FCombatCameraRules::ComputeArrivalShot(ShotStyle, bEnemy, Context, ShotTuning).IsSet())
		{
			if (UWorld *World = GetWorld())
			{
				World->GetTimerManager().SetTimer(ArrivalCutTimer, this, &UCombatCameraDirector::CutOnArrival, FMath::Max(Burst.WindowEnd, KINDA_SMALL_NUMBER), false);
			}
		}
		else
		{
			OpeningShot = TimeRushToApproach(OpeningShot, Context, ShotTuning, Caster, Strike, Burst);
		}
	}
	if (!PlayShot(Camera, Opening, OpeningShot))
	{
		StopShotPattern();
		return false;
	}
	const bool bAllyTarget = ShotTargets.ContainsByPredicate([this, Caster](const TWeakObjectPtr<AActor> &Target)
															 { return Target.Get() && Target.Get() != Caster && !OpposingCombatants.Contains(Target.Get()); });
	if (ShotStyle == ESkillCameraStyle::Support && bAllyTarget)
	{
		if (UWorld *World = GetWorld())
		{
			World->GetTimerManager().SetTimer(SupportWideTimer, this, &UCombatCameraDirector::CutToSupportWide, FCombatCameraRules::SupportCasterSeconds, false);
		}
	}
	CurrentMode = ECombatCameraMode::Action;
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Shot pattern for %s's %s (%d target(s))"), *GetNameSafe(Caster), *GetNameSafe(Skill), ShotTargets.Num());
	return true;
}

void UCombatCameraDirector::HandleProjectileLaunched(AActor *Caster, AActor *Projectile)
{
	if (!IsShotPlaying() || Caster != ShotCaster.Get() || bShotImpactShown || bShotCastShown)
	{
		return;
	}
	bShotCastShown = true;
	const TOptional<FCameraShot> CastShot = FCombatCameraRules::ComputeStyledShot(ShotStyle, ECameraShotMoment::Cast, BuildShotContext(false), ShotTuning);
	if (!CastShot.IsSet())
	{
		return;
	}
	const bool bFollows = ShotTuning.bFollowProjectile && FCombatCameraRules::PlaysStandardShots(ShotStyle);
	ShotProjectile = bFollows ? Projectile : nullptr;
	PlayShot(ShotCamera.Get(), ECameraShotMoment::Cast, CastShot.GetValue());
}

namespace
{
	TAutoConsoleVariable<int32> CVarCheckFraming(TEXT("wor.Camera.CheckFraming"), 0,
												 TEXT("B-372: 1 logs each code-built shot's framing (points on screen, clear sight, camera clear)."));

	void SetShotMotionBlur(ACameraActor *CameraActor, float Amount)
	{
		if (!CameraActor || !CameraActor->GetCameraComponent())
		{
			return;
		}
		FPostProcessSettings &PostProcess = CameraActor->GetCameraComponent()->PostProcessSettings;
		PostProcess.bOverride_MotionBlurAmount = Amount > 0.0f;
		if (Amount > 0.0f)
		{
			PostProcess.MotionBlurAmount = Amount;
		}
	}
}

bool UCombatCameraDirector::PlayShot(UCombatCameraComponent *Camera, ECameraShotMoment Moment, const FCameraShot &Shot)
{
	if (CVarCheckFraming.GetValueOnGameThread() != 0)
	{
		TArray<const AActor *> Ignored;
		if (const AActor *Caster = ShotCaster.Get())
		{
			Ignored.Add(Caster);
		}
		for (const TWeakObjectPtr<AActor> &Target : ShotTargets)
		{
			if (const AActor *Actor = Target.Get())
			{
				Ignored.Add(Actor);
			}
		}
		const CameraFraming::FFramingReport Report = CameraFraming::CheckShot(GetWorld(), Moment, Shot, BuildShotContext(false), Ignored);
		UE_LOG(LogWoR, Display, TEXT("[CameraFraming] %s: %s"), *UEnum::GetValueAsString(Moment), *Report.ToString());
	}
	APlayerController *Viewer = GetViewer();
	if (!Viewer || !Camera)
	{
		return false;
	}
	UWorld *World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(ShotTimer);
	}
	if (ShotCamera.IsValid() && ShotCamera.Get() != Camera)
	{
		SetShotMotionBlur(ShotCamera->GetCameraActor(), 0.0f);
	}
	ShotCamera = Camera;
	ShotMoment = Moment;
	// Q-402
	const bool bDefending = IsViewerDefending();
	if (bDefending && (Shot.ShakeScale > 0.0f || Shot.MotionBlur > 0.0f || Shot.FovPunch > 0.0f ||
					   !FMath::IsNearlyEqual(Shot.FieldOfView, FCombatCameraRules::DefaultFieldOfView)))
	{
		++DefencePunchesDropped;
		UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] %s shot held steady: the viewer is defending"), *UEnum::GetValueAsString(Moment));
	}
	ActiveShot = FCombatCameraRules::SteadyForDefence(Shot, bDefending);
	ShotElapsed = 0.0f;
	ACameraActor *Existing = Camera->GetCameraActor();
	const bool bAlreadyViewed = Existing && Viewer->GetViewTarget() == Existing;
	if (bAlreadyViewed && ActiveShot.MotionBlur <= 0.0f && !ActiveShot.bCut)
	{
		ActiveShot.Start = Existing->GetActorTransform();
		ActiveShot.StartFieldOfView = Existing->GetCameraComponent()->FieldOfView;  // S-113: from the turn view's narrower lens, eased
	}
	else if (ActiveShot.bCut && Viewer->PlayerCameraManager)
	{
		ActiveShot.StartFieldOfView = Viewer->PlayerCameraManager->GetFOVAngle();  // S-116: the camera cuts, the lens eases from what was on screen
	}
	const bool bEasesLens = ActiveShot.bCut && ActiveShot.StartFieldOfView > 0.0f && !FMath::IsNearlyEqual(ActiveShot.StartFieldOfView, ActiveShot.FieldOfView);
	ACameraActor *CameraActor = Camera->ShowView(ECombatCameraMode::Action, ActiveShot.Start);
	if (!CameraActor)
	{
		return false;
	}
	CameraActor->GetCameraComponent()->SetFieldOfView(FCombatCameraRules::GetPunchedFieldOfView(ActiveShot, 0.0f));
	SetShotMotionBlur(CameraActor, ActiveShot.MotionBlur);
	const bool bMoves = !ActiveShot.Start.Equals(ActiveShot.End) || ShotProjectile.IsValid();
	if (!bAlreadyViewed)
	{
		const float ViewBlend = ActiveShot.bCut ? 0.0f : bMoves ? CombatCameraTiming::ShotCutSeconds : ActiveShot.BlendSeconds;
		Viewer->SetViewTargetWithBlend(CameraActor, ViewBlend);
	}
	// D-190
	const USaveSubsystem *ShakeSave = FindSaveSubsystem(this);
	const float ShakeScale = ActiveShot.ShakeScale * FCombatCameraRules::GetScreenShakeScale(ShakeSave ? ShakeSave->GetScreenShakeLevel() : EScreenShakeLevel::Full);
	if (ImpactShake && ShakeScale > 0.0f && Viewer->PlayerCameraManager)
	{
		Viewer->PlayerCameraManager->StartCameraShake(ImpactShake, ShakeScale);
	}
	if ((bMoves || ActiveShot.FovPunchSeconds > 0.0f || bEasesLens) && World)
	{
		World->GetTimerManager().SetTimer(ShotTimer, this, &UCombatCameraDirector::StepShot, CombatCameraTiming::ShotStepSeconds, true);
	}
	return true;
}

void UCombatCameraDirector::StepShot()
{
	UCombatCameraComponent *Camera = ShotCamera.Get();
	ACameraActor *CameraActor = Camera ? Camera->GetCameraActor() : nullptr;
	UWorld *World = GetWorld();
	if (!CameraActor || !World)
	{
		StopShotPattern();
		return;
	}
	ShotElapsed += CombatCameraTiming::ShotStepSeconds;
	const bool bFollowing = ShotMoment == ECameraShotMoment::Cast && ShotProjectile.IsValid();
	if (bFollowing)
	{
		ActiveShot.End = FCombatCameraRules::ComputeShot(ECameraShotMoment::Cast, BuildShotContext(false), ShotTuning).End;
	}
	CameraActor->GetCameraComponent()->SetFieldOfView(FCombatCameraRules::GetPunchedFieldOfView(ActiveShot, ShotElapsed));
	const bool bPunching = ShotElapsed < ActiveShot.FovPunchSeconds || (ActiveShot.bCut && ShotElapsed < FCombatCameraRules::CutLensEaseSeconds);
	const float Moving = ShotElapsed - ActiveShot.DelaySeconds;
	if (Moving < 0.0f)
	{
		return;
	}
	const float Alpha = ActiveShot.BlendSeconds > 0.0f ? Moving / FMath::Max(ActiveShot.BlendSeconds, CombatCameraTiming::ShotStepSeconds) : 1.0f;
	CameraActor->SetActorTransform(FCombatCameraRules::BlendShot(ActiveShot, Alpha));
	if (Alpha >= 1.0f && !bFollowing && !bPunching)
	{
		World->GetTimerManager().ClearTimer(ShotTimer);
		SetShotMotionBlur(CameraActor, 0.0f);
		AActor *Returning = ViewedActor.Get();
		if (bSameTurnReturnPending && bInCombat && Returning && !PlayingSequence && !DefenceHandOffTimer.IsValid() &&
			!IsBossCinematicPlaying() && CurrentMode != ECombatCameraMode::KillShot)
		{
			bSameTurnReturnPending = false;
			ReturnToTurnView(Returning);
		}
		bSameTurnReturnPending = false;
	}
}

void UCombatCameraDirector::HandleReturnStarted(AActor *Actor, FVector Home)
{
	const bool bIsShotCaster = Actor && Actor == ShotCaster.Get();
	if (!bInCombat || PlayingSequence || DefenceHandOffTimer.IsValid() || CurrentMode == ECombatCameraMode::KillShot || ShotProjectile.IsValid() ||
		!FCombatCameraRules::FollowsLeapHome(IsShotPlaying(), bIsShotCaster, OpposingCombatants.Contains(Actor)))
	{
		return;
	}
	if (bCameraMovementOff)
	{
		ShowTurnView();
		return;
	}
	StopShotPattern();
	bTargetViewShowing = false;
	bIntelViewShowing = false;
	CutToWide(Actor->FindComponentByClass<UCombatCameraComponent>(), BuildFrame(Actor, Home));
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s leaps home: cut to the hand-over wide"), *GetNameSafe(Actor));
}

void UCombatCameraDirector::CutToWide(UCombatCameraComponent *Camera, const FCombatCameraFrame &Frame)
{
	APlayerController *Viewer = GetViewer();
	UWorld *World = GetWorld();
	if (!Camera || !Viewer || !World)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(ShotTimer);
	if (ACameraActor *CameraActor = Camera->ShowView(ECombatCameraMode::NotYourTurn, FCombatCameraRules::ComputeWideView(Frame)))
	{
		CameraActor->GetCameraComponent()->SetFieldOfView(FCombatCameraRules::DefaultFieldOfView);
		Viewer->SetViewTargetWithBlend(CameraActor, 0.0f);
	}
	CurrentMode = ECombatCameraMode::NotYourTurn;
	WideShownAt = World->GetTimeSeconds();
}

float UCombatCameraDirector::GetSecondsOnWide() const
{
	const UWorld *World = GetWorld();
	return WideShownAt >= 0.0 && World ? static_cast<float>(World->GetTimeSeconds() - WideShownAt) : -1.0f;
}

void UCombatCameraDirector::SetDefendAttacker(AActor *Attacker)
{
	if (DefendAttacker.Get() != Attacker)
	{
		DefendAttacker = Attacker;
		DefendHitTime = -1.0;
	}
}

void UCombatCameraDirector::MarkDefendHit(AActor *Attacker)
{
	UWorld *World = GetWorld();
	if (!World || !Attacker || Attacker != DefendAttacker.Get() || DefendHitTime >= 0.0)
	{
		return;
	}
	DefendHitTime = World->GetTimeSeconds();
	if (bTurnStartDeferred)
	{
		World->GetTimerManager().SetTimer(DeferredTurnTimer, this, &UCombatCameraDirector::PlayDeferredTurnStart, FCombatCameraRules::DefendHitHoldSeconds, false);
	}
}

void UCombatCameraDirector::HandleDefenseResolved(AActor *Defender, AActor *Attacker, EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex,
												  float AttackEnergyCost)
{
	MarkDefendHit(Attacker);
}

void UCombatCameraDirector::PlayDeferredTurnStart()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DeferredTurnTimer);
	}
	AActor *Actor = DeferredTurnActor.Get();
	const int32 TurnNumber = DeferredTurnNumber;
	bTurnStartDeferred = false;
	DeferredTurnActor.Reset();
	ClearDefendWait();
	if (bInCombat && Actor)
	{
		if (WoRHitchLog::IsOn())
		{
			WoRHitchLog::Note(FString::Printf(TEXT("camera: deferred turn shot for %s"), *Actor->GetName()));  // S-90
		}
		HandleActorTurnStarted(Actor, TurnNumber);
	}
	if (!IsArmBeatPlaying() && !bTurnStartDeferred)
	{
		ShowHudAfterArmBeat();  // S-107b: the hold that finished the arm beat is over (a defend wait inside the beat keeps it hidden)
	}
	if (!bTurnStartDeferred)
	{
		OnTurnStartHoldEnded.Broadcast();  // S-122b
	}
}

void UCombatCameraDirector::DeferTurnStart(AActor *Actor, int32 TurnNumber, float Seconds)
{
	UWorld *World = GetWorld();
	if (!World)
	{
		return;
	}
	bTurnStartDeferred = true;
	DeferredTurnActor = Actor;
	DeferredTurnNumber = TurnNumber;
	// S-122b: the HUD stays up (turn order, HP bars); the orchestrator holds the menu request and AI pick until OnTurnStartHoldEnded
	World->GetTimerManager().SetTimer(DeferredTurnTimer, this, &UCombatCameraDirector::PlayDeferredTurnStart, Seconds, false);
}

float UCombatCameraDirector::GetHomeMoveSecondsLeft(const AActor *Actor) const
{
	if (HomeMoveSecondsForTests.IsSet())
	{
		return HomeMoveSecondsForTests.GetValue();
	}
	const UActionExecutor *Executor = BoundExecutor.Get();
	float Left = Executor ? Executor->GetHomeDashSecondsLeft(Actor) : 0.0f;
	const ACharacter *Fighter = Cast<ACharacter>(Actor);
	if (const UCombatAnimInstance *Anim = Fighter && Fighter->GetMesh() ? Cast<UCombatAnimInstance>(Fighter->GetMesh()->GetAnimInstance()) : nullptr)
	{
		Left = FMath::Max(Left, Anim->GetActionMontageSecondsLeft());
	}
	return FMath::Min(Left, FCombatCameraRules::DefendHitWaitLimitSeconds);
}

float UCombatCameraDirector::GetHitReactionSecondsLeft() const
{
	if (HitReactionSecondsForTests.IsSet())
	{
		return HitReactionSecondsForTests.GetValue();
	}
	float Longest = 0.0f;
	for (const UCombatCameraComponent *Camera : Cameras)
	{
		const ACharacter *Fighter = Camera ? Cast<ACharacter>(Camera->GetOwner()) : nullptr;
		const UCombatAnimInstance *Anim = Fighter && Fighter->GetMesh() ? Cast<UCombatAnimInstance>(Fighter->GetMesh()->GetAnimInstance()) : nullptr;
		if (Anim)
		{
			Longest = FMath::Max(Longest, Anim->GetHitReactionSecondsLeft());
		}
	}
	return FMath::Min(Longest, FCombatCameraRules::DefendHitWaitLimitSeconds);  // the longest a turn waits on a hit
}

void UCombatCameraDirector::ClearDefendWait()
{
	DefendAttacker.Reset();
	DefendHitTime = -1.0;
}

void UCombatCameraDirector::CutOnArrival()
{
	UCombatCameraComponent *Camera = ShotCamera.Get();
	if (!IsShotPlaying() || bShotImpactShown || !Camera)
	{
		return;
	}
	const bool bEnemy = OpposingCombatants.Contains(ShotCaster.Get());
	const TOptional<FCameraShot> Arrival = FCombatCameraRules::ComputeArrivalShot(ShotStyle, bEnemy, BuildShotContext(false), ShotTuning);
	if (Arrival.IsSet() && PlayShot(Camera, ECameraShotMoment::Impact, Arrival.GetValue()))
	{
		bArrivedOnSide = true;
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s arrived: cut to the side view"), *GetNameSafe(ShotCaster.Get()));
	}
}

void UCombatCameraDirector::CutToSupportWide()
{
	if (IsShotPlaying() && ShotCamera.IsValid() &&
		PlayShot(ShotCamera.Get(), ECameraShotMoment::Spread, FCombatCameraRules::ComputeSupportPartyShot(BuildShotContext(false), ShotTuning)))
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's support: cut to the allies"), *GetNameSafe(ShotCaster.Get()));
	}
}

void UCombatCameraDirector::StopShotPattern()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ShotTimer);
	}
	if (UCombatCameraComponent *Camera = ShotCamera.Get())
	{
		SetShotMotionBlur(Camera->GetCameraActor(), 0.0f);
	}
	ShotCaster.Reset();
	ShotTargets.Reset();
	ShotProjectile.Reset();
	ShotCamera.Reset();
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ArrivalCutTimer);
		World->GetTimerManager().ClearTimer(SupportWideTimer);
	}
	bArrivedOnSide = false;
	ShotHitIndex = 0;
	LastShotHitFrame = 0;
	bShotImpactShown = false;
	bShotCastShown = false;
	ShotElapsed = 0.0f;
	bSameTurnReturnPending = false;
}

FCameraShotContext UCombatCameraDirector::BuildShotContext(bool bCritical) const
{
	FCameraShotContext Context;
	if (const AActor *Caster = ShotCaster.Get())
	{
		Context.Caster = Caster->GetActorLocation();
	}
	for (const TWeakObjectPtr<AActor> &Target : ShotTargets)
	{
		if (const AActor *Actor = Target.Get())
		{
			Context.Targets.Add(Actor->GetActorLocation());
		}
	}
	if (const AActor *Projectile = ShotProjectile.Get())
	{
		Context.Projectile = Projectile->GetActorLocation();
	}
	Context.bRanged = bShotRanged;
	Context.bCritical = bCritical;
	Context.bAllowRush = !bCameraMovementOff;
	if (AActor *Caster = ShotCaster.Get(); Caster && LocalCombatants.Contains(Caster))
	{
		Context.EnemyCentre = BuildFrame(Caster).EnemyCentre;
	}
	return Context;
}

FString UCombatCameraDirector::GetShotString() const
{
	if (!IsShotPlaying())
	{
		return TEXT("shot: none");
	}
	const UCombatCameraComponent *Camera = ShotCamera.Get();
	const UWorld *World = GetWorld();
	const bool bArrivalPending = World && World->GetTimerManager().IsTimerActive(ArrivalCutTimer);
	return FString::Printf(TEXT("shot: %s %s for %s on %s's camera (fov %.0f, shake %.2f, blur %.2f over %.2f s%s%s; hit %d, %d re-cuts this fight%s)"),
						   *UEnum::GetValueAsString(ShotStyle), *UEnum::GetValueAsString(ShotMoment), *GetNameSafe(ShotCaster.Get()),
						   Camera ? *GetNameSafe(Camera->GetOwner()) : TEXT("no"), ActiveShot.FieldOfView, ActiveShot.ShakeScale, ActiveShot.MotionBlur,
						   ActiveShot.BlendSeconds, ShotProjectile.IsValid() ? TEXT(", following the projectile") : TEXT(""),
						   bArrivalPending ? TEXT(", arrival cut pending") : bArrivedOnSide ? TEXT(", on the side view since the arrival") : TEXT(""),
						   ShotHitIndex + 1, ComboRecutCount,
						   World && World->GetTimerManager().IsTimerActive(SupportWideTimer) ? TEXT(", support cut to the allies pending") : TEXT(""));
}

EEnemyCameraHeight UCombatCameraDirector::GetFightCameraHeight() const
{
	const ACombatOrchestrator *Orchestrator = Cast<ACombatOrchestrator>(GetOwner());
	TArray<EEnemyCameraHeight> Heights;
	for (const AActor *Enemy : OpposingCombatants)
	{
		if (!IsValid(Enemy))
		{
			continue;
		}
		const UCharacterDataComponent *Data = Enemy->FindComponentByClass<UCharacterDataComponent>();
		if (Data && !Data->bIsAlive)
		{
			continue;
		}
		const EEnemyCameraHeight Authored = Data && Data->CharacterData ? Data->CharacterData->EnemyCameraHeight : EEnemyCameraHeight::ByRank;
		const EEncounterRank Rank = Orchestrator ? Orchestrator->GetEnemyRank(Enemy) : EEncounterRank::Normal;
		Heights.Add(FBossFramingRules::ResolveHeight(Authored, Rank));
	}
	return FBossFramingRules::FightHeight(Heights);
}

float UCombatCameraDirector::PlayKillShot(AActor *Victim, EEncounterRank Rank)
{
	EndBossCinematic(false);
	if (!bInCombat ||!ShowKillShot(Victim, FBossFramingRules::KillShotFor(Rank), true))
	{
		return 0.0f;
	}
	const float Hold = FBossFramingRules::KillShotSeconds(LastKillShot);
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Kill shot %s on %s (rank %s): holding %.1f s before the fight ends"),
		   *UEnum::GetValueAsString(LastKillShot), *GetNameSafe(Victim), *UEnum::GetValueAsString(Rank), Hold);
	return Hold;
}

void UCombatCameraDirector::PreviewKillShot(EKillShotKind Kind)
{
	AActor *Enemy = nullptr;
	for (AActor *Opposing : OpposingCombatants)
	{
		if (IsValid(Opposing))
		{
			Enemy = Opposing;
			break;
		}
	}
	UWorld *World = GetWorld();
	if (!bInCombat || !World || !ShowKillShot(Enemy, Kind, false))
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[CombatCamera] Kill shot preview: not in a fight, or no viewer or camera."));
		return;
	}
	World->GetTimerManager().SetTimer(KillShotPreviewTimer, this, &UCombatCameraDirector::EndKillShotPreview, FBossFramingRules::KillShotSeconds(Kind), false);
}

bool UCombatCameraDirector::ShowKillShot(AActor *Victim, EKillShotKind Kind, bool bHideOnBreakApart)
{
	FlushPendingHandover();
	APlayerController *Viewer = GetViewer();
	UCombatCameraComponent *Camera = IsValid(Victim) ? Victim->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	if (!Viewer || !Camera)
	{
		return false;
	}
	ClearDefenceHandOff();
	StopSequence();
	StopShotPattern();
	const FCombatCameraFrame Frame = BuildFrame(Victim);
	// D-078
	const FTransform View = bCameraMovementOff ? FCombatCameraRules::ComputeView(ECombatCameraMode::Static, TurnViewStyle, Frame)
											   : FBossFramingRules::ComputeKillShot(Kind, Frame, Victim->GetActorLocation());
	ACameraActor *CameraActor = Camera->ShowView(ECombatCameraMode::KillShot, View);
	if (!CameraActor)
	{
		return false;
	}
	KillShotVictim = Victim;
	LastKillShot = Kind;
	bHasLastKillShot = true;
	bKillShotHidesVictim = bHideOnBreakApart;
	CurrentMode = ECombatCameraMode::KillShot;
	CameraActor->GetCameraComponent()->SetFieldOfView(FCombatCameraRules::DefaultFieldOfView);
	SetDarkened(CameraActor->GetCameraComponent(), FBossFramingRules::DarkensView(Kind));
	Viewer->SetViewTargetWithBlend(CameraActor, bCameraMovementOff ? 0.0f : FBossFramingRules::KillShotBlendSeconds);
	if (FBossFramingRules::BreaksApart(Kind))
	{
		if (UWorld *World = GetWorld())
		{
			World->GetTimerManager().SetTimer(BreakApartTimer, this, &UCombatCameraDirector::BreakApart, FBossFramingRules::BreakApartDelaySeconds, false);
		}
	}
	return true;
}

void UCombatCameraDirector::BreakApart()
{
	AActor *Victim = KillShotVictim.Get();
	if (!bInCombat || !Victim)
	{
		return;
	}
	// TODO: B-140 async loading.
	UNiagaraSystem *Effect = BreakApartEffect.IsNull() ? nullptr : BreakApartEffect.LoadSynchronous();
	if (!Effect)
	{
		UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s's kill shot: no BreakApartEffect set, so it stays as it fell"), *GetNameSafe(Victim));
		return;
	}
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(Victim, Effect, Victim->GetActorLocation(), Victim->GetActorRotation());
	if (bKillShotHidesVictim)
	{
		Victim->SetActorHiddenInGame(true);
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s breaks apart (%s)%s"), *GetNameSafe(Victim), *Effect->GetName(),
		   bKillShotHidesVictim ? TEXT("") : TEXT(", preview: not hidden"));
}

void UCombatCameraDirector::EndKillShotPreview()
{
	if (const AActor *Victim = KillShotVictim.Get())
	{
		const UCombatCameraComponent *Camera = Victim->FindComponentByClass<UCombatCameraComponent>();
		if (ACameraActor *CameraActor = Camera ? Camera->GetCameraActor() : nullptr)
		{
			SetDarkened(CameraActor->GetCameraComponent(), false);
		}
	}
	KillShotVictim.Reset();
	if (bInCombat && CurrentMode == ECombatCameraMode::KillShot)
	{
		ShowTurnView();
	}
}

void UCombatCameraDirector::SetDarkened(UCameraComponent *Camera, bool bDarkened)
{
	if (!Camera)
	{
		return;
	}
	const float Saturation = bDarkened ? FBossFramingRules::DarkenedSaturation : 1.0f;
	Camera->PostProcessSettings.bOverride_ColorSaturation = bDarkened;
	Camera->PostProcessSettings.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.0f);
	Camera->PostProcessSettings.bOverride_VignetteIntensity = bDarkened;
	Camera->PostProcessSettings.VignetteIntensity = FBossFramingRules::DarkenedVignette;
}

FString UCombatCameraDirector::GetBossFramingString() const
{
	const FString KillShot = bHasLastKillShot
								 ? FString::Printf(TEXT("kill shot %s on %s"), *UEnum::GetValueAsString(LastKillShot), *GetNameSafe(KillShotVictim.Get()))
								 : FString(TEXT("kill shot none"));
	return FString::Printf(TEXT("height %s | %s"), bInCombat ? *UEnum::GetValueAsString(GetFightCameraHeight()) : TEXT("-"), *KillShot);
}

UBossPhaseComponent *UCombatCameraDirector::FindFirstBoss() const
{
	for (AActor *Actor : OpposingCombatants)
	{
		if (UBossPhaseComponent *Phases = IsValid(Actor) ? Actor->FindComponentByClass<UBossPhaseComponent>() : nullptr)
		{
			return Phases;
		}
	}
	return nullptr;
}

bool UCombatCameraDirector::HasLocalViewer() const
{
	const APlayerController *Viewer = GetViewer();
	return Viewer && Viewer->GetLocalPlayer();
}

bool UCombatCameraDirector::PlayBossOpening(AActor *RankedEntrance)
{
	if (!bInCombat)
	{
		return false;
	}
	for (AActor *Actor : OpposingCombatants)
	{
		const UBossPhaseComponent *Phases = IsValid(Actor) ? Actor->FindComponentByClass<UBossPhaseComponent>() : nullptr;
		const UBossData *Data = Phases ? Phases->GetBossData() : nullptr;
		if (Data && (!Data->OpeningSequence.IsNull() || BossCinematicPreviewSeconds > 0.0f))
		{
			return PlayBossCinematic(EBossCinematicKind::Opening, Actor, Data->OpeningSequence, INDEX_NONE);
		}
		if (Data)
		{
			return PlayBossEntrance(Actor);
		}
	}
	return RankedEntrance && PlayBossEntrance(RankedEntrance);
}

bool UCombatCameraDirector::PlayBossEntrance(AActor *Boss)
{
	UCombatCameraComponent *Camera = IsValid(Boss) ? Boss->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	APlayerController *Viewer = GetViewer();
	if (!bInCombat || !Camera || !Viewer ||
		!FCombatCameraRules::ShouldPlayBossCinematic(/*bHasSequence=*/true, HasLocalViewer(), SkillCinematics, bCameraMovementOff))
	{
		return false;
	}
	HoldForBossCinematic(EBossCinematicKind::Opening, Boss, FCombatCameraRules::BossEntranceSeconds);
	BossCinematicName = TEXT("code entrance, no sequence");
	TArray<FVector> Party;
	for (const AActor *Member : LocalCombatants)
	{
		if (IsValid(Member))
		{
			Party.Add(Member->GetActorLocation());
		}
	}
	ShotCaster = Boss;
	const FBodyFit Fit = GetBodyFit(*Boss);  // S-107d: the arm beat's fit
	bool bFromProjection = false;
	const float VerticalHalfTan = GetShotVerticalHalfTan(Viewer, Camera, FCombatCameraRules::DefaultFieldOfView, bFromProjection);
	LogBodyFit(TEXT("Boss entrance"), *Boss, Fit, VerticalHalfTan, bFromProjection);
	PlayShot(Camera, ECameraShotMoment::NamedAttack, FCombatCameraRules::ComputeBossEntranceShot(Fit.Centre, Fit.HalfHeight, Party, VerticalHalfTan));
	if (!BossTitle)
	{
		BossTitle = CreateWidget<UBossTitleWidget>(Viewer, UBossTitleWidget::StaticClass());
	}
	if (BossTitle)
	{
		BossTitle->SetBossName(BattleHUDView::GetCombatantName(Boss));
		if (!BossTitle->IsInViewport())
		{
			BossTitle->AddToViewport(CombatCameraBindings::BossTitleZOrder);
		}
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s has no opening sequence: code entrance (%.1f s)"), *GetNameSafe(Boss),
		   FCombatCameraRules::BossEntranceSeconds);
	return true;
}

bool UCombatCameraDirector::PreviewBossCinematic(EBossCinematicKind Kind, int32 PhaseIndex)
{
	UBossPhaseComponent *Phases = FindFirstBoss();
	if (!bInCombat || !Phases || Kind == EBossCinematicKind::None)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[CombatCamera] Boss cinematic preview: no fight or no boss in it"));
		return false;
	}
	const UBossData *Data = Phases->GetBossData();
	const TSoftObjectPtr<ULevelSequence> Sequence = Kind == EBossCinematicKind::Opening
		? (Data ? Data->OpeningSequence : TSoftObjectPtr<ULevelSequence>())
		: Phases->GetPhaseCinematic(PhaseIndex);
	if (Sequence.IsNull())
	{
		const float Seconds = BossCinematicPreviewSeconds > 0.0f ? BossCinematicPreviewSeconds : CombatCameraTiming::BossCinematicPreviewDefaultSeconds;
		HoldForBossCinematic(Kind, Phases->GetOwner(), Seconds);
		BossCinematicPhase = PhaseIndex;
		return true;
	}
	return PlayBossCinematic(Kind, Phases->GetOwner(), Sequence, PhaseIndex);
}

void UCombatCameraDirector::HandleBossPhaseReached(AActor *Boss, int32 PhaseIndex)
{
	const UBossPhaseComponent *Phases = IsValid(Boss) ? Boss->FindComponentByClass<UBossPhaseComponent>() : nullptr;
	if (bInCombat && Phases)
	{
		PlayBossCinematic(EBossCinematicKind::Phase, Boss, Phases->GetPhaseCinematic(PhaseIndex), PhaseIndex);
	}
}

bool UCombatCameraDirector::PlayBossCinematic(EBossCinematicKind Kind, AActor *Boss, const TSoftObjectPtr<ULevelSequence> &Sequence, int32 PhaseIndex)
{
	if (!bInCombat || !Boss)
	{
		return false;
	}
	if (Sequence.IsNull() && BossCinematicPreviewSeconds > 0.0f)
	{
		HoldForBossCinematic(Kind, Boss, BossCinematicPreviewSeconds);
		BossCinematicPhase = PhaseIndex;
		return true;
	}
	if (!FCombatCameraRules::ShouldPlayBossCinematic(!Sequence.IsNull(), HasLocalViewer(), SkillCinematics, bCameraMovementOff))
	{
		if (!Sequence.IsNull())
		{
			UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] %s cinematic of %s skipped (no local viewer, or cinematics off)"),
				   *UEnum::GetValueAsString(Kind), *GetNameSafe(Boss));
		}
		return false;
	}
	// S-87: the fight-start preload holds the boss's opening and phase cinematics
	ULevelSequence *Loaded = WoRHitchLog::LoadNoted(Sequence, TEXT("boss cinematic"));
	FMovieSceneSequencePlaybackSettings Settings;
	ALevelSequenceActor *NewActor = nullptr;
	ULevelSequencePlayer *Player = Loaded ? ULevelSequencePlayer::CreateLevelSequencePlayer(this, Loaded, Settings, NewActor) : nullptr;
	if (!Player || !NewActor)
	{
		UE_LOG(LogWoRCombat, Warning, TEXT("[CombatCamera] Boss cinematic %s did not load or play; the fight goes on"), *Sequence.ToString());
		return false;
	}
	TArray<AActor *> Party;
	for (AActor *Member : LocalCombatants)
	{
		if (IsValid(Member))
		{
			Party.Add(Member);
		}
	}
	NewActor->SetBindingByTag(CombatCameraBindings::BossTag, {Boss});
	NewActor->SetBindingByTag(CombatCameraBindings::PartyTag, Party);

	StopBossSequence(false);
	ClearDefenceHandOff();
	StopSequence();
	StopShotPattern();
	EnterBossCinematic(Kind, Boss, FCombatCameraRules::BossCinematicMaxSeconds, PhaseIndex);
	BossSequencePlayer = Player;
	BossSequenceActor = NewActor;
	BossCinematicName = Loaded->GetName();
	Player->OnFinished.AddDynamic(this, &UCombatCameraDirector::HandleBossSequenceFinished);
	Player->Play();
	return true;
}

void UCombatCameraDirector::HoldForBossCinematic(EBossCinematicKind Kind, AActor *Boss, float Seconds)
{
	if (!bInCombat || Kind == EBossCinematicKind::None)
	{
		return;
	}
	if (WoRHitchLog::IsOn())
	{
		WoRHitchLog::Note(FString::Printf(TEXT("camera: boss cinematic %s"), *UEnum::GetValueAsString(Kind)));  // S-90
	}
	StopBossSequence(false);
	ClearDefenceHandOff();
	StopSequence();
	StopShotPattern();
	EnterBossCinematic(Kind, Boss, FMath::Min(Seconds, FCombatCameraRules::BossCinematicMaxSeconds), INDEX_NONE);
	BossCinematicName = TEXT("preview hold, no sequence");
}

void UCombatCameraDirector::EnterBossCinematic(EBossCinematicKind Kind, AActor *Boss, float CapSeconds, int32 PhaseIndex)
{
	FlushPendingHandover();
	ClearArmBeat(/*bKeepHudHidden=*/true);  // S-104: a phase cinematic takes the camera; the beat gives way
	bArmBeatHidHud = false;  // S-107b: no show here; the broadcast below (not playing before) keeps it hidden, and its end shows it
	const bool bWasPlaying = IsBossCinematicPlaying();
	BossCinematicKind = Kind;
	BossCinematicBoss = Boss;
	BossCinematicPhase = PhaseIndex;
	CurrentMode = ECombatCameraMode::Action;
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().SetTimer(BossCinematicCapTimer, this, &UCombatCameraDirector::FinishBossCinematic, CapSeconds, false);
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Boss cinematic %s of %s: HUD hidden, the fight waits (cap %.1f s)"),
		   *UEnum::GetValueAsString(Kind), *GetNameSafe(Boss), CapSeconds);
	if (!bWasPlaying)
	{
		OnCinematicHudHidden.Broadcast(true);
	}
}

void UCombatCameraDirector::HandleBossSequenceFinished()
{
	EndBossCinematic(true);
}

void UCombatCameraDirector::FinishBossCinematic()
{
	EndBossCinematic(false);
}

void UCombatCameraDirector::EndBossCinematic(bool bFromPlayer)
{
	if (!IsBossCinematicPlaying())
	{
		return;
	}
	const EBossCinematicKind Kind = BossCinematicKind;
	if (WoRHitchLog::IsOn())
	{
		WoRHitchLog::Note(FString::Printf(TEXT("camera: boss cinematic %s ends"), *UEnum::GetValueAsString(Kind)));  // S-90
	}
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BossCinematicCapTimer);
	}
	StopBossSequence(bFromPlayer);
	if (BossTitle)
	{
		BossTitle->RemoveFromParent();
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Boss cinematic %s of %s ended: HUD back"), *UEnum::GetValueAsString(Kind),
		   *GetNameSafe(BossCinematicBoss.Get()));
	BossCinematicKind = EBossCinematicKind::None;
	BossCinematicBoss.Reset();
	BossCinematicPhase = INDEX_NONE;
	BossCinematicName.Reset();
	OnCinematicHudHidden.Broadcast(false);
	if (bInCombat)
	{
		ShowTurnView();
		OnBossCinematicFinished.Broadcast(Kind);
	}
}

void UCombatCameraDirector::StopBossSequence(bool bDeferDestroy)
{
	if (BossSequencePlayer)
	{
		BossSequencePlayer->OnFinished.RemoveAll(this);
		if (!bDeferDestroy)
		{
			BossSequencePlayer->Stop();
		}
	}
	if (IsValid(BossSequenceActor))
	{
		UWorld *World = GetWorld();
		if (bDeferDestroy && World)
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(BossSequenceActor.Get(), [Actor = BossSequenceActor.Get()]()
			{
				Actor->Destroy();
			}));
		}
		else
		{
			BossSequenceActor->Destroy();
		}
	}
	BossSequencePlayer = nullptr;
	BossSequenceActor = nullptr;
}

FString UCombatCameraDirector::GetBossCinematicString() const
{
	if (!IsBossCinematicPlaying())
	{
		return TEXT("boss cinematic: none");
	}
	const FString Phase = BossCinematicPhase != INDEX_NONE ? FString::Printf(TEXT(" %d"), BossCinematicPhase) : FString();
	return FString::Printf(TEXT("boss cinematic: %s%s of %s (%s)"), *UEnum::GetValueAsString(BossCinematicKind), *Phase,
						   *GetNameSafe(BossCinematicBoss.Get()), *BossCinematicName);
}

void UCombatCameraDirector::StartTurnChange(AActor *From, AActor *To, bool bSomeoneActed, bool bBroadcast)
{
	// Q-404
	UCombatCameraComponent *Camera = To ? To->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	APlayerController *Viewer = GetViewer();
	UWorld *World = GetWorld();
	FTurnChangePlan Plan;
	if (Camera && Viewer && World)
	{
		const ECombatCameraMode NextMode = FCombatCameraRules::SelectMode(IsViewersCharacter(To), false, bCameraMovementOff);
		Plan = FCombatCameraRules::PlanTurnChange(bSomeoneActed, NextMode, TurnViewStyle, BuildFrame(To), GetSecondsOnWide());
	}
	if (!Plan.bWideBeat)
	{
		ShowTurnView();
		if (bBroadcast)
		{
			BroadcastHandover(From, To);
		}
		return;
	}

	StopShotPattern();
	PendingTurnChange = Plan;
	HandoverFrom = From;
	HandoverTo = To;
	bHandoverPending = true;
	bHandoverBroadcasts = bBroadcast;
	const double ShownAt = WideShownAt;
	CutToWide(Camera, BuildFrame(To));
	if (ShownAt >= 0.0)
	{
		WideShownAt = ShownAt;
	}
	UE_LOG(LogWoRCombat, Log, TEXT("[CombatCamera] Hand-over wide: %s -> %s, %s in %.2f s%s"), *GetNameSafe(From), *GetNameSafe(To),
		   IsViewersCharacter(To) ? TEXT("sweep") : TEXT("push-in"), Plan.BeatSeconds, bBroadcast ? TEXT("") : TEXT(" (no turn start)"));
	if (Plan.BeatSeconds > 0.0f)
	{
		World->GetTimerManager().SetTimer(WideBeatTimer, this, &UCombatCameraDirector::HandleWideBeatEnd, Plan.BeatSeconds, false);
	}
	else
	{
		HandleWideBeatEnd();
	}
}

void UCombatCameraDirector::HandleWideBeatEnd()
{
	if (UWorld *World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WideBeatTimer);
	}
	if (!bHandoverPending)
	{
		return;
	}
	bHandoverPending = false;
	AActor *From = HandoverFrom.Get();
	AActor *To = HandoverTo.Get();
	HandoverFrom.Reset();
	HandoverTo.Reset();
	UCombatCameraComponent *Camera = To ? To->FindComponentByClass<UCombatCameraComponent>() : nullptr;
	const bool bStillWide = bInCombat && CurrentMode == ECombatCameraMode::NotYourTurn && !bCameraMovementOff && !PlayingSequence &&
							!IsShotPlaying() && !DefenceHandOffTimer.IsValid();
	WideShownAt = -1.0;
	if (bStillWide && Camera)
	{
		CurrentMode = FCombatCameraRules::SelectMode(IsViewersCharacter(To), false, bCameraMovementOff);
		if (CurrentMode == ECombatCameraMode::Turn)
		{
			const FCombatCameraFrame Frame = BuildFrame(To);
			const FTransform View = GetTurnViewWithHeight(Frame);
			MoveCameraOnShotTimer(Camera, View, PendingTurnChange.HandoverBlendSeconds, GetTurnFieldOfView(Camera, Frame, View));
			ReapplyHighlightedTarget();
		}
		else
		{
			MoveCameraOnShotTimer(Camera, FCombatCameraRules::ComputeView(CurrentMode, TurnViewStyle, BuildFrame(To)),
								  PendingTurnChange.HandoverBlendSeconds);
		}
	}
	if (bHandoverBroadcasts)
	{
		BroadcastHandover(From, To);
	}
}

void UCombatCameraDirector::FlushPendingHandover()
{
	if (bHandoverPending)
	{
		HandleWideBeatEnd();
	}
}

void UCombatCameraDirector::BroadcastHandover(AActor *From, AActor *To)
{
	++HandoverCount;
	UE_LOG(LogWoRCombat, Verbose, TEXT("[CombatCamera] Handover %s -> %s (%d this fight)"), *GetNameSafe(From), *GetNameSafe(To), HandoverCount);
	OnTurnHandover.Broadcast(From, To);
}

void UCombatCameraDirector::MoveCameraOnShotTimer(UCombatCameraComponent *Camera, const FTransform &End, float Seconds, float FieldOfView)
{
	ACameraActor *CameraActor = Camera ? Camera->GetCameraActor() : nullptr;
	UWorld *World = GetWorld();
	if (!CameraActor || !World)
	{
		return;
	}
	World->GetTimerManager().ClearTimer(ShotTimer);
	ShotCamera = Camera;
	ShotProjectile.Reset();
	ActiveShot = FCameraShot();
	ActiveShot.Start = CameraActor->GetActorTransform();
	ActiveShot.End = End;
	ActiveShot.BlendSeconds = Seconds;
	ActiveShot.StartFieldOfView = CameraActor->GetCameraComponent()->FieldOfView;  // S-113: eased, never snapped
	ActiveShot.FieldOfView = FieldOfView;
	ShotElapsed = 0.0f;
	CameraActor->GetCameraComponent()->SetFieldOfView(Seconds > 0.0f ? ActiveShot.StartFieldOfView : FieldOfView);
	World->GetTimerManager().SetTimer(ShotTimer, this, &UCombatCameraDirector::StepShot, CombatCameraTiming::ShotStepSeconds, true);
}

FString UCombatCameraDirector::GetHandoverString() const
{
	FString State = TEXT("handover: none pending");
	if (bHandoverPending)
	{
		const UWorld *World = GetWorld();
		const float Left = World ? World->GetTimerManager().GetTimerRemaining(WideBeatTimer) : 0.0f;
		State = FString::Printf(TEXT("handover: wide beat %s -> %s, blend %.2f s in %.2f s%s"), *GetNameSafe(HandoverFrom.Get()),
								*GetNameSafe(HandoverTo.Get()), PendingTurnChange.HandoverBlendSeconds, Left,
								bHandoverBroadcasts ? TEXT("") : TEXT(" (preview)"));
	}
	if (bTurnStartDeferred && !DefendAttacker.IsValid())
	{
		State += FString::Printf(TEXT("; %s's turn held for the last attacker's hold at home or a hit reaction (%.2f s of reaction left)"),
								 *GetNameSafe(DeferredTurnActor.Get()), GetHitReactionSecondsLeft());
	}
	else if (bTurnStartDeferred)
	{
		State += FString::Printf(TEXT("; %s's turn held for %s's %s"), *GetNameSafe(DeferredTurnActor.Get()), *GetNameSafe(DefendAttacker.Get()),
								 DefendHitTime >= 0.0 ? TEXT("hit hold") : TEXT("coming hit"));
	}
	if (WideShownAt >= 0.0)
	{
		State += FString::Printf(TEXT("; on the hand-over wide %.2f s"), GetSecondsOnWide());
	}
	return FString::Printf(TEXT("%s; %d sent this fight%s; %d same-turn return(s)"), *State, HandoverCount,
						   bActedSinceTurnStart ? TEXT("; acted this turn") : TEXT(""), SameTurnReturnCount);
}

bool UCombatCameraDirector::PreviewHandover(int32 PartyIndex)
{
	if (!bInCombat || LocalCombatants.IsEmpty())
	{
		return false;
	}
	int32 Index = PartyIndex;
	if (Index == INDEX_NONE)
	{
		const int32 Viewed = LocalCombatants.IndexOfByKey(ViewedActor.Get());
		Index = (Viewed + 1) % LocalCombatants.Num();
	}
	AActor *To = LocalCombatants.IsValidIndex(Index) ? LocalCombatants[Index].Get() : nullptr;
	if (!IsValid(To) || To == ViewedActor.Get())
	{
		return false;
	}
	FlushPendingHandover();
	StartTurnChange(ViewedActor.Get(), To, true, false);
	return bHandoverPending;
}
