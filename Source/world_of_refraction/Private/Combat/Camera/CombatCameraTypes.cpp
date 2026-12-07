
#include "Combat/Camera/CombatCameraTypes.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Combat/Camera/CombatCinematicWindow.h"
#include "Combat/CombatNotify.h"
#include "Animation/AnimMontage.h"
#include "Combat/Camera/CameraFramingChecks.h"
#include "Camera/CameraTypes.h"
#include "Engine/EngineTypes.h"
#include "SceneView.h"

namespace CombatCameraOffsets
{
	// TODO: tune in PIE (B-157 camera rig pass).
	constexpr float CentredWideBack = 650.0f;
	constexpr float CentredWideHeight = 320.0f;
	// TODO: tune in PIE.
	constexpr float ShoulderBack = 250.0f;
	constexpr float ShoulderSide = 150.0f;
	constexpr float ShoulderHeight = 45.0f;
	// TODO: tune in PIE.
	constexpr float MenuStepCloser = 0.25f;
	constexpr float MenuStepLower = 0.3f;
	constexpr float TacticalSide = 1400.0f;
	constexpr float TacticalHeight = 550.0f;
	constexpr float HomeWideBack = 600.0f;
	constexpr float HomeWideHeight = 120.0f;
	constexpr float StaticBack = 1600.0f;
	constexpr float StaticHeight = 950.0f;
}

namespace CombatCameraShots
{
	// TODO: tune in PIE (B-157: Crown approves the patterns' look).
	constexpr float WindUpStartBack = 300.0f;
	constexpr float WindUpEndBack = 200.0f;
	constexpr float WindUpSide = 80.0f;
	constexpr float WindUpHeight = 120.0f;
	constexpr float WindUpSeconds = 1.2f;
	constexpr float CastBack = 380.0f;
	constexpr float CastHeight = 180.0f;
	constexpr float CastSide = 140.0f;
	constexpr float CastBlendSeconds = 0.35f;
	// TODO: tune.
	constexpr float RushStartBack = 420.0f;
	constexpr float RushSeconds = 0.25f;
	constexpr float RushMotionBlur = 0.8f;
	// TODO: tune.
	constexpr float ImpactSide = 260.0f;
	constexpr float ImpactSidePerGap = 0.6f;
	constexpr float ImpactFitPerGap = 0.9f;
	constexpr float ImpactThreeQuarterBack = 120.0f;
	constexpr float ImpactHeight = 40.0f;
	constexpr float ImpactBlendSeconds = 0.15f;
	// Q-403
	// TODO: tune.
	constexpr float ImpactFovPunch = 5.0f;
	constexpr float CritFovPunch = 10.0f;
	constexpr float ImpactShake = 0.25f;
	constexpr float CritShake = 0.6f;
	constexpr float SpreadBack = 600.0f;
	constexpr float SpreadHeight = 380.0f;
	constexpr float SpreadPullback = 1.6f;
	constexpr float SpreadBlendSeconds = 0.4f;
	constexpr float CloseScale = 0.75f;
	constexpr float WideScale = 1.4f;
	constexpr float BlendEaseExponent = 2.0f;
	constexpr float NamedAttackStartFront = 520.0f;
	constexpr float NamedAttackEndFront = 380.0f;
	constexpr float NamedAttackSide = 60.0f;
	constexpr float NamedAttackHeight = 110.0f;
	constexpr float NamedAttackLookHeight = 90.0f;
	constexpr float NamedAttackSeconds = 1.0f;
}

namespace CombatCameraStyles
{
	// Q-600
	// TODO: tune in PIE (Crown).
	constexpr float HitFovPunchSeconds = 0.1f;
	constexpr float ReleaseShoulderBack = 250.0f;
	constexpr float ReleaseShoulderSide = 70.0f;
	constexpr float ReleaseShoulderHeight = 90.0f;
	constexpr float ReleaseCreep = 30.0f;
	constexpr float ReleaseCreepSeconds = 1.5f;
	constexpr float ReleaseHitShake = 0.15f;
	constexpr float HeavyPushSeconds = 2.0f;
	constexpr float HeavyTargetBack = 350.0f;
	constexpr float HeavyTargetSide = 150.0f;
	constexpr float HeavyTargetHeight = 40.0f;
	constexpr float HeavyTargetLookHeight = 20.0f;
	constexpr float MeleeTargetBack = 230.0f;
	constexpr float MeleeTargetSide = 260.0f;
	constexpr float MeleeTargetHeight = 40.0f;
	constexpr float MeleeTargetLookHeight = 20.0f;
	constexpr float MeleeBehindAttacker = 80.0f;
	constexpr float AreaBack = 700.0f;
	constexpr float AreaHeight = 200.0f;
	constexpr float AreaSide = 200.0f;
	constexpr float AreaPullback = 1.6f;
	constexpr float SupportFrontDistance = 300.0f;
	constexpr float SupportFrontHeight = 40.0f;
	constexpr float SupportLookHeight = 20.0f;
	constexpr float SupportOrbitStart = 40.0f;
	constexpr float SupportOrbitEnd = 100.0f;
	constexpr float SupportWideBack = 550.0f;
	constexpr float SupportWideHeight = 180.0f;
	constexpr float SupportWidePullback = 1.6f;
	constexpr float SupportWideMaxGapShare = 0.7f;
}

namespace CombatCameraTargetView
{
	// Q-400
	// TODO: tune in PIE.
	constexpr float HealthBarHeadroom = 0.25f;
	constexpr float MinTargetHeight = 100.0f;
	constexpr float MediumShotFill = 0.6f;
	constexpr float MediumShotMinDistance = 250.0f;
	constexpr float MediumShotSide = 0.35f;
	constexpr float MediumShotRise = 0.15f;
	constexpr float ReaimFraction = 0.35f;
	// Q-600f
	constexpr float ShoulderTurnFraction = 1.0f;
	constexpr float ReaimBlendSeconds = 0.15f;
}

namespace CombatCameraIntelView
{
	// D-262
	// TODO: tune in PIE.
	constexpr float CloserThanTargetView = 0.75f;
	constexpr float MinDistance = 200.0f;
	// D-262
	constexpr float SubjectScreenX = -CameraFraming::THIRD_LINE;
	// TODO: tune in PIE.
	constexpr float HigherRise = 0.4f;
	constexpr float OnSubjectWidth = 0.3f;
	constexpr int32 OnSubjectWeight = 3;

	int32 ScoreForeground(const FTransform &View, float SubjectDepth, const TArray<FVector> &OtherBodies)
	{
		int32 Score = 0;
		for (const FVector &Body : OtherBodies)
		{
			const float Depth = FVector::DotProduct(Body - View.GetLocation(), View.GetRotation().GetForwardVector());
			FVector2D Screen;
			if (Depth >= SubjectDepth || !CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Body, Screen))
			{
				continue;
			}
			if (Screen.X < -1.0f || Screen.X >= CameraFraming::THIRD_LINE || FMath::Abs(Screen.Y) > 1.0f)
			{
				continue;
			}
			Score += FMath::Abs(Screen.X - SubjectScreenX) < OnSubjectWidth ? OnSubjectWeight : 1;
		}
		return Score;
	}
}

namespace CombatCameraWindow
{
	constexpr float MinPlayRate = FCombatCameraRules::MinPlayRate;
	constexpr float ReturnLegRate = FCombatCameraRules::ReturnLegRate;
}

namespace
{
	FTransform LookFrom(const FVector &Location, const FVector &Target)
	{
		return FTransform((Target - Location).Rotation(), Location);
	}
}

namespace CombatCameraTurnFit
{
	// S-18 (D-074, Crown 2026-12-01: "see all of the characters at one time"): the turn view keeps its style's
	// place when everything fits, else pulls its offset out by FIT_STEP at a time (rising as it goes) until every
	// enemy and the hero are on screen; party mates join when that stays within MAX_MATE_FIT_SCALE. TODO: tune in PIE.
	// TODO: the pulled-out place is not checked against walls (CameraFraming::IsCameraClear needs the world).
	constexpr float FIT_STEP = 0.1f;
	constexpr int32 MAX_ENEMY_FIT_STEPS = 50;  // 6x the style's offset
	constexpr int32 MAX_MATE_FIT_STEPS = 10;   // 2x
	constexpr float FIT_RISE_PER_SCALE = 80.0f;
	constexpr float FIT_SCREEN_MARGIN = 0.1f;

