// D-074

#pragma once

#include "CoreMinimal.h"
#include "Combat/Actions/EActionType.h"
#include "Combat/Encounter/EEncounterRank.h"
#include "CombatCameraTypes.generated.h"

enum EAspectRatioAxisConstraint : int;

class USkillDataBase;
class UAnimMontage;

UENUM(BlueprintType)
enum class ECombatCameraMode : uint8
{
	None UMETA(DisplayName = "None"),
	/** One of the viewer's characters is choosing an action. */
	Turn UMETA(DisplayName = "Turn"),
	/** A skill's Level Sequence is playing. */
	Action UMETA(DisplayName = "Action"),
	/** Someone else's turn. */
	NotYourTurn UMETA(DisplayName = "Not Your Turn"),
	/** Camera movement off: one fixed wide view. */
	Static UMETA(DisplayName = "Static"),
	/** Your character is targeted: a low side-on shot of it and the attacker (several: a wide side-on shot of them all). (D-162) */
	Defence UMETA(DisplayName = "Defence"),
	/** The last enemy fell; the kill shot holds before the fight ends. */
	KillShot UMETA(DisplayName = "Kill shot")
};

/** Turn-view setting (D-074 (2)): over-the-shoulder is the default since B-600g (Q-600g; it was centred-wide). */
UENUM(BlueprintType)
enum class ETurnViewStyle : uint8
{
	CentredWide UMETA(DisplayName = "Centred, wide"),
	OverTheShoulder UMETA(DisplayName = "Over the shoulder"),
	Tactical UMETA(DisplayName = "Tactical side-on")
};

/** How much the screen shakes on heavy hits, a player setting (FSavedSettings::ScreenShake); Full is the default. (D-190) */
UENUM(BlueprintType)
enum class EScreenShakeLevel : uint8
{
	Full,
	Reduced,
	Off
};

/** Template sequence a skill without its own sequence uses (D-074 (1)). */
UENUM(BlueprintType)
enum class ECameraTemplateKind : uint8
{
	Melee UMETA(DisplayName = "Melee"),
	Ranged UMETA(DisplayName = "Ranged"),
	Spell UMETA(DisplayName = "Spell")
};

/** Whether skill cinematics play (D-078 setting 1). */
UENUM(BlueprintType)
enum class ESkillCinematics : uint8
{
	/** Off when camera movement is off, on otherwise (the default). */
	FollowCameraMovement,
	On,
	Off
};

/** A code-built shot's framing. Default reads the skill: a spell or ranged skill holds wide, a melee skill stays close. (Q-371) */
UENUM(BlueprintType)
enum class ECameraShotStyle : uint8
{
	Default UMETA(DisplayName = "Default (by skill type)"),
	Close UMETA(DisplayName = "Close"),
	Wide UMETA(DisplayName = "Wide")
};

/** Which side of the caster the wind-up camera stands on. */
UENUM(BlueprintType)
enum class ECameraShotSide : uint8
{
	Right UMETA(DisplayName = "Right shoulder"),
	Left UMETA(DisplayName = "Left shoulder")
};

/** The moments a code-built shot follows. */
UENUM(BlueprintType)
enum class ECameraShotMoment : uint8
{
	/** Over the caster's shoulder, slow push in. */
	WindUp,
	/** Hold on the caster, or follow the projectile. */
	Cast,
	/** Frame the target; a small shake and FOV punch (larger on a crit). */
	Impact,
	/** Several targets: pull out until all are in frame. */
	Spread,
	/** An enemy's named attack opens on a front medium shot of the enemy, pushing in. */
	NamedAttack
};

/** A per-boss cinematic, opt-in in the boss's data. */
UENUM(BlueprintType)
enum class EBossCinematicKind : uint8
{
	None,
	/** Before the first turn; turn 1 waits for it. */
	Opening,
	/** When a boss phase is reached; the next action waits for it. */
	Phase
};

