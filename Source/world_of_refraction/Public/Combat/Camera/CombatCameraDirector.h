// Q-371

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "Combat/Camera/BossFraming.h"
#include "Combat/Defense/EDefenseType.h"
#include "CombatCameraDirector.generated.h"

class UCombatCameraComponent;
class UActionExecutor;
class UDefenseSystem;
class ULevelSequence;
class ULevelSequencePlayer;
class ALevelSequenceActor;
class APlayerController;
class UCameraShakeBase;
class UBossPhaseComponent;
class UBossTitleWidget;
class UNiagaraSystem;
class UCameraComponent;
class UCombatCommandMenuSubsystem;
struct FAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTurnHandover, AActor *, From, AActor *, To);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCinematicHudHidden, bool, bHidden);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTurnStartHoldEnded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossCinematicFinished, EBossCinematicKind, Kind);

UCLASS(ClassGroup = (Combat))
class WORLD_OF_REFRACTION_API UCombatCameraDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	void BeginCombat(const TArray<AActor *> &LocalParty, const TArray<AActor *> &OpposingParty, UActionExecutor *Executor);

	void EndCombat();

	// TODO: settings menu (D-024 CommonUI).
	void SetTurnViewStyle(ETurnViewStyle NewStyle);
	void SetCameraMovementOff(bool bOff);
	void SetSkillCinematics(ESkillCinematics NewSetting);
	void SetEnemySkillCinematics(bool bOn);
	void SetSkipCinematicAfterHit(bool bSkip);

	void SetMenuDepth(int32 NewDepth);

	void SetViewerForTests(APlayerController *Viewer) { ViewerForTests = Viewer; }
	/** S-122: stands in for a fighter's hit reaction still playing (headless specs play no montages). */
	void SetHitReactionSecondsForTests(TOptional<float> Seconds) { HitReactionSecondsForTests = Seconds; }
	/** S-123: stands in for the next turn's fighter still moving home (its action animation or quick move home). */
	void SetHomeMoveSecondsForTests(TOptional<float> Seconds) { HomeMoveSecondsForTests = Seconds; }
	/** S-119c: the defend camera's shot of Attacker (framed at AttackerAt) on Defenders, kept clear of every other standing fighter.
	 *  The plan (StartShotPattern) and the hand-off (ShowDefenceView) both use it, so the settled view is the checked one. */
	FCameraShot ComputeDefendShotFor(const AActor *Attacker, const TArray<const AActor *> &Defenders, const FVector &AttackerAt,
									 bool *OutOverShoulder = nullptr) const;
	int32 GetMenuDepth() const { return MenuDepth; }
	int32 GetMenuStepCount() const { return MenuStepCount; }

	// Q-400
	void SetHighlightedTarget(AActor *Target, int32 TargetCount);
	void ReapplyHighlightedTarget();
	AActor *GetHighlightedTarget() const { return HighlightedTarget.Get(); }
	bool IsTargetViewShowing() const { return bTargetViewShowing; }
	int32 GetTargetMoveCount() const { return TargetMoveCount; }
	FString GetTargetViewString() const;

	// D-262
	void SetIntelSubject(AActor *Subject);
	bool IsIntelViewShowing() const { return bIntelViewShowing; }
	int32 GetIntelMoveCount() const { return IntelMoveCount; }
	bool GetIntelViewLocation(AActor *Subject, FVector &OutLocation) const;

	static void GetTargetShape(const AActor *Target, FVector &OutFeet, float &OutHeight);

	/** S-18: the turn view fits only these: alive and shown. */
	static bool IsStandingForFraming(const AActor *Actor);

	bool IsInCombat() const { return bInCombat; }
	ETurnViewStyle GetTurnViewStyle() const { return TurnViewStyle; }
	bool IsCameraMovementOff() const { return bCameraMovementOff; }
	ECombatCameraMode GetCurrentMode() const { return CurrentMode; }
	bool IsArmBeatPlaying() const { return ArmBeatEndsAt > 0.0; }
	/** S-107b: the HUD stays hidden over the arm beat and the turn hold that finishes it; the next action request waits for it. */
	bool IsArmBeatHidingHud() const { return bArmBeatHidHud; }
	/** S-122b: the camera holds the next turn's start (a defend hit, the last attacker's hold at home, a hit reaction); the HUD stays up. */
	bool IsTurnStartHeld() const { return bTurnStartDeferred; }
	AActor *GetViewedActor() const { return ViewedActor.Get(); }
	const ULevelSequence *GetPlayingSequence() const { return PlayingSequence; }
	int32 GetCameraCount() const { return Cameras.Num(); }

	FString GetCinematicWindowString() const;

	/** Turn-view style (D-074 (2)). B-398: each fight starts from the player's saved setting (USaveSubsystem); this
	 *  value is used only where there is no save subsystem. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera|Settings", meta = (ToolTip = "Set by the player's saved setting at each fight start (wor.Camera.Style); not editable here"))
	ETurnViewStyle TurnViewStyle = ETurnViewStyle::OverTheShoulder; // B-600g (Q-600g)

	FString GetTurnLayoutString() const;

	/** Motion-sickness setting: one static wide view. Also skips cinematics unless SkillCinematics is On. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Settings")
	bool bCameraMovementOff = false;

	/** Skill cinematics, separate from camera movement. Untested default (docs/PIE/B-156.md). (D-078) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Settings")
	ESkillCinematics SkillCinematics = ESkillCinematics::FollowCameraMovement;

	/** Enemy skills play their cinematics too. Untested default. (D-078) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Settings")
	bool bEnemySkillCinematics = true;

	/** Cut a cinematic once its caster's first hit lands, instead of running to its end or the next turn. Untested default (off). (D-078) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Settings")
	bool bSkipCinematicAfterHit = false;

	/** OBSOLETE (B-371, Q-371: code-built shot patterns replace the templates; delete in the D-124 sweep). No
	 *  longer read: a skill without its own CameraSequence plays the shot patterns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Templates")
	TMap<ECameraTemplateKind, TSoftObjectPtr<ULevelSequence>> TemplateSequences;

	/** B-371: the camera shake an impact shot plays, scaled by the shot (larger on a crit). Empty: no shake, the FOV
	 *  punch alone. TODO: a shake class (editor step, B-157). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Shots")
	TSubclassOf<UCameraShakeBase> ImpactShake;

	FString GetShotString() const;

	// Q-405
	float PlayKillShot(AActor *Victim, EEncounterRank Rank);

	void PreviewKillShot(EKillShotKind Kind);

	FString GetBossFramingString() const;

	/** B-405 (R14): the effect a boss breaks apart into in its kill shot (D-057: soft). Empty: the boss stays as it fell.
	 *  TODO: a Niagara system (editor step); a per-boss effect on UBossData if bosses need their own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|KillShot")
	TSoftObjectPtr<UNiagaraSystem> BreakApartEffect;

	FString GetSignatureCapString() const;
	/** S-92: RankedEntrance (a Boss or MiniBoss-rank enemy, FCombatCameraRules::HasCodeEntrance) gets the code entrance when no enemy has BossData. */
	bool PlayBossOpening(AActor *RankedEntrance = nullptr);

	/** S-88: a boss with no OpeningSequence: a code-built push-in on it with its name (BossEntranceSeconds); a sequence replaces it. */
	bool PlayBossEntrance(AActor *Boss);
	const UBossTitleWidget *GetBossTitle() const { return BossTitle; }

	bool PreviewBossCinematic(EBossCinematicKind Kind, int32 PhaseIndex);

	void HoldForBossCinematic(EBossCinematicKind Kind, AActor *Boss, float Seconds);

	void FinishBossCinematic();

	bool IsBossCinematicPlaying() const { return BossCinematicKind != EBossCinematicKind::None; }
	EBossCinematicKind GetBossCinematicKind() const { return BossCinematicKind; }

	FString GetBossCinematicString() const;

	UPROPERTY(BlueprintAssignable, Category = "Camera|Events")
	FOnCinematicHudHidden OnCinematicHudHidden;

	/** S-122b: a held turn start has played (the orchestrator sends its held action request). */
	UPROPERTY(BlueprintAssignable, Category = "Camera|Events")
	FOnTurnStartHoldEnded OnTurnStartHoldEnded;

	UPROPERTY(BlueprintAssignable, Category = "Camera|Events")
	FOnBossCinematicFinished OnBossCinematicFinished;

	/** B-406 debug: above 0, a boss whose cinematic field is empty still holds this long (no sequence, no viewer
	 *  needed), to judge the HUD hide and the hold before any sequence is made. 0 (default): off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Debug", meta = (ClampMin = "0.0"))
	float BossCinematicPreviewSeconds = 0.0f;
	/** Once per turn start, on the frame the camera starts its move to the new turn's view (after the wide beat, when there is one). (Q-404) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|Camera")
	FOnTurnHandover OnTurnHandover;

	FString GetHandoverString() const;
	int32 GetHandoverCount() const { return HandoverCount; }
	bool IsHandoverPending() const { return bHandoverPending; }

	// Q-401
	int32 GetSameTurnReturnCount() const { return SameTurnReturnCount; }

	bool PreviewHandover(int32 PartyIndex);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleActorTurnStarted(AActor *Actor, int32 TurnNumber);

	UFUNCTION()
	void HandleActionStarted(AActor *Executor, const FAction &Action, int32 EnergyCost);

	/** The orchestrator asks a player-driven actor for an action: at its turn start, again after each action while its turn goes on (B-170c), or again after a refused pick. */
	UFUNCTION()
	void HandleActionRequested(AActor *Actor);
	void ReturnToTurnView(AActor *Actor);

	UFUNCTION()
	void HandleSequenceFinished();

	UFUNCTION()
	void HandleDamageDealt(AActor *Attacker, AActor *Target, int32 Damage, bool bCritical);

	/** A guarded or dodged impact lands without damage; it still ends the defend camera's wait for the hit. */
	UFUNCTION()
	void HandleDefenseResolved(AActor *Defender, AActor *Attacker, EDefenseType DefenseType, bool bPerfect, int32 ImpactIndex, float AttackEnergyCost);

	UFUNCTION()
	void HandleProjectileLaunched(AActor *Caster, AActor *Projectile);

	/** B-600d/e/g: a party member's leap home ends its shots (FollowsLeapHome): a hard cut to the hand-over wide,
	 *  framed from its Home spot (CutToWide). */
	UFUNCTION()
	void HandleReturnStarted(AActor *Actor, FVector Home);

	UFUNCTION()
	void HandleBossPhaseReached(AActor *Boss, int32 PhaseIndex);

	UFUNCTION()
	void HandleBossSequenceFinished();

	bool PlayBossCinematic(EBossCinematicKind Kind, AActor *Boss, const TSoftObjectPtr<ULevelSequence> &Sequence, int32 PhaseIndex);
	void EnterBossCinematic(EBossCinematicKind Kind, AActor *Boss, float CapSeconds, int32 PhaseIndex);
	void EndBossCinematic(bool bFromPlayer);
	void StopBossSequence(bool bDeferDestroy);
	UBossPhaseComponent *FindFirstBoss() const;
	bool HasLocalViewer() const;
	/** The command menu's depth changed; only the viewed character's menu moves the camera. */
	UFUNCTION()
	void HandleMenuDepthChanged(AActor *Actor, int32 NewDepth);

	void StepTurnViewForMenu();

	/** The highlighted target changed; only the viewed character's menu moves the camera. */
	UFUNCTION()
	void HandleTargetHighlighted(AActor *Actor, AActor *Target, int32 TargetCount);

	bool MoveTurnCamera(const FTransform &End, float Seconds);

	void CutBackFromTargetView();

	bool StartShotPattern(AActor *Caster, const FAction &Action, const USkillDataBase *Skill);
	bool PlayShot(UCombatCameraComponent *Camera, ECameraShotMoment Moment, const FCameraShot &Shot);
	void StepShot();
	void StopShotPattern();
	bool IsShotPlaying() const { return ShotCaster.IsValid(); }
	FCameraShotContext BuildShotContext(bool bCritical) const;

	// D-162
	bool ScheduleDefenceHandOff(AActor *Executor, const FAction &Action);
	/** S-104: an enemy arming a charged skill gets a short push-in on it (FCombatCameraRules::PlaysArmBeat), then the turn view. */
	bool PlayArmBeat(AActor *Caster, const FAction &Action);
	void EndArmBeat();
	void ClearArmBeat(bool bKeepHudHidden = false);
	void ShowHudAfterArmBeat();
	float GetArmBeatSecondsLeft() const;
	void HandleCinematicWindowEnd();
	void ClearDefenceHandOff();
	void ShowDefenceView();
	bool IsViewerDefending() const;

	void StartTurnChange(AActor *From, AActor *To, bool bSomeoneActed, bool bBroadcast);
	void HandleWideBeatEnd();
	void FlushPendingHandover();
	void BroadcastHandover(AActor *From, AActor *To);
	/** S-113: the turn view's lens (FCombatCameraRules::ComputeTurnFieldOfView), logged with each fighter's share of the frame height
	 *  when that changes. */
	float GetTurnFieldOfView(const UCombatCameraComponent *Camera, const FCombatCameraFrame &Frame, const FTransform &View) const;
	mutable FString LastTurnViewLog;
	/** FieldOfView: eased to from the camera's current lens over Seconds (S-113). */
	void MoveCameraOnShotTimer(UCombatCameraComponent *Camera, const FTransform &End, float Seconds,
							   float FieldOfView = FCombatCameraRules::DefaultFieldOfView);

	void StopCinematicIfNowSkipped();

	void ShowTurnView();
	ULevelSequence *ResolveSequence(const FAction &Action) const;
	void PlaySequence(ULevelSequence *Sequence, AActor *Caster, const TArray<AActor *> &Targets);
	void StopSequence(bool bDeferDestroy = false);
	void HandleSignatureCapReached();
	FCombatCameraFrame BuildFrame(AActor *Focus) const;
	FCombatCameraFrame BuildFrame(AActor *Focus, const FVector &FocusAt) const;
	FTransform ComputeIntelViewOf(const AActor *Subject, const FCombatCameraFrame &Frame) const;
	EEnemyCameraHeight GetFightCameraHeight() const;
	FTransform GetTurnViewWithHeight(const FCombatCameraFrame &Frame) const;
	bool ShowKillShot(AActor *Victim, EKillShotKind Kind, bool bHideOnBreakApart);
	void BreakApart();
	void EndKillShotPreview();
	static void SetDarkened(UCameraComponent *Camera, bool bDarkened);
	bool IsViewersCharacter(const AActor *Actor) const;
	APlayerController *GetViewer() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCombatCameraComponent>> Cameras;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> LocalCombatants;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> OpposingCombatants;

	// S-88
	UPROPERTY(Transient)
	TObjectPtr<UBossTitleWidget> BossTitle;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> SequencePlayer;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> SequenceActor;

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequence> PlayingSequence;

	TWeakObjectPtr<UActionExecutor> BoundExecutor;
	TWeakObjectPtr<AActor> ViewedActor;
	TWeakObjectPtr<AActor> SequenceCaster;
	uint64 SequenceStartFrame = 0;

	FTimerHandle SignatureCapTimer;
	FString LastSignatureName;
	FString LastSignatureCaster;
	float LastSignatureSeconds = 0.0f;
	float LastSignatureCutSeconds = 0.0f;
	bool bLastSignatureEnemy = false;
	bool bLastSignatureCut = false;
	bool bLastSignatureStoppedEarly = false;
	TWeakObjectPtr<AActor> ViewTargetBeforeCombat;
	ECombatCameraMode CurrentMode = ECombatCameraMode::None;
	bool bInCombat = false;

	FTimerHandle DefenceHandOffTimer;
	FTimerHandle ArmBeatTimer;
	// S-104: world seconds the arm beat ends; the next turn's camera waits for it
	double ArmBeatEndsAt = -1.0;
	bool bArmBeatHidHud = false;
	TArray<TWeakObjectPtr<AActor>> HandOffDefenders;
	TWeakObjectPtr<AActor> HandOffAttacker;
	/** S-116: where a warp-approach melee hit lands; the Defence view frames the pair there, not where the attacker stood at the window end. */
	TOptional<FVector> HandOffStrike;
	bool bHasLastWindow = false;
	float LastWindowEnd = 0.0f;
	FCinematicWindowTiming LastWindowTiming;
	ECombatCameraMode LastHandOffMode = ECombatCameraMode::None;
	int32 DefencePunchesDropped = 0;

	TWeakObjectPtr<AActor> ShotCaster;
	TArray<TWeakObjectPtr<AActor>> ShotTargets;
	TWeakObjectPtr<AActor> ShotProjectile;
	TWeakObjectPtr<UCombatCameraComponent> ShotCamera;
	FSkillCameraTuning ShotTuning;
	bool bShotRanged = false;
	ESkillCameraStyle ShotStyle = ESkillCameraStyle::Standard;
	bool bShotImpactShown = false;
	bool bShotCastShown = false;
	uint64 ShotStartFrame = 0;
	ECameraShotMoment ShotMoment = ECameraShotMoment::WindUp;
	FCameraShot ActiveShot;
	float ShotElapsed = 0.0f;
	FTimerHandle ShotTimer;
	FTimerHandle ArrivalCutTimer;
	bool bArrivedOnSide = false;
	void CutOnArrival();

	int32 ShotHitIndex = 0;
	uint64 LastShotHitFrame = 0;
	int32 ComboRecutCount = 0;
	FTimerHandle SupportWideTimer;
	void CutToSupportWide();

	TWeakObjectPtr<AActor> DefendAttacker;
	double DefendHitTime = -1.0;
	FTimerHandle DeferredTurnTimer;
	TWeakObjectPtr<AActor> DeferredTurnActor;
	int32 DeferredTurnNumber = 0;
	bool bTurnStartDeferred = false;
	void SetDefendAttacker(AActor *Attacker);
	void MarkDefendHit(AActor *Attacker);
	TWeakObjectPtr<UDefenseSystem> BoundDefense;
	void PlayDeferredTurnStart();
	void ClearDefendWait();
	float PendingActionEndHold = 0.0f;

	FTimerHandle WideBeatTimer;
	FTurnChangePlan PendingTurnChange;
	TWeakObjectPtr<AActor> HandoverFrom;
	TWeakObjectPtr<AActor> HandoverTo;
	bool bHandoverPending = false;
	bool bHandoverBroadcasts = false;
	bool bActedSinceTurnStart = false;
	double WideShownAt = -1.0;
	float GetSecondsOnWide() const;
	void CutToWide(UCombatCameraComponent *Camera, const FCombatCameraFrame &Frame);
	int32 HandoverCount = 0;
	// The boss cinematic now playing (per fight, on the orchestrator's component: D-064).
	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> BossSequencePlayer;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> BossSequenceActor;

	EBossCinematicKind BossCinematicKind = EBossCinematicKind::None;
	TWeakObjectPtr<AActor> BossCinematicBoss;
	int32 BossCinematicPhase = INDEX_NONE;
	FString BossCinematicName;
	FTimerHandle BossCinematicCapTimer;
	TArray<TWeakObjectPtr<UBossPhaseComponent>> BoundBossPhases;
	TWeakObjectPtr<AActor> KillShotVictim;
	EKillShotKind LastKillShot = EKillShotKind::Normal;
	bool bHasLastKillShot = false;
	bool bKillShotHidesVictim = false;
	FTimerHandle BreakApartTimer;
	FTimerHandle KillShotPreviewTimer;
	TWeakObjectPtr<UCombatCommandMenuSubsystem> BoundMenu;
	TWeakObjectPtr<APlayerController> ViewerForTests;
	TOptional<float> HitReactionSecondsForTests;
	/** S-122: the longest hit reaction any fighter is still playing, up to DefendHitWaitLimitSeconds. */
	float GetHitReactionSecondsLeft() const;
	TOptional<float> HomeMoveSecondsForTests;
	/** S-123: how long Actor is still on its way home (its action animation, its quick move home), up to DefendHitWaitLimitSeconds. */
	float GetHomeMoveSecondsLeft(const AActor *Actor) const;
	/** S-122: the next turn's start waits Seconds with the HUD (and so the command menu request) held back, as the arm beat does. */
	void DeferTurnStart(AActor *Actor, int32 TurnNumber, float Seconds);
	int32 MenuDepth = 0;
	int32 MenuStepCount = 0;

	TWeakObjectPtr<AActor> HighlightedTarget;
	int32 HighlightTargetCount = 0;
	bool bTargetViewShowing = false;
	int32 TargetMoveCount = 0;
	TWeakObjectPtr<AActor> IntelSubject;
	bool bIntelViewShowing = false;
	int32 IntelMoveCount = 0;

	bool bActedSinceAsked = false;
	bool bSameTurnReturnPending = false;
	int32 SameTurnReturnCount = 0;
};