	bool AllOnScreen(const FTransform &View, const TArray<FVector> &Points, float Fov = FCombatCameraRules::DefaultFieldOfView)
	{
		return !Points.ContainsByPredicate([&View, Fov](const FVector &Point)
			{ return !CameraFraming::IsOnScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Point, FIT_SCREEN_MARGIN); });
	}

	// S-117: the hero's feet and head (its centre when the frame has no height)
	TArray<FVector> GetFocusBody(const FCombatCameraFrame &Frame)
	{
		if (Frame.FocusHalfHeight <= 0.0f)
		{
			return {Frame.Focus};
		}
		const FVector Half = FVector::UpVector * Frame.FocusHalfHeight;
		return {Frame.Focus - Half, Frame.Focus + Half};
	}

	float GetHeroScreenX(const FTransform &View, float Fov, const FVector &Focus)
	{
		FVector2D Screen;
		return CameraFraming::ProjectToScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Focus, Screen) ? static_cast<float>(Screen.X) : 0.0f;
	}

	FTransform FitTurnView(const FCombatCameraFrame &Frame, const FVector &Location, const FVector &LookAt)
	{
		const FVector Offset = Location - Frame.Focus;
		const FVector Flat(Offset.X, Offset.Y, 0.0f);
		auto ViewAt = [&](int32 Steps)
		{
			const float Scale = 1.0f + Steps * FIT_STEP;
			return LookFrom(Frame.Focus + Flat * Scale + FVector::UpVector * (Offset.Z + (Scale - 1.0f) * FIT_RISE_PER_SCALE), LookAt);
		};

		TArray<FVector> Needed = Frame.Enemies;
		Needed.Append(GetFocusBody(Frame));  // S-117: the whole hero
		int32 Steps = 0;
		while (Steps < MAX_ENEMY_FIT_STEPS && !AllOnScreen(ViewAt(Steps), Needed))
		{
			++Steps;
		}
		Needed.Append(Frame.PartyMates);
		for (int32 WithMates = Steps; WithMates <= MAX_MATE_FIT_STEPS; ++WithMates)
		{
			const FTransform View = ViewAt(WithMates);
			if (AllOnScreen(View, Needed))
			{
				return View;
			}
		}
		return ViewAt(Steps);
	}
}

ECombatCameraMode FCombatCameraRules::SelectMode(bool bActorIsViewers, bool bSequencePlaying, bool bMovementOff)
{
	if (bMovementOff)
	{
		return ECombatCameraMode::Static;
	}
	if (bSequencePlaying)
	{
		return ECombatCameraMode::Action;
	}
	return bActorIsViewers ? ECombatCameraMode::Turn : ECombatCameraMode::NotYourTurn;
}

bool FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics Setting, bool bMovementOff, bool bCasterIsEnemy, bool bEnemyCinematicsOn)
{
	const bool bCinematicsOn = Setting == ESkillCinematics::On || (Setting == ESkillCinematics::FollowCameraMovement && !bMovementOff);
	return bCinematicsOn && (!bCasterIsEnemy || bEnemyCinematicsOn);
}

ECameraTemplateKind FCombatCameraRules::TemplateKindFor(const USkillDataBase *Skill, EActionType ActionType)
{
	if (ActionType == EActionType::Spell)
	{
		return ECameraTemplateKind::Spell;
	}
	return (Skill && Skill->ExecutionType == EAbilityExecutionType::Ranged) ? ECameraTemplateKind::Ranged
																			  : ECameraTemplateKind::Melee;
}

FTransform FCombatCameraRules::ComputeView(ECombatCameraMode Mode, ETurnViewStyle Style, const FCombatCameraFrame &Frame, int32 MenuDepth)
{
	using namespace CombatCameraOffsets;
	const FVector Forward = Frame.TowardEnemies.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);

	switch (Mode)
	{
	case ECombatCameraMode::Turn:
		return ComputeTurnView(Style, Frame, MenuDepth);
	case ECombatCameraMode::NotYourTurn:
	{
		const FVector Wide = ComputeWideView(Frame).GetLocation();
		return LookFrom(FMath::Lerp(Wide, Frame.Focus, EnemyPushInFraction), Frame.Focus);
	}
	case ECombatCameraMode::Static:
		return LookFrom(Frame.ArenaCentre - Forward * StaticBack + FVector::UpVector * StaticHeight, Frame.ArenaCentre);
	case ECombatCameraMode::Action:
	case ECombatCameraMode::None:
	default:
		return LookFrom(Frame.Focus - Forward * CentredWideBack + FVector::UpVector * CentredWideHeight, Frame.EnemyCentre);
	}
}

float FCombatCameraRules::ComputeTurnFieldOfView(const FCombatCameraFrame &Frame, const FTransform &View, bool bHoldHeroInBand)
{
	using namespace CombatCameraTurnFit;
	TArray<FVector> Needed = Frame.Enemies;
	Needed.Append(GetFocusBody(Frame));
	TArray<FVector> WithMates = Needed;
	WithMates.Append(Frame.PartyMates);
	const TArray<FVector> &Fitted = AllOnScreen(View, WithMates) ? WithMates : Needed;
	for (float Fov = TurnFieldOfViewFloor; Fov < DefaultFieldOfView; Fov += TurnFieldOfViewStep)
	{
		if (AllOnScreen(View, Fitted, Fov) && (!bHoldHeroInBand || GetHeroScreenX(View, Fov, Frame.Focus) >= -TurnHeroBandOuter))
		{
			return Fov;
		}
	}
	return DefaultFieldOfView;
}

float FCombatCameraRules::GetHeightShare(const FTransform &View, const FVector &BodyCentre, float HalfHeight, float VerticalHalfTan)
{
	const float Depth = FVector::DotProduct(BodyCentre - View.GetLocation(), View.GetRotation().GetForwardVector());
	return Depth > UE_KINDA_SMALL_NUMBER ? HalfHeight / (Depth * FMath::Max(VerticalHalfTan, UE_KINDA_SMALL_NUMBER)) : 0.0f;
}

FTransform FCombatCameraRules::ComputeWideView(const FCombatCameraFrame &Frame)
{
	using namespace CombatCameraOffsets;
	const FVector Forward = Frame.TowardEnemies.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector ViewerSide = Frame.ArenaCentre * 2.0f - Frame.EnemyCentre;
	return LookFrom(ViewerSide - Forward * HomeWideBack + FVector::UpVector * HomeWideHeight, Frame.EnemyCentre);
}

FTransform FCombatCameraRules::ComputeTurnView(ETurnViewStyle Style, const FCombatCameraFrame &Frame, int32 MenuDepth)
{
	using namespace CombatCameraOffsets;
	const FVector Forward = Frame.TowardEnemies.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);

	FVector Location = Frame.Focus;
	FVector LookAt = Frame.EnemyCentre;
	switch (Style)
	{
	case ETurnViewStyle::OverTheShoulder:
	{
		const FVector Aim = (Frame.EnemyCentre - Frame.Focus).GetSafeNormal2D(UE_SMALL_NUMBER, Forward);
		const FVector AimRight = FVector::CrossProduct(FVector::UpVector, Aim);
		Location = Frame.Focus - Aim * ShoulderBack + AimRight * ShoulderSide + FVector::UpVector * ShoulderHeight;
		break;
	}
	case ETurnViewStyle::Tactical:
		LookAt = (Frame.Focus + Frame.EnemyCentre) * 0.5f;
		Location = LookAt + Right * TacticalSide + FVector::UpVector * TacticalHeight;
		break;
	case ETurnViewStyle::CentredWide:
	default:
		Location = Frame.Focus - Forward * CentredWideBack + FVector::UpVector * CentredWideHeight;
		break;
	}

	if (FMath::Clamp(MenuDepth, 0, MaxMenuDepth) > 0)
	{
		const FVector FromCharacter = Location - Frame.Focus;
		const FVector Horizontal(FromCharacter.X, FromCharacter.Y, 0.0f);
		Location = Frame.Focus + Horizontal * (1.0f - MenuStepCloser) + FVector::UpVector * FromCharacter.Z * (1.0f - MenuStepLower);
	}
	return CombatCameraTurnFit::FitTurnView(Frame, Location, LookAt);
}