/** The camera style a skill picks instead of per-skill camera tuning. (Q-600) */
UENUM(BlueprintType)
enum class ESkillCameraStyle : uint8
{
	/** Today's attack camera: wind-up, Cast, Impact / Spread. */
	Standard UMETA(DisplayName = "Standard"),
	/** A melee rush behind the attacker, a cut to a close three-quarter on the target as the dash ends, held; the hit punches there. */
	MeleeRush UMETA(DisplayName = "Melee Rush"),
	/** A cut to a low over-the-shoulder shot that holds; at the release a cut to a still side two-shot the projectile crosses; on the hit a quick FOV punch and a small shake, same shot. */
	RangedRelease UMETA(DisplayName = "Ranged Release"),
	/** A slow one-way push during the charge; a cut to a medium shot of the target at the hit, held (B-600h, E33). A
	 *  blow that dashes in plays as Melee Rush (GetStyleForDash). */
	HeavyWindUp UMETA(DisplayName = "Heavy Wind-Up"),
	/** A wide still shot, low to mid height, behind and beside the attacker (near-left), every target in frame, held
	 *  throughout (B-600i, E33). */
	AreaSweep UMETA(DisplayName = "Area Sweep"),
	/** The skill's CameraSequence (a signature move); Standard's shots when it has none. */
	Cinematic UMETA(DisplayName = "Cinematic"),
	/** A front shot of the caster at home, a slight orbit; with an ally besides the caster among the targets, a cut to a wide of the allies after SupportCasterSeconds. */
	Support UMETA(DisplayName = "Support")
};

/** Per-skill tuning of the code-built shots, without Sequencer. A skill with its own CameraSequence plays that instead (signature moves). (Q-371) */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FSkillCameraTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	ECameraShotStyle Style = ECameraShotStyle::Default;

	/** Scales every shot's distance (1 = the pattern's own). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.25", ClampMax = "4.0"))
	float DistanceScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	ECameraShotSide Side = ECameraShotSide::Right;

	/** Scales the impact shake and FOV punch (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float ShakeScale = 1.0f;

	/** The Cast shot follows the projectile (off: it holds on the caster). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bFollowProjectile = true;

	/** A named attack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bNamedAttack = false;

	/** Melee Rush re-cuts on each later hit. (Q-600i) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bRecutEachHit = true;

	/** Ranged Release stays over the thrower's shoulder through the hit, with no cut at the release. (Q-600i) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bHoldShoulderThroughHit = false;
};

struct WORLD_OF_REFRACTION_API FCameraShotContext
{
	FVector Caster = FVector::ZeroVector;
	TArray<FVector> Targets;
	TOptional<FVector> Projectile;
	bool bRanged = false;
	bool bCritical = false;
	bool bAllowRush = true;
	TOptional<FVector> EnemyCentre;
};

struct WORLD_OF_REFRACTION_API FCameraShot
{
	FTransform Start = FTransform::Identity;
	FTransform End = FTransform::Identity;
	float BlendSeconds = 0.0f;
	float FieldOfView = 90.0f;
	/** S-113: eased from this to FieldOfView over the blend, so a turn view's narrower lens never snaps; 0: no ease. */
	float StartFieldOfView = 0.0f;
	float ShakeScale = 0.0f;
	float MotionBlur = 0.0f;
	float DelaySeconds = 0.0f;
	bool bCut = false;
	float FovPunch = 0.0f;
	float FovPunchSeconds = 0.0f;
};

struct WORLD_OF_REFRACTION_API FCombatCameraFrame
{
	FVector Focus = FVector::ZeroVector;
	FVector TowardEnemies = FVector::ForwardVector;
	FVector EnemyCentre = FVector::ZeroVector;
	FVector ArenaCentre = FVector::ZeroVector;
	// S-18: the turn view fits these (FCombatCameraRules::ComputeTurnView); empty: only the hero is fitted.
	TArray<FVector> Enemies;
	TArray<FVector> PartyMates;
	/** S-117: the hero's body is Focus (its capsule centre) up and down this much; the turn view keeps all of it on screen. 0: Focus only. */
	float FocusHalfHeight = 0.0f;
};