FVector FCombatCameraRules::GetTargetHealthBarPoint(const FVector &TargetFeet, float TargetHeight)
{
	using namespace CombatCameraTargetView;
	return TargetFeet + FVector::UpVector * FMath::Max(TargetHeight, MinTargetHeight) * (1.0f + HealthBarHeadroom);
}

float FCombatCameraRules::GetTargetViewBlendSeconds(ETurnViewStyle Style)
{
	return CombatCameraTargetView::ReaimBlendSeconds;
}

namespace
{
	FTransform ComputeFrontMediumShot(const FCombatCameraFrame &Frame, const FVector &TargetFeet, float TargetHeight)
	{
		using namespace CombatCameraTargetView;
		const float FramedHeight = FMath::Max(TargetHeight, MinTargetHeight) * (1.0f + HealthBarHeadroom);
		const FVector AimPoint = TargetFeet + FVector::UpVector * FramedHeight * 0.5f;
		const FVector Forward = Frame.TowardEnemies.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		const bool bOnEnemySide = FVector::DotProduct(TargetFeet - Frame.ArenaCentre, Forward) >= 0.0f;
		const FVector Facing = bOnEnemySide ? -Forward : Forward;
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
		const float VerticalHalfTan = FMath::Tan(FMath::DegreesToRadians(FCombatCameraRules::DefaultFieldOfView * 0.5f)) / CameraFraming::DEFAULT_ASPECT;
		const float Distance = FMath::Max(FramedHeight * 0.5f / (VerticalHalfTan * MediumShotFill), MediumShotMinDistance);
		const FVector Location = AimPoint + (Facing + Side * MediumShotSide + FVector::UpVector * MediumShotRise) * Distance;
		return LookFrom(Location, AimPoint);
	}
}

FTransform FCombatCameraRules::ComputeTargetView(ETurnViewStyle Style, const FCombatCameraFrame &Frame, const FVector &TargetFeet, float TargetHeight,
												 int32 MenuDepth, int32 TargetCount)
{
	return ComputeTargetViewFrom(Style, Frame, ComputeTurnView(Style, Frame, MenuDepth), TargetFeet, TargetHeight, TargetCount);
}

FTransform FCombatCameraRules::ComputeTargetViewFrom(ETurnViewStyle Style, const FCombatCameraFrame &Frame, const FTransform &TurnView,
													 const FVector &TargetFeet, float TargetHeight, int32 TargetCount)
{
	using namespace CombatCameraTargetView;
	if (TargetCount < MinTargetsForTargetView)
	{
		return TurnView;
	}
	const float FramedHeight = FMath::Max(TargetHeight, MinTargetHeight) * (1.0f + HealthBarHeadroom);
	const FVector AimPoint = TargetFeet + FVector::UpVector * FramedHeight * 0.5f;

	const float TurnFraction = Style == ETurnViewStyle::OverTheShoulder ? ShoulderTurnFraction : ReaimFraction;
	const FVector Location = TurnView.GetLocation();
	const FVector TurnAim = TurnView.GetRotation().Vector();
	const FVector ToTarget = (AimPoint - Location).GetSafeNormal(UE_SMALL_NUMBER, TurnAim);
	const FVector Aim = (TurnAim * (1.0f - TurnFraction) + ToTarget * TurnFraction).GetSafeNormal(UE_SMALL_NUMBER, TurnAim);
	if (Style != ETurnViewStyle::OverTheShoulder)
	{
		return FTransform(Aim.Rotation(), Location);
	}
	const float VerticalHalfTan = FMath::Tan(FMath::DegreesToRadians(DefaultFieldOfView * 0.5f)) / CameraFraming::DEFAULT_ASPECT;
	const float FitDistance = FramedHeight * 0.5f / (VerticalHalfTan * MediumShotFill);
	const float StepBack = FMath::Max(0.0f, FitDistance - static_cast<float>(FVector::Dist(Location, AimPoint)));
	return FTransform(Aim.Rotation(), Location - Aim * StepBack);
}

FTransform FCombatCameraRules::ComputeIntelView(const FCombatCameraFrame &Frame, const FVector &SubjectFeet, float SubjectHeight,
												  const TArray<FVector> &OtherBodies)
{
	using namespace CombatCameraIntelView;
	const FTransform Front = ComputeFrontMediumShot(Frame, SubjectFeet, SubjectHeight);
	const float FramedHeight = FMath::Max(SubjectHeight, CombatCameraTargetView::MinTargetHeight) * (1.0f + CombatCameraTargetView::HealthBarHeadroom);
	const FVector AimPoint = SubjectFeet + FVector::UpVector * FramedHeight * 0.5f;
	const FVector FromAim = Front.GetLocation() - AimPoint;
	const float Distance = FMath::Max(FromAim.Size() * CloserThanTargetView, MinDistance);
	const float HorizontalHalfTan = FMath::Tan(FMath::DegreesToRadians(DefaultFieldOfView * 0.5f));

	const FVector Forward = Frame.TowardEnemies.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector Mirrored = FromAim - Side * FVector::DotProduct(FromAim, Side) * 2.0f;
	const FVector Higher = FVector::UpVector * FromAim.Size() * HigherRise;
	FTransform Best;
	int32 BestScore = TNumericLimits<int32>::Max();
	for (const FVector &Offset : {FromAim, Mirrored, FromAim + Higher, Mirrored + Higher})
	{
		const FVector Back = Offset.GetSafeNormal(UE_SMALL_NUMBER, FromAim.GetSafeNormal());
		const FTransform Aimed = LookFrom(AimPoint + Back * Distance, AimPoint);
		const FVector Slide = Aimed.GetRotation().GetRightVector() * (-SubjectScreenX * Distance * HorizontalHalfTan);
		const FTransform View(Aimed.GetRotation(), Aimed.GetLocation() + Slide);
		const int32 Score = ScoreForeground(View, Distance, OtherBodies);
		if (Score < BestScore)
		{
			Best = View;
			BestScore = Score;
		}
		if (Score == 0)
		{
			break;
		}
	}
	return Best;
}

#define LOCTEXT_NAMESPACE "CombatCameraSettings"

FText FCombatCameraRules::GetTurnViewSettingName()
{
	return LOCTEXT("TurnViewSetting", "Turn View");
}

FText FCombatCameraRules::GetTurnViewStyleName(ETurnViewStyle Style)
{
	switch (Style)
	{
	case ETurnViewStyle::OverTheShoulder:
		return LOCTEXT("TurnViewOverTheShoulder", "Over the Shoulder");
	case ETurnViewStyle::Tactical:
		return LOCTEXT("TurnViewTactical", "Tactical");
	case ETurnViewStyle::CentredWide:
	default:
		return LOCTEXT("TurnViewCentredWide", "Centred Wide");
	}
}

namespace ScreenShakeScales
{
	constexpr float FULL = 1.0f;
	constexpr float REDUCED = 0.5f;
	constexpr float OFF = 0.0f;
}

FText FCombatCameraRules::GetScreenShakeSettingName()
{
	return LOCTEXT("ScreenShakeSetting", "Screen shake");
}

FText FCombatCameraRules::GetScreenShakeLevelName(EScreenShakeLevel Level)
{
	switch (Level)
	{
	case EScreenShakeLevel::Reduced:
		return LOCTEXT("ScreenShakeReduced", "Reduced");
	case EScreenShakeLevel::Off:
		return LOCTEXT("ScreenShakeOff", "Off");
	case EScreenShakeLevel::Full:
	default:
		return LOCTEXT("ScreenShakeFull", "Full");
	}
}

float FCombatCameraRules::GetScreenShakeScale(EScreenShakeLevel Level)
{
	switch (Level)
	{
	case EScreenShakeLevel::Reduced:
		return ScreenShakeScales::REDUCED;
	case EScreenShakeLevel::Off:
		return ScreenShakeScales::OFF;
	case EScreenShakeLevel::Full:
	default:
		return ScreenShakeScales::FULL;
	}
}

#undef LOCTEXT_NAMESPACE

FCinematicWindowTiming FCombatCameraRules::ReadWindowTiming(const USkillDataBase *Skill, float PlayRate, bool bSkipRitualLeg)
{
	FCinematicWindowTiming Timing;
	if (!Skill || !Skill->SkillMontage)
	{
		return Timing;
	}
	// TODO: per-action ActionMods also scale the runner's rate; the caller passes BaseAnimSpeed × the speed stat.
	const float Rate = FMath::Max(CombatCameraWindow::MinPlayRate, PlayRate);
	struct FLeg
	{
		const UAnimMontage *Montage;
		float Rate;
		bool bDash = false;  // S-115: the approach leg; the runner ignores its own hits
	};
	const FLeg Legs[] = {{bSkipRitualLeg ? nullptr : Skill->RitualCastMontage, Rate},
						 {Skill->ApproachMontage, Rate, true},
						 {Skill->SkillMontage, Rate},
						 {Skill->ReturnMontage, CombatCameraWindow::ReturnLegRate}};
	float Offset = 0.0f;
	for (const FLeg &Leg : Legs)
	{
		if (!Leg.Montage)
		{
			continue;
		}
		for (const FAnimNotifyEvent &Event : Leg.Montage->Notifies)
		{
			if (!Timing.bHasAuthoredWindow && Cast<UCombatCinematicWindow>(Event.NotifyStateClass))
			{
				Timing.bHasAuthoredWindow = true;
				Timing.AuthoredStart = Offset + Event.GetTriggerTime() / Leg.Rate;
				Timing.AuthoredEnd = Offset + Event.GetEndTriggerTime() / Leg.Rate;
			}
			const UCombatNotify *Notify = Cast<UCombatNotify>(Event.Notify);
			if (Notify && !Leg.bDash && (Notify->Family == ECombatNotifyFamily::Impact || Notify->Family == ECombatNotifyFamily::Cast))
			{
				const float Defendable = FMath::Max(0.0f, Offset + Event.GetTriggerTime() / Leg.Rate - Notify->TelegraphLeadSeconds);
				Timing.FirstDefendable = Timing.bHasDefendable ? FMath::Min(Timing.FirstDefendable, Defendable) : Defendable;
				Timing.bHasDefendable = true;
			}
		}
		Offset += Leg.Montage->GetPlayLength() / Leg.Rate;
		if (Leg.Montage == Skill->RitualCastMontage && !bSkipRitualLeg)
		{
			Timing.bHasWindUpEnd = true;
			Timing.WindUpEnd = Offset;
		}
	}
	return Timing;
}

bool FCombatCameraRules::ResolveWindowEnd(const FCinematicWindowTiming &Timing, float &OutWindowEnd)
{
	if (!Timing.bHasAuthoredWindow && !Timing.bHasDefendable)
	{
		return false;
	}
	float End = Timing.bHasAuthoredWindow ? Timing.AuthoredEnd
			  : Timing.bHasWindUpEnd	  ? Timing.WindUpEnd
										  : Timing.FirstDefendable;
	if (Timing.bHasDefendable)
	{
		End = FMath::Min(End, Timing.FirstDefendable - MinDefenseReadSeconds);
	}
	OutWindowEnd = FMath::Max(0.0f, End);
	return true;
}

ECombatCameraMode FCombatCameraRules::SelectHandOffMode(bool bViewerDefends, bool bSequencePlaying, bool bMovementOff)
{
	if (bMovementOff)
	{
		return ECombatCameraMode::Static;
	}
	if (bViewerDefends)
	{
		return ECombatCameraMode::Defence;
	}
	return bSequencePlaying ? ECombatCameraMode::Action : ECombatCameraMode::NotYourTurn;
}

namespace CombatCameraDefence
{
	// Q-402
	// TODO: tune in PIE (B-157).
	constexpr float CameraHeight = 20.0f;
	constexpr float AimHeight = 0.0f;  // S-119: at the fighters' middles (actor locations), so they sit mid-frame; 50 put them ~62% down
	constexpr float SwingTowardDefendersDegrees = 20.0f;
	constexpr float WeaponSideSign = 1.0f;
	constexpr float TwoShotPadding = 150.0f;
	constexpr float WidePadding = 220.0f;
	constexpr float TwoShotMinDistance = 450.0f;
	constexpr float WideMinDistance = 700.0f;
	constexpr float FitMargin = 0.15f;
	// S-119: a two-shot as they stand (ranged) swings behind the defender's shoulder until the defender reads this large
	constexpr float DefenderMinShare = 0.3f;
	// S-119b: and no larger than this, so a nearer pair doesn't swing the defender into the lens (800 cm apart, 75 degrees: 52%, its head cut)
	constexpr float DefenderMaxShare = 0.4f;  // TODO: tune in PIE
	constexpr float DefenderBodyHalfHeight = 88.0f;  // TODO: the defender's own capsule; positions are body middles
	constexpr float SwingStepDegrees = 5.0f;
	constexpr float MostSwingDegrees = 75.0f;
	// S-119b: a body's half width, for whether one in front of the attacker hides it. TODO: the bodies' own capsules
	constexpr float BodyHalfWidth = 45.0f;

	// S-119b: Body stands between the camera and the attacker and their silhouettes overlap across the frame
	bool HidesAttacker(const FTransform &View, const FVector &Attacker, const FVector &Body)
	{
		const FVector Forward = View.GetRotation().GetForwardVector();
		const float AttackerDepth = FVector::DotProduct(Attacker - View.GetLocation(), Forward);
		const float BodyDepth = FVector::DotProduct(Body - View.GetLocation(), Forward);
		FVector2D AttackerScreen;
		FVector2D BodyScreen;
		if (BodyDepth >= AttackerDepth ||
			!CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Attacker, AttackerScreen) ||
			!CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Body, BodyScreen))
		{
			return false;
		}
		const float HalfTan = FMath::Tan(FMath::DegreesToRadians(FCombatCameraRules::DefaultFieldOfView * 0.5f));
		const float Overlap = (BodyHalfWidth / AttackerDepth + BodyHalfWidth / BodyDepth) / HalfTan;
		return FMath::Abs(AttackerScreen.X - BodyScreen.X) < Overlap;
	}
}