struct WORLD_OF_REFRACTION_API FCinematicWindowTiming
{
	bool bHasAuthoredWindow = false;
	float AuthoredStart = 0.0f;
	float AuthoredEnd = 0.0f;
	// Q-370b
	bool bHasWindUpEnd = false;
	float WindUpEnd = 0.0f;
	bool bHasDefendable = false;
	float FirstDefendable = 0.0f;
};

// Q-404
struct WORLD_OF_REFRACTION_API FTurnChangePlan
{
	bool bWideBeat = false;
	FTransform WideView = FTransform::Identity;
	FTransform TurnView = FTransform::Identity;
	float BeatBlendSeconds = 0.0f;
	float BeatSeconds = 0.0f;
	float HandoverBlendSeconds = 0.0f;
};

// Q-401
struct WORLD_OF_REFRACTION_API FSameTurnReturnPlan
{
	bool bReturn = false;
	FTransform TurnView = FTransform::Identity;
	float BlendSeconds = 0.0f;
};

struct WORLD_OF_REFRACTION_API FCombatCameraRules
{
	// D-162, Q-370
	// TODO: tune in PIE (first guess 0.75 s).
	static constexpr float MinDefenseReadSeconds = 0.75f;

	static constexpr float MinPlayRate = 0.1f;

	static constexpr float ReturnLegRate = 1.0f;

	static ECombatCameraMode SelectMode(bool bActorIsViewers, bool bSequencePlaying, bool bMovementOff);

	// D-078
	static bool ShouldPlayCinematic(ESkillCinematics Setting, bool bMovementOff, bool bCasterIsEnemy, bool bEnemyCinematicsOn);

	static ECameraTemplateKind TemplateKindFor(const USkillDataBase *Skill, EActionType ActionType);

	// Q-600g
	static FTransform ComputeView(ECombatCameraMode Mode, ETurnViewStyle Style, const FCombatCameraFrame &Frame, int32 MenuDepth = 0);

	// Q-600g
	static FTransform ComputeWideView(const FCombatCameraFrame &Frame);

	// TODO: tune in PIE.
	static constexpr float WideMinSeconds = 0.5f;
	static constexpr float SweepSeconds = 0.35f;
	static constexpr float EnemyPushInSeconds = 2.5f;
	static constexpr float EnemyPushInFraction = 0.3f;

	static constexpr int32 MaxMenuDepth = 1;

	// D-074
	static FTransform ComputeTurnView(ETurnViewStyle Style, const FCombatCameraFrame &Frame, int32 MenuDepth = 0);
	/** S-113: the turn view's lens, the narrowest from TurnFieldOfViewFloor that still shows from View everyone S-18 fits (every enemy and
	 *  the hero, head and feet when the frame has FocusHalfHeight; the party mates too when they fit at the default), so enemies read
	 *  as large as the layout allows. S-117: bHoldHeroInBand (over the shoulder): no lens so narrow that the hero passes
	 *  TurnHeroBandOuter on the left. */
	static float ComputeTurnFieldOfView(const FCombatCameraFrame &Frame, const FTransform &View, bool bHoldHeroInBand = false);
	static constexpr float TurnFieldOfViewFloor = 50.0f;
	static constexpr float TurnFieldOfViewStep = 5.0f;
	/** S-117 (Crown, E33's turn screen): over the shoulder, the hero's centre stays whole in this left-third band (screen x, -1 left
	 *  edge to 1 right), with the enemies centre-frame and open ground between. The lens holds the outer edge; the inner edge comes
	 *  from ComputeTurnView's shoulder offset (checked by WoR.Grid.FormationStart). TODO: tune in PIE. */
	static constexpr float TurnHeroBandInner = 0.33f;
	static constexpr float TurnHeroBandOuter = 0.5f;
	/** S-113: the share of the frame height a body of HalfHeight centred at BodyCentre fills from View (0 behind the camera). */
	static float GetHeightShare(const FTransform &View, const FVector &BodyCentre, float HalfHeight, float VerticalHalfTan);

	static constexpr int32 MinTargetsForTargetView = 2;