FTransform FCombatCameraRules::ComputeDefenceView(const TArray<FVector> &Defenders, const FVector &Attacker, const TArray<FVector> &OtherBodies,
												  bool *OutOverShoulder)
{
	if (OutOverShoulder)
	{
		*OutOverShoulder = false;
	}
	using namespace CombatCameraDefence;
	FVector DefenderCentre = Attacker - FVector::ForwardVector * TwoShotMinDistance;
	if (!Defenders.IsEmpty())
	{
		DefenderCentre = FVector::ZeroVector;
		for (const FVector &Defender : Defenders)
		{
			DefenderCentre += Defender;
		}
		DefenderCentre /= Defenders.Num();
	}
	const FVector Axis = (Attacker - DefenderCentre).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector WeaponSide = FVector::CrossProduct(FVector::UpVector, -Axis) * WeaponSideSign;
	const auto FitAtSwing = [&](float SwingDegrees, float SideSign = 1.0f)
	{
		const float Swing = FMath::DegreesToRadians(SwingDegrees);
		const FVector Look = (Axis * FMath::Sin(Swing) - WeaponSide * SideSign * FMath::Cos(Swing)).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::RightVector);
		const FVector Across = FVector::CrossProduct(FVector::UpVector, Look);

		TArray<FVector> Points = Defenders;
		Points.Add(Attacker);
		FVector Mid = (DefenderCentre + Attacker) * 0.5f;
		float MinAcross = TNumericLimits<float>::Max();
		float MaxAcross = TNumericLimits<float>::Lowest();
		for (const FVector &Point : Points)
		{
			const float Offset = FVector::DotProduct(Point - Mid, Across);
			MinAcross = FMath::Min(MinAcross, Offset);
			MaxAcross = FMath::Max(MaxAcross, Offset);
		}
		Mid += Across * ((MinAcross + MaxAcross) * 0.5f);

		const bool bWide = Defenders.Num() > 1;
		const float Padding = bWide ? WidePadding : TwoShotPadding;
		const float HalfTan = FMath::Tan(FMath::DegreesToRadians(DefaultFieldOfView * 0.5f)) * (1.0f - FitMargin);
		float Distance = bWide ? WideMinDistance : TwoShotMinDistance;
		for (const FVector &Point : Points)
		{
			const FVector Offset = Point - Mid;
			const float AcrossDistance = FMath::Abs(FVector::DotProduct(Offset, Across));
			const float Depth = FVector::DotProduct(Offset, Look);
			Distance = FMath::Max(Distance, (AcrossDistance + Padding) / HalfTan - Depth);
		}
		return LookFrom(Mid - Look * Distance + FVector::UpVector * CameraHeight, Mid + FVector::UpVector * AimHeight);
	};

	FTransform View = FitAtSwing(SwingTowardDefendersDegrees);
	const float VerticalHalfTan = GetVerticalHalfTan(DefaultFieldOfView, FallbackAspectRatio, /*bKeepsHorizontalFov=*/true);
	if (Defenders.Num() == 1 && GetHeightShare(View, Defenders[0], DefenderBodyHalfHeight, VerticalHalfTan) < DefenderMinShare)
	{
		// S-119 (the brain, reference default: Expedition 33's incoming-projectile view): far apart, side-on leaves both small
		// (1450 cm: 16% and 11%), so the shot is defender-weighted; the fit keeps the attacker, and so its shot's path, in frame.
		// S-119b: over the shoulder, not just the first angle where the defender reads 30% (S-119's PIE: a rear three-quarter side
		// view): the widest swing where the defender reads 30-40% and no one, the defender included, hides the attacker; blocked on the
		// weapon side, the other shoulder. Failing that, the widest that reads 30-40%, then the widest that reads 30%
		TArray<FVector> Blockers = OtherBodies;
		Blockers.Add(Defenders[0]);
		constexpr int32 NoPick = 3;
		int32 BestRank = NoPick;
		View = FitAtSwing(MostSwingDegrees);
		for (const float SideSign : {1.0f, -1.0f})
		{
			for (float Swing = MostSwingDegrees; Swing > SwingTowardDefendersDegrees && BestRank > 0; Swing -= SwingStepDegrees)
			{
				const FTransform Candidate = FitAtSwing(Swing, SideSign);
				const float Share = GetHeightShare(Candidate, Defenders[0], DefenderBodyHalfHeight, VerticalHalfTan);
				if (Share < DefenderMinShare)
				{
					continue;
				}
				const bool bInBand = Share <= DefenderMaxShare;
				const bool bClear = !Blockers.ContainsByPredicate([&](const FVector &Body) { return HidesAttacker(Candidate, Attacker, Body); });
				const int32 Rank = bInBand && bClear ? 0 : bInBand ? 1 : 2;
				if (Rank < BestRank)
				{
					BestRank = Rank;
					View = Candidate;
				}
			}
		}
		if (OutOverShoulder)
		{
			*OutOverShoulder = true;
		}
	}
	return View;
}

FCameraShot FCombatCameraRules::ComputeDefendShot(const TArray<FVector> &Defenders, const FVector &Attacker, const TArray<FVector> &OtherBodies,
												  bool *OutOverShoulder)
{
	// Q-604d
	FCameraShot Shot;
	Shot.End = ComputeDefenceView(Defenders, Attacker, OtherBodies, OutOverShoulder);
	Shot.Start = Shot.End;
	Shot.BlendSeconds = 0.0f;
	Shot.bCut = true;
	Shot.FieldOfView = DefaultFieldOfView;
	return Shot;
}

bool FCombatCameraRules::UsesDefendCamera(bool bCasterIsEnemy, ECameraShotMoment Opening, bool bOnlyPartyTargets)
{
	return bCasterIsEnemy && bOnlyPartyTargets && Opening != ECameraShotMoment::NamedAttack;
}

TOptional<float> FCombatCameraRules::GetDefendTurnWait(bool bDefendShowing, bool bHitLanded, float SecondsSinceHit)
{
	if (!bDefendShowing)
	{
		return 0.0f;
	}
	if (!bHitLanded)
	{
		return {};
	}
	return FMath::Max(0.0f, DefendHitHoldSeconds - SecondsSinceHit);
}

FCameraShot FCombatCameraRules::SteadyForDefence(const FCameraShot &Shot, bool bViewerDefending)
{
	FCameraShot Out = Shot;
	if (bViewerDefending)
	{
		Out.ShakeScale = 0.0f;
		Out.FieldOfView = DefaultFieldOfView;
		Out.MotionBlur = 0.0f;
		Out.FovPunch = 0.0f;
		Out.FovPunchSeconds = 0.0f;
	}
	return Out;
}

bool FCombatCameraRules::UsesShotPatterns(const USkillDataBase *Skill, bool bCasterIsEnemy)
{
	if (!Skill)
	{
		return false;
	}
	return Skill->CameraSequence.IsNull() || !PlaysStandardShots(GetCameraStyle(Skill, bCasterIsEnemy));
}

bool FCombatCameraRules::PlaysStandardShots(ESkillCameraStyle Style)
{
	return Style == ESkillCameraStyle::Standard || Style == ESkillCameraStyle::Cinematic;
}

bool FCombatCameraRules::FollowsLeapHome(bool bShotPlaying, bool bIsShotCaster, bool bEnemyCaster)
{
	return bShotPlaying && bIsShotCaster && !bEnemyCaster;
}

FTurnChangePlan FCombatCameraRules::PlanLeapHome(ETurnViewStyle Style, const FCombatCameraFrame &HomeFrame)
{
	return PlanTurnChange(/*bSomeoneActed=*/true, ECombatCameraMode::Turn, Style, HomeFrame);
}

float FCombatCameraRules::GetFollowHomeSeconds(const UAnimMontage *ReturnMontage, float PlayRate)
{
	return ReturnMontage ? ReturnMontage->GetPlayLength() / FMath::Max(MinPlayRate, PlayRate) : FollowHomeFallbackSeconds;
}

float FCombatCameraRules::GetActionEndHold(bool bPartyCaster, bool bPlayedShots)
{
	return bPartyCaster && bPlayedShots ? ActionEndHoldSeconds : 0.0f;
}

ESkillCameraStyle FCombatCameraRules::GetCameraStyle(const USkillDataBase *Skill, bool bCasterIsEnemy)
{
	return Skill && !bCasterIsEnemy ? Skill->CameraStyle : ESkillCameraStyle::Standard;
}

ESkillCameraStyle FCombatCameraRules::GetStyleForDash(ESkillCameraStyle Style, bool bDashes)
{
	return Style == ESkillCameraStyle::HeavyWindUp && bDashes ? ESkillCameraStyle::MeleeRush : Style;
}

ECameraShotMoment FCombatCameraRules::ImpactMomentFor(int32 TargetCount)
{
	return TargetCount > 1 ? ECameraShotMoment::Spread : ECameraShotMoment::Impact;
}

FCameraShot FCombatCameraRules::ComputeBossEntranceShot(const FVector &BodyCentre, float HalfHeight, const TArray<FVector> &Party,
														float VerticalHalfTan)
{
	return ComputeFrontPushShot(BodyCentre, HalfHeight, Party, VerticalHalfTan, BossEntranceStartFront, BossEntrancePushSeconds);
}

bool FCombatCameraRules::PlaysArmBeat(int32 ActivationDelay, bool bDeferredFire, bool bCasterIsEnemy, bool bCinematicsAllowed)
{
	return ActivationDelay > 0 && !bDeferredFire && bCasterIsEnemy && bCinematicsAllowed;
}

FCameraShot FCombatCameraRules::ComputeArmShot(const FVector &BodyCentre, float HalfHeight, const TArray<FVector> &Party, float VerticalHalfTan)
{
	return ComputeFrontPushShot(BodyCentre, HalfHeight, Party, VerticalHalfTan, ArmBeatStartFront, ArmBeatPushSeconds);
}

float FCombatCameraRules::GetVerticalHalfTan(float Fov, float AspectRatio, bool bKeepsHorizontalFov)
{
	const float HalfTan = FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f));
	return bKeepsHorizontalFov ? HalfTan / FMath::Max(AspectRatio, UE_KINDA_SMALL_NUMBER) : HalfTan;
}

float FCombatCameraRules::VerticalHalfTanFromProjection(float ProjectionM11, float ViewFov, float ShotFov)
{
	const float ViewHalfTan = FMath::Tan(FMath::DegreesToRadians(ViewFov * 0.5f));
	return FMath::Tan(FMath::DegreesToRadians(ShotFov * 0.5f)) / FMath::Max(ProjectionM11 * ViewHalfTan, UE_KINDA_SMALL_NUMBER);
}

float FCombatCameraRules::GetLensVerticalHalfTan(float ShotFov, float LensAspectRatio, FIntPoint ViewSize, EAspectRatioAxisConstraint AxisConstraint)
{
	if (ViewSize.X <= 0 || ViewSize.Y <= 0)
	{
		return GetVerticalHalfTan(ShotFov, FallbackAspectRatio, /*bKeepsHorizontalFov=*/true);
	}
	FMinimalViewInfo Lens;
	Lens.FOV = ShotFov;
	Lens.AspectRatio = LensAspectRatio;
	Lens.bConstrainAspectRatio = false;  // as UCombatCameraComponent::ShowView
	FSceneViewProjectionData Projection;
	Projection.SetViewRectangle(FIntRect(FIntPoint::ZeroValue, ViewSize));
	FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(Lens, AxisConstraint, Projection.GetViewRect(), Projection);
	const double M11 = Projection.ProjectionMatrix.M[1][1];
	return M11 > 0.0 ? static_cast<float>(1.0 / M11) : GetVerticalHalfTan(ShotFov, FallbackAspectRatio, /*bKeepsHorizontalFov=*/true);
}

float FCombatCameraRules::FrameFillDistance(float HalfHeight, float VerticalHalfTan, float HeightShare)
{
	return HalfHeight / FMath::Max(HeightShare * VerticalHalfTan, UE_KINDA_SMALL_NUMBER);
}

FCameraShot FCombatCameraRules::ComputeFrontPushShot(const FVector &BodyCentre, float HalfHeight, const TArray<FVector> &Party,
													 float VerticalHalfTan, float StartFrontMax, float PushSeconds)
{
	using namespace CombatCameraShots;
	const FVector &Subject = BodyCentre;
	// S-107c: level with the body centre, so the subject sits centred with its feet in frame; the side offset counts in the distance
	const float Distance = FrameFillDistance(FMath::Max(HalfHeight, FitMinHalfHeight), VerticalHalfTan, FitFrameHeightShare);
	const float EndFront = FMath::Sqrt(FMath::Max(FMath::Square(Distance) - FMath::Square(NamedAttackSide), 0.0f));
	FVector PartyCentre = Subject + FVector::ForwardVector;
	if (!Party.IsEmpty())
	{
		PartyCentre = FVector::ZeroVector;
		for (const FVector &Member : Party)
		{
			PartyCentre += Member;
		}
		PartyCentre /= Party.Num();
	}
	const FVector Forward = (PartyCentre - Subject).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float StartFrontWanted = FMath::Max(StartFrontMax, EndFront + FitMinPushDistance);
	const float StartFront = Party.IsEmpty() ? StartFrontWanted
											 : FMath::Min(StartFrontWanted, FVector::Dist2D(Subject, PartyCentre) * BossEntranceStartPartyShare);
	const FVector Offset = Right * NamedAttackSide;
	const FVector &LookAt = Subject;
	FCameraShot Shot;
	Shot.FieldOfView = DefaultFieldOfView;
	Shot.Start = LookFrom(Subject + Forward * StartFront + Offset, LookAt);
	Shot.End = LookFrom(Subject + Forward * FMath::Min(EndFront, StartFront) + Offset, LookAt);
	Shot.BlendSeconds = PushSeconds;
	// S-104b: it opens in front of the subject; without the cut, a camera already on it started from where it was (behind the party)
	Shot.bCut = true;
	return Shot;
}

FCameraShot FCombatCameraRules::ComputeShot(ECameraShotMoment Moment, const FCameraShotContext &Context, const FSkillCameraTuning &Tuning)
{
	using namespace CombatCameraShots;
	FVector TargetCentre = Context.Caster + FVector::ForwardVector;
	if (!Context.Targets.IsEmpty())
	{
		TargetCentre = FVector::ZeroVector;
		for (const FVector &Target : Context.Targets)
		{
			TargetCentre += Target;
		}
		TargetCentre /= Context.Targets.Num();
	}
	const FVector Forward = (TargetCentre - Context.Caster).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float SideSign = Tuning.Side == ECameraShotSide::Left ? -1.0f : 1.0f;
	const bool bWide = Tuning.Style == ECameraShotStyle::Wide || (Tuning.Style == ECameraShotStyle::Default && Context.bRanged);
	const float StyleScale = Tuning.Style == ECameraShotStyle::Close ? CloseScale : bWide ? WideScale : 1.0f;
	const float Scale = FMath::Max(Tuning.DistanceScale, UE_KINDA_SMALL_NUMBER) * StyleScale;

	FCameraShot Shot;
	Shot.FieldOfView = DefaultFieldOfView;
	switch (Moment)
	{
	case ECameraShotMoment::WindUp:
	{
		const FVector Shoulder = Right * WindUpSide * SideSign * Scale + FVector::UpVector * WindUpHeight * Scale;
		const bool bRush = !Context.bRanged && Context.bAllowRush;
		Shot.Start = LookFrom(Context.Caster - Forward * (bRush ? RushStartBack : WindUpStartBack) * Scale + Shoulder, TargetCentre);
		Shot.End = LookFrom(Context.Caster - Forward * WindUpEndBack * Scale + Shoulder, TargetCentre);
		Shot.BlendSeconds = bRush ? RushSeconds : WindUpSeconds;
		Shot.MotionBlur = bRush ? RushMotionBlur : 0.0f;
		break;
	}
	case ECameraShotMoment::Cast:
	{
		const FVector LookAt = Tuning.bFollowProjectile && Context.Projectile.IsSet() ? Context.Projectile.GetValue() : TargetCentre;
		Shot.End = LookFrom(Context.Caster - Forward * CastBack * Scale + Right * CastSide * SideSign * Scale + FVector::UpVector * CastHeight, LookAt);
		Shot.Start = Shot.End;
		Shot.BlendSeconds = CastBlendSeconds;
		break;
	}
	case ECameraShotMoment::Impact:
	{
		const FVector Target = Context.Targets.IsEmpty() ? TargetCentre : Context.Targets[0];
		const FVector Line = Target - Context.Caster;
		const FVector Along = Line.GetSafeNormal2D(UE_SMALL_NUMBER, Forward);
		const FVector Across = FVector::CrossProduct(FVector::UpVector, Along);
		const float Gap = static_cast<float>(Line.Size2D());
		const float Out = FMath::Max((ImpactSide + Gap * ImpactSidePerGap) * Scale, Gap * ImpactFitPerGap);
		const FVector Middle = (Context.Caster + Target) * 0.5f;
		Shot.End = LookFrom(Middle + Across * Out * SideSign - Along * ImpactThreeQuarterBack * Scale + FVector::UpVector * ImpactHeight, Middle);
		Shot.Start = Shot.End;
		Shot.BlendSeconds = ImpactBlendSeconds;
		Shot.FieldOfView = DefaultFieldOfView - (Context.bCritical ? CritFovPunch : ImpactFovPunch) * Tuning.ShakeScale;
		Shot.ShakeScale = (Context.bCritical ? CritShake : ImpactShake) * Tuning.ShakeScale;
		break;
	}
	case ECameraShotMoment::NamedAttack:
	{
		const FVector LookAt = Context.Caster + FVector::UpVector * NamedAttackLookHeight * Scale;
		const FVector Offset = Right * NamedAttackSide * SideSign * Scale + FVector::UpVector * NamedAttackHeight * Scale;
		Shot.Start = LookFrom(Context.Caster + Forward * NamedAttackStartFront * Scale + Offset, LookAt);
		Shot.End = LookFrom(Context.Caster + Forward * NamedAttackEndFront * Scale + Offset, LookAt);
		Shot.BlendSeconds = NamedAttackSeconds;
		break;
	}
	case ECameraShotMoment::Spread:
	default:
	{
		float Spread = 0.0f;
		for (const FVector &Target : Context.Targets)
		{
			Spread = FMath::Max(Spread, FVector::Dist2D(Target, TargetCentre));
		}
		const float Back = (SpreadBack + Spread * SpreadPullback) * Scale;
		Shot.End = LookFrom(TargetCentre - Forward * Back + FVector::UpVector * SpreadHeight * Scale, TargetCentre);
		Shot.Start = Shot.End;
		Shot.BlendSeconds = SpreadBlendSeconds;
		Shot.ShakeScale = 0.0f;
		break;
	}
	}
	return Shot;
}