	// Q-400, Q-600f
	static FTransform ComputeTargetView(ETurnViewStyle Style, const FCombatCameraFrame &Frame, const FVector &TargetFeet, float TargetHeight,
										int32 MenuDepth, int32 TargetCount);
	static FTransform ComputeTargetViewFrom(ETurnViewStyle Style, const FCombatCameraFrame &Frame, const FTransform &TurnView,
											const FVector &TargetFeet, float TargetHeight, int32 TargetCount);

	// D-262
	static FTransform ComputeIntelView(const FCombatCameraFrame &Frame, const FVector &SubjectFeet, float SubjectHeight,
									   const TArray<FVector> &OtherBodies = TArray<FVector>());

	static float GetTargetViewBlendSeconds(ETurnViewStyle Style);

	static FVector GetTargetHealthBarPoint(const FVector &TargetFeet, float TargetHeight);

	// D-061, D-062
	static FText GetTurnViewSettingName();
	static FText GetTurnViewStyleName(ETurnViewStyle Style);

	// D-190
	static FText GetScreenShakeSettingName();
	static FText GetScreenShakeLevelName(EScreenShakeLevel Level);
	static float GetScreenShakeScale(EScreenShakeLevel Level);

	static FCinematicWindowTiming ReadWindowTiming(const USkillDataBase *Skill, float PlayRate, bool bSkipRitualLeg);

	// D-162, Q-370
	static bool ResolveWindowEnd(const FCinematicWindowTiming &Timing, float &OutWindowEnd);

	// D-078
	static ECombatCameraMode SelectHandOffMode(bool bViewerDefends, bool bSequencePlaying, bool bMovementOff);

	// Q-402
	/** S-119b: OtherBodies (everyone else's middles) must not hide the attacker in the over-the-shoulder shot; OutOverShoulder says
	 *  whether the shot swung there (far apart, one defender) or stayed side-on / wide. */
	static FTransform ComputeDefenceView(const TArray<FVector> &Defenders, const FVector &Attacker, const TArray<FVector> &OtherBodies = TArray<FVector>(),
										 bool *OutOverShoulder = nullptr);
	// Q-604b, Q-604d
	static FCameraShot ComputeDefendShot(const TArray<FVector> &Defenders, const FVector &Attacker, const TArray<FVector> &OtherBodies = TArray<FVector>(),
										 bool *OutOverShoulder = nullptr);
	static bool UsesDefendCamera(bool bCasterIsEnemy, ECameraShotMoment Opening, bool bOnlyPartyTargets);
	// TODO: tune in PIE.
	static constexpr float DefendHitHoldSeconds = 0.6f;
	static constexpr float DefendHitWaitLimitSeconds = 1.5f;
	/** S-129: a Self / Ally support cast holds on its caster this long after the action, so its effect reads (E33 lingers on a buff). TODO: tune */
	static constexpr float SupportCastHoldSeconds = 0.8f;
	static TOptional<float> GetDefendTurnWait(bool bDefendShowing, bool bHitLanded, float SecondsSinceHit);

	// Q-402
	static FCameraShot SteadyForDefence(const FCameraShot &Shot, bool bViewerDefending);

	static constexpr float DefaultFieldOfView = 90.0f;

	// Q-371
	static bool UsesShotPatterns(const USkillDataBase *Skill, bool bCasterIsEnemy = false);

	static ESkillCameraStyle GetCameraStyle(const USkillDataBase *Skill, bool bCasterIsEnemy);

	// Q-600h
	static ESkillCameraStyle GetStyleForDash(ESkillCameraStyle Style, bool bDashes);

	static bool PlaysStandardShots(ESkillCameraStyle Style);

	// Q-600
	static TOptional<FCameraShot> ComputeStyledShot(ESkillCameraStyle Style, ECameraShotMoment Moment, const FCameraShotContext &Context,
													const FSkillCameraTuning &Tuning);

	/** S-116: a cut moves the camera at once but eases the lens from StartFieldOfView over this, from the cut. */
	static constexpr float CutLensEaseSeconds = 0.3f;  // TODO: tune in PIE
	static float GetPunchedFieldOfView(const FCameraShot &Shot, float Elapsed);