namespace
{
	FCameraShot CutAndHold(FCameraShot Shot)
	{
		Shot.Start = Shot.End;
		Shot.BlendSeconds = 0.0f;
		Shot.bCut = true;
		return Shot;
	}

	FCameraShot WithPassingPunch(FCameraShot Shot)
	{
		Shot.FovPunch = FCombatCameraRules::DefaultFieldOfView - Shot.FieldOfView;
		Shot.FovPunchSeconds = Shot.FovPunch > 0.0f ? CombatCameraStyles::HitFovPunchSeconds : 0.0f;
		Shot.FieldOfView = FCombatCameraRules::DefaultFieldOfView;
		return Shot;
	}

	FTransform LookAtTargetFrom(const FCameraShotContext &Context, float Back, float Side, float Height, float LookHeight)
	{
		const FVector Target = Context.Targets.IsEmpty() ? Context.Caster + FVector::ForwardVector : Context.Targets[0];
		const FVector ToCaster = (Context.Caster - Target).GetSafeNormal2D(UE_SMALL_NUMBER, -FVector::ForwardVector);
		const FVector CasterRight = FVector::CrossProduct(FVector::UpVector, -ToCaster);
		return LookFrom(Target + ToCaster * Back + CasterRight * Side + FVector::UpVector * Height, Target + FVector::UpVector * LookHeight);
	}

	FVector GetGroupCentre(const FCameraShotContext &Context, float &OutSpread)
	{
		FVector Centre = Context.Caster;
		for (const FVector &Target : Context.Targets)
		{
			Centre += Target;
		}
		Centre /= Context.Targets.Num() + 1;
		OutSpread = static_cast<float>(FVector::Dist2D(Context.Caster, Centre));
		for (const FVector &Target : Context.Targets)
		{
			OutSpread = FMath::Max(OutSpread, static_cast<float>(FVector::Dist2D(Target, Centre)));
		}
		return Centre;
	}
}

FCameraShot FCombatCameraRules::ComputeComboHitShot(const FCameraShotContext &Context, const FSkillCameraTuning &Tuning, int32 HitIndex)
{
	using namespace CombatCameraStyles;
	FCameraShot Shot = WithPassingPunch(ComputeShot(ECameraShotMoment::Impact, Context, Tuning));
	const float Scale = FMath::Max(Tuning.DistanceScale, UE_KINDA_SMALL_NUMBER);
	const float SideSign = Tuning.Side == ECameraShotSide::Left ? -1.0f : 1.0f;
	const int32 Angle = FMath::Max(HitIndex, 0) % ComboRecutAngles;
	if (Angle < ComboRecutAngles - 1)
	{
		const float Mirror = Angle == 0 ? 1.0f : -1.0f;
		const float Gap = Context.Targets.IsEmpty() ? 0.0f : static_cast<float>(FVector::Dist2D(Context.Caster, Context.Targets[0]));
		const float Back = FMath::Max(MeleeTargetBack * Scale, Gap + MeleeBehindAttacker);
		const float Side = Back * (MeleeTargetSide / MeleeTargetBack);
		Shot.End = LookAtTargetFrom(Context, Back, Side * SideSign * Mirror, MeleeTargetHeight, MeleeTargetLookHeight);
	}
	return CutAndHold(Shot);
}

bool FCombatCameraRules::RecutsOnLaterHit(ESkillCameraStyle Style, const FSkillCameraTuning &Tuning, bool bSameFrameAsLastHit)
{
	return Style == ESkillCameraStyle::MeleeRush && Tuning.bRecutEachHit && !bSameFrameAsLastHit;
}

FCameraShot FCombatCameraRules::ComputeSupportPartyShot(const FCameraShotContext &Context, const FSkillCameraTuning &Tuning)
{
	using namespace CombatCameraStyles;
	const float Scale = FMath::Max(Tuning.DistanceScale, UE_KINDA_SMALL_NUMBER);
	float Spread = 0.0f;
	const FVector Centre = GetGroupCentre(Context, Spread);
	const FVector TowardEnemies = Context.EnemyCentre.IsSet() ? (Context.EnemyCentre.GetValue() - Centre).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector)
															  : FVector::ForwardVector;
	float Out = (SupportWideBack + Spread * SupportWidePullback) * Scale;
	if (Context.EnemyCentre.IsSet())
	{
		Out = FMath::Min(Out, static_cast<float>(FVector::Dist2D(Centre, Context.EnemyCentre.GetValue())) * SupportWideMaxGapShare);
	}
	FCameraShot Wide;
	Wide.FieldOfView = DefaultFieldOfView;
	Wide.End = LookFrom(Centre + TowardEnemies * Out + FVector::UpVector * SupportWideHeight * Scale, Centre + FVector::UpVector * SupportLookHeight);
	return CutAndHold(Wide);
}