	// Q-604, Q-600
	static TOptional<FCameraShot> ComputeArrivalShot(ESkillCameraStyle Style, bool bCasterIsEnemy, const FCameraShotContext &Context,
													 const FSkillCameraTuning &Tuning);

	// Q-600i
	static FCameraShot ComputeComboHitShot(const FCameraShotContext &Context, const FSkillCameraTuning &Tuning, int32 HitIndex);
	static constexpr int32 ComboRecutAngles = 3;
	static bool RecutsOnLaterHit(ESkillCameraStyle Style, const FSkillCameraTuning &Tuning, bool bSameFrameAsLastHit);

	// Q-600i
	static FCameraShot ComputeSupportPartyShot(const FCameraShotContext &Context, const FSkillCameraTuning &Tuning);
	static constexpr float SupportCasterSeconds = 1.5f;

	// Q-600d
	static bool FollowsLeapHome(bool bShotPlaying, bool bIsShotCaster, bool bEnemyCaster);

	// Q-600d
	// Obsolete since B-600f; unused by the director since B-600g (the leap home cuts to ComputeWideView, and its spec now only checks the cut).
	static FTurnChangePlan PlanLeapHome(ETurnViewStyle Style, const FCombatCameraFrame &HomeFrame);

	// Q-600f
	// Obsolete since B-600g (the leap home cuts to ComputeWideView); remove after PIE.
	static float GetFollowHomeSeconds(const UAnimMontage *ReturnMontage, float PlayRate);
	static constexpr float FollowHomeFallbackSeconds = 0.5f;
	// Q-600f
	// TODO: tune in PIE.
	static constexpr float ActionEndHoldSeconds = 0.1f;
	static float GetActionEndHold(bool bPartyCaster, bool bPlayedShots);

	static ECameraShotMoment ImpactMomentFor(int32 TargetCount);

	static FCameraShot ComputeShot(ECameraShotMoment Moment, const FCameraShotContext &Context, const FSkillCameraTuning &Tuning);

	static FTransform BlendShot(const FCameraShot &Shot, float Alpha);

	static FCameraShot FollowApproachBurst(const FCameraShot &Rush, const FCameraShot &WindUpAtStrike, float WindowStart, float WindowEnd, bool bCut);

	// Q-404, Q-600g
	static FTurnChangePlan PlanTurnChange(bool bSomeoneActed, ECombatCameraMode NextMode, ETurnViewStyle Style, const FCombatCameraFrame &Frame,
										  float SecondsOnWide = -1.0f);
	static ECameraShotMoment OpeningMomentFor(const FSkillCameraTuning &Tuning, bool bCasterIsEnemy);

	// TODO: tune in PIE (the study's phase change runs about 15 s).
	static constexpr float BossCinematicMaxSeconds = 20.0f;

	// S-88: a boss with no OpeningSequence opens on a slow push-in from in front of it, its name on screen (TODO: tune in PIE)
	static constexpr float BossEntranceSeconds = 3.0f;
	static constexpr float BossEntrancePushSeconds = 2.5f;
	// S-92: a clear push, far to close (the party side), capped short of the party
	static constexpr float BossEntranceStartFront = 900.0f;
	static constexpr float BossEntranceStartPartyShare = 0.85f;
	/** S-107d: ends on the same body-centre fit as the arm beat (280 cm left a big boss's feet off the bottom). */
	static FCameraShot ComputeBossEntranceShot(const FVector &BodyCentre, float HalfHeight, const TArray<FVector> &Party, float VerticalHalfTan);
	/** S-92 (Q-S88): a Boss or MiniBoss-rank enemy opens on the code entrance even with no BossData. */
	static bool HasCodeEntrance(EEncounterRank Rank) { return Rank == EEncounterRank::Boss || Rank == EEncounterRank::MiniBoss; }
	// S-104: an enemy arming a charged skill (ActivationDelay > 0) gets a short push-in on it, its Gathering line in view, then
	// the turn view; like E33's framing of a big enemy charge-up, kept short (TODO: tune in PIE)
	static constexpr float ArmBeatSeconds = 0.9f;
	static constexpr float ArmBeatPushSeconds = 0.8f;
	static constexpr float ArmBeatStartFront = 550.0f;  // S-104b: the tester's numbers
	// S-107c: a front push (arm beat, boss entrance) ends with the whole subject at this share of the frame height, aimed at its
	// body centre (a fixed distance left a big boss's head mid-frame and its legs off the bottom)
	static constexpr float FitFrameHeightShare = 0.65f;
	/** ...and a big subject's push starts at least this far behind its end (the arm beat's old 550 to 250), still short of the party. */
	static constexpr float FitMinPushDistance = 300.0f;
	/** ...and frames a subject at least this tall (a capsule-less or flat one must not put the camera inside it). */
	static constexpr float FitMinHalfHeight = 50.0f;
	/** S-107d: the vertical view angle when the viewer's projection can't be read: PIE at 1080p showed the horizontal FOV kept. */
	static constexpr float FallbackAspectRatio = 16.0f / 9.0f;
	/** The arm turn itself, not its deferred fire; an enemy's (the party's own arm needs no tell); cinematics on. */
	static bool PlaysArmBeat(int32 ActivationDelay, bool bDeferredFire, bool bCasterIsEnemy, bool bCinematicsAllowed);
	/** S-107c: BodyCentre and HalfHeight from the caster's capsule; VerticalHalfTan for the shot's FOV. */
	static FCameraShot ComputeArmShot(const FVector &BodyCentre, float HalfHeight, const TArray<FVector> &Party, float VerticalHalfTan);
	/** S-107c: the tangent of half the vertical view angle for Fov at AspectRatio, with the horizontal or the vertical FOV kept. */
	static float GetVerticalHalfTan(float Fov, float AspectRatio, bool bKeepsHorizontalFov);
	/** S-107d: the same from the viewer's real projection (its M[1][1] at ViewFov), for a shot at ShotFov: whatever axis the
	 *  view keeps, both tangents scale with tan(FOV / 2). */
	static float VerticalHalfTanFromProjection(float ProjectionM11, float ViewFov, float ShotFov);
	/** S-107e: the vertical half-tan a combat lens (ShotFov, its own LensAspectRatio, unconstrained) renders at ViewSize, from the
	 *  engine's projection maths. UE 5.8 keeps the vertical FOV through the lens's aspect, not the viewport's, so reading the
	 *  viewer's projection before the combat camera took the view gave the field camera's (0.750 at its 4:3, not 0.562). */
	static float GetLensVerticalHalfTan(float ShotFov, float LensAspectRatio, FIntPoint ViewSize, EAspectRatioAxisConstraint AxisConstraint);
	/** S-107c: how far from a subject of HalfHeight the camera fills HeightShare of the frame height. */
	static float FrameFillDistance(float HalfHeight, float VerticalHalfTan, float HeightShare);
	/** The front push, shared: from StartFrontMax (capped short of the party) in to where the subject fills FitFrameHeightShare of
	 *  the frame, the camera level with BodyCentre and looking at it. */
	static FCameraShot ComputeFrontPushShot(const FVector &BodyCentre, float HalfHeight, const TArray<FVector> &Party, float VerticalHalfTan,
											float StartFrontMax, float PushSeconds);

	// D-078
	static bool ShouldPlayBossCinematic(bool bHasSequence, bool bHasLocalViewer, ESkillCinematics Setting, bool bMovementOff);

	// Q-401
	// Never a wide beat; only a turn change does the full move.
	static FSameTurnReturnPlan PlanSameTurnReturn(bool bActedSinceAsked, ECombatCameraMode Mode, ETurnViewStyle Style,
												  const FCombatCameraFrame &Frame);
};
static_assert(FCombatCameraRules::ArmBeatPushSeconds <= FCombatCameraRules::ArmBeatSeconds, "S-104: the arm push must end inside the beat");