TOptional<FCameraShot> FCombatCameraRules::ComputeStyledShot(ESkillCameraStyle Style, ECameraShotMoment Moment, const FCameraShotContext &Context,
															 const FSkillCameraTuning &Tuning)
{
	using namespace CombatCameraStyles;
	const bool bHit = Moment == ECameraShotMoment::Impact || Moment == ECameraShotMoment::Spread;
	const FVector Caster = Context.Caster;
	FVector TargetCentre = Caster + FVector::ForwardVector;
	if (!Context.Targets.IsEmpty())
	{
		TargetCentre = FVector::ZeroVector;
		for (const FVector &Target : Context.Targets)
		{
			TargetCentre += Target;
		}
		TargetCentre /= Context.Targets.Num();
	}
	const FVector Forward = (TargetCentre - Caster).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float SideSign = Tuning.Side == ECameraShotSide::Left ? -1.0f : 1.0f;
	const float Scale = FMath::Max(Tuning.DistanceScale, UE_KINDA_SMALL_NUMBER);

	switch (Style)
	{
	case ESkillCameraStyle::MeleeRush:
	{
		if (Moment == ECameraShotMoment::WindUp)
		{
			FCameraShotContext Melee = Context;
			Melee.bRanged = false;
			return ComputeShot(ECameraShotMoment::WindUp, Melee, Tuning);
		}
		if (bHit)
		{
			return ComputeComboHitShot(Context, Tuning, 0);
		}
		return {};
	}
	case ESkillCameraStyle::RangedRelease:
	{
		const FVector Shoulder = Caster - Forward * ReleaseShoulderBack * Scale + Right * ReleaseShoulderSide * SideSign * Scale +
								 FVector::UpVector * ReleaseShoulderHeight * Scale;
		if (Moment == ECameraShotMoment::WindUp || Moment == ECameraShotMoment::NamedAttack)
		{
			FCameraShot Shot;
			Shot.FieldOfView = DefaultFieldOfView;
			Shot.Start = LookFrom(Shoulder, TargetCentre);
			Shot.End = LookFrom(Shoulder + Forward * ReleaseCreep, TargetCentre);
			Shot.BlendSeconds = ReleaseCreepSeconds;
			Shot.bCut = true;
			return Shot;
		}
		if (Tuning.bHoldShoulderThroughHit)
		{
			if (!bHit)
			{
				return {};
			}
			FCameraShot Held;
			Held.FieldOfView = DefaultFieldOfView;
			Held.End = LookFrom(Shoulder + Forward * ReleaseCreep, TargetCentre);
			Held.Start = Held.End;
			Held.FovPunch = (Context.bCritical ? CombatCameraShots::CritFovPunch : CombatCameraShots::ImpactFovPunch) * Tuning.ShakeScale;
			Held.FovPunchSeconds = HitFovPunchSeconds;
			Held.ShakeScale = ReleaseHitShake * Tuning.ShakeScale;
			return Held;
		}
		FCameraShotContext Still = Context;
		Still.Projectile.Reset();
		FCameraShot TwoShot = CutAndHold(ComputeShot(ECameraShotMoment::Impact, Still, Tuning));
		TwoShot.FieldOfView = DefaultFieldOfView;
		TwoShot.ShakeScale = 0.0f;
		if (bHit)
		{
			TwoShot.bCut = false;
			TwoShot.FovPunch = (Context.bCritical ? CombatCameraShots::CritFovPunch : CombatCameraShots::ImpactFovPunch) * Tuning.ShakeScale;
			TwoShot.FovPunchSeconds = HitFovPunchSeconds;
			TwoShot.ShakeScale = ReleaseHitShake * Tuning.ShakeScale;
		}
		return TwoShot;
	}
	case ESkillCameraStyle::HeavyWindUp:
	{
		if (Moment == ECameraShotMoment::WindUp || Moment == ECameraShotMoment::NamedAttack)
		{
			FCameraShotContext Charge = Context;
			Charge.bAllowRush = false;
			FCameraShot Push = ComputeShot(ECameraShotMoment::WindUp, Charge, Tuning);
			Push.BlendSeconds = HeavyPushSeconds;
			return Push;
		}
		if (bHit)
		{
			FCameraShot OnTarget = WithPassingPunch(ComputeShot(ECameraShotMoment::Impact, Context, Tuning));
			OnTarget.End = LookAtTargetFrom(Context, HeavyTargetBack * Scale, HeavyTargetSide * SideSign * Scale, HeavyTargetHeight, HeavyTargetLookHeight);
			return CutAndHold(OnTarget);
		}
		return {};
	}
	case ESkillCameraStyle::AreaSweep:
	{
		if (Moment != ECameraShotMoment::WindUp && Moment != ECameraShotMoment::NamedAttack)
		{
			return {};
		}
		float Spread = 0.0f;
		const FVector Centre = GetGroupCentre(Context, Spread);
		FCameraShot Wide;
		Wide.FieldOfView = DefaultFieldOfView;
		Wide.End = LookFrom(Centre - Forward * (AreaBack + Spread * AreaPullback) * Scale + Right * AreaSide * SideSign * Scale + FVector::UpVector * AreaHeight * Scale,
							Centre);
		return CutAndHold(Wide);
	}
	case ESkillCameraStyle::Support:
	{
		if (Moment != ECameraShotMoment::WindUp && Moment != ECameraShotMoment::NamedAttack)
		{
			return {};
		}
		const FVector TowardEnemies = Context.EnemyCentre.IsSet() ? (Context.EnemyCentre.GetValue() - Caster).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector)
																  : FVector::ForwardVector;
		const FVector Across = FVector::CrossProduct(FVector::UpVector, TowardEnemies);
		const FVector FrontSpot = Caster + TowardEnemies * SupportFrontDistance * Scale + FVector::UpVector * SupportFrontHeight;
		const FVector LookAt = Caster + FVector::UpVector * SupportLookHeight;
		FCameraShot Front;
		Front.FieldOfView = DefaultFieldOfView;
		Front.Start = LookFrom(FrontSpot + Across * SupportOrbitStart * SideSign * Scale, LookAt);
		Front.End = LookFrom(FrontSpot + Across * SupportOrbitEnd * SideSign * Scale, LookAt);
		Front.BlendSeconds = SupportCasterSeconds;
		Front.bCut = true;
		return Front;
	}
	case ESkillCameraStyle::Cinematic:
	case ESkillCameraStyle::Standard:
	default:
		return ComputeShot(Moment, Context, Tuning);
	}
}

float FCombatCameraRules::GetPunchedFieldOfView(const FCameraShot &Shot, float Elapsed)
{
	const float LensSeconds = Shot.bCut ? CutLensEaseSeconds : Shot.BlendSeconds;
	const float LensStart = Shot.bCut ? 0.0f : Shot.DelaySeconds;
	const float Eased = Shot.StartFieldOfView > 0.0f && LensSeconds > 0.0f
							? FMath::Lerp(Shot.StartFieldOfView, Shot.FieldOfView, FMath::Clamp((Elapsed - LensStart) / LensSeconds, 0.0f, 1.0f))
							: Shot.FieldOfView;
	if (Shot.FovPunchSeconds <= 0.0f || Elapsed < 0.0f || Elapsed >= Shot.FovPunchSeconds)
	{
		return Eased;
	}
	return Eased - Shot.FovPunch * FMath::Sin(UE_PI * Elapsed / Shot.FovPunchSeconds);
}

TOptional<FCameraShot> FCombatCameraRules::ComputeArrivalShot(ESkillCameraStyle Style, bool bCasterIsEnemy, const FCameraShotContext &Context,
															   const FSkillCameraTuning &Tuning)
{
	if (Style != ESkillCameraStyle::MeleeRush && !bCasterIsEnemy)
	{
		return {};
	}
	FCameraShot Side = bCasterIsEnemy ? CutAndHold(ComputeShot(ECameraShotMoment::Impact, Context, Tuning)) : ComputeComboHitShot(Context, Tuning, 0);
	Side.FovPunch = 0.0f;
	Side.FovPunchSeconds = 0.0f;
	Side.FieldOfView = DefaultFieldOfView;
	Side.ShakeScale = 0.0f;
	return Side;
}

ECameraShotMoment FCombatCameraRules::OpeningMomentFor(const FSkillCameraTuning &Tuning, bool bCasterIsEnemy)
{
	return Tuning.bNamedAttack && bCasterIsEnemy ? ECameraShotMoment::NamedAttack : ECameraShotMoment::WindUp;
}

bool FCombatCameraRules::ShouldPlayBossCinematic(bool bHasSequence, bool bHasLocalViewer, ESkillCinematics Setting, bool bMovementOff)
{
	return bHasSequence && bHasLocalViewer && ShouldPlayCinematic(Setting, bMovementOff, false, true);
}

FTransform FCombatCameraRules::BlendShot(const FCameraShot &Shot, float Alpha)
{
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(Alpha, 0.0f, 1.0f), CombatCameraShots::BlendEaseExponent);
	FTransform Out;
	Out.Blend(Shot.Start, Shot.End, Eased);
	return Out;
}

FCameraShot FCombatCameraRules::FollowApproachBurst(const FCameraShot &Rush, const FCameraShot &WindUpAtStrike, float WindowStart, float WindowEnd,
													 bool bCut)
{
	FCameraShot Out = Rush;
	Out.End = WindUpAtStrike.End;
	if (bCut)
	{
		Out.Start = Rush.End;
		Out.MotionBlur = 0.0f;
		Out.DelaySeconds = FMath::Max(WindowEnd, 0.0f);
		Out.BlendSeconds = 0.0f;
		return Out;
	}
	Out.DelaySeconds = FMath::Max(WindowStart, 0.0f);
	Out.BlendSeconds = FMath::Max(WindowEnd - WindowStart, 0.0f);
	return Out;
}

FTurnChangePlan FCombatCameraRules::PlanTurnChange(bool bSomeoneActed, ECombatCameraMode NextMode, ETurnViewStyle Style, const FCombatCameraFrame &Frame,
												   float SecondsOnWide)
{
	FTurnChangePlan Plan;
	Plan.TurnView = ComputeView(NextMode, Style, Frame);
	const bool bNextIsTurnView = NextMode == ECombatCameraMode::Turn || NextMode == ECombatCameraMode::NotYourTurn;
	Plan.bWideBeat = bSomeoneActed && bNextIsTurnView;
	if (Plan.bWideBeat)
	{
		Plan.WideView = ComputeWideView(Frame);
		Plan.BeatBlendSeconds = 0.0f;
		Plan.BeatSeconds = FMath::Max(0.0f, WideMinSeconds - FMath::Max(0.0f, SecondsOnWide));
		Plan.HandoverBlendSeconds = NextMode == ECombatCameraMode::NotYourTurn ? EnemyPushInSeconds : SweepSeconds;
	}
	return Plan;
}

FSameTurnReturnPlan FCombatCameraRules::PlanSameTurnReturn(bool bActedSinceAsked, ECombatCameraMode Mode, ETurnViewStyle Style,
														   const FCombatCameraFrame &Frame)
{
	FSameTurnReturnPlan Plan;
	Plan.TurnView = ComputeView(Mode, Style, Frame);
	Plan.bReturn = bActedSinceAsked && Mode == ECombatCameraMode::Turn;
	Plan.BlendSeconds = Plan.bReturn ? SweepSeconds : 0.0f;
	return Plan;
}
