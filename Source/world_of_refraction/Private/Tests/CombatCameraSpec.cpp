
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "Combat/Camera/CameraFramingChecks.h"
#include "Combat/Camera/BossFraming.h"
#include "UI/Combat/BossTitleWidget.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "WoRTestWorld.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "Combat/Camera/CombatCameraComponent.h"
#include "Character/CharacterDataComponent.h"
#include "Save/SaveSubsystem.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Actions/ActionStructs.h"
#include "GameFramework/PlayerController.h"
#include "UI/Combat/CombatCommandMenuSubsystem.h"
#include "UI/Combat/PieMenuButtonData.h"
#include "Loadout/LoadoutComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "LevelSequence.h"
#include "Combat/Boss/BossData.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "BossCinematicRecorder.h"
#include "Combat/CombatPlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Engine/EngineTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "UObject/StrongObjectPtr.h"
#include "UI/Combat/Battle/BattleHUDWidget.h"
#include "Combat/Encounter/EncounterData.h"
#include "Algo/AllOf.h"
#include "Combat/Grid/CombatGridConstants.h"
#include "Combat/TurnManager.h"

namespace
{
	FCombatCameraFrame CombatCameraTestFrame()
	{
		FCombatCameraFrame Frame;
		Frame.Focus = FVector::ZeroVector;
		Frame.TowardEnemies = FVector::ForwardVector;
		Frame.EnemyCentre = FVector(1000.0f, 0.0f, 0.0f);
		Frame.ArenaCentre = FVector(500.0f, 0.0f, 0.0f);
		return Frame;
	}

	const FVector TURN_TEST_ONE_ENEMY(1000.0f, 0.0f, 0.0f);
	const FVector TURN_TEST_SIDE_MEMBER(0.0f, -250.0f, 0.0f);
	constexpr float TURN_TEST_LAYOUT_TOLERANCE = 0.01f;
	const FVector TURN_TEST_CENTRED_WIDE_LOCATION(-650.0f, 0.0f, 320.0f);
	constexpr float TURN_TEST_LOCATION_TOLERANCE = 0.1f;
	constexpr int32 BEAT_TEST_TICKS_PAST_BEAT = 200;
	constexpr int32 BEAT_TEST_SETTLE_TICKS = 5;
	constexpr float TURN_TEST_CHEST_MIN_RISE = 20.0f;
	constexpr float TURN_TEST_CHEST_MAX_RISE = 70.0f;
	constexpr float TURN_TEST_HERO_MIN_FRAME_SHARE = 0.45f;
	constexpr float TURN_TEST_HERO_MAX_FRAME_SHARE = 0.7f;
	constexpr float TURN_TEST_HALF_HEIGHT = 90.0f;
	constexpr float TURN_TEST_HERO_SIZE_TOLERANCE = 0.05f;
	constexpr float TURN_TEST_RANGES[] = {500.0f, 600.0f, 1000.0f, 1400.0f};
	// S-18: an enemy line this far ahead, this far apart; mates this far beside the hero.
	constexpr float FIT_TEST_ENEMY_RANGES[] = {400.0f, 700.0f};
	constexpr float FIT_TEST_NEAR_RANGE = 400.0f;
	constexpr float FIT_TEST_CLOSE_RANGE = 200.0f;
	constexpr float FIT_TEST_ENEMY_SPACING = 400.0f;
	constexpr int32 FIT_TEST_MAX_ENEMIES = EncounterConstants::ENCOUNTER_MAX_ENEMIES;  // PA-08
	constexpr float FIT_TEST_MATE_SPACING = 250.0f;
	const FVector WIDE_TEST_LEFT_MEMBER(0.0f, -250.0f, 0.0f);
	const FVector WIDE_TEST_RIGHT_MEMBER(0.0f, 250.0f, 0.0f);
	constexpr uint8 TURN_TEST_UNKNOWN_STYLE = 7;

	TArray<FVector> TurnTestThreeEnemies()
	{
		return {FVector(900.0f, -300.0f, 0.0f), FVector(1100.0f, 0.0f, 0.0f), FVector(900.0f, 300.0f, 0.0f)};
	}

	FCombatCameraFrame TurnViewTestFrame(const FVector &Focus, const TArray<FVector> &Enemies)
	{
		FCombatCameraFrame Frame;
		Frame.Focus = Focus;
		Frame.TowardEnemies = FVector::ForwardVector;
		for (const FVector &Enemy : Enemies)
		{
			Frame.EnemyCentre += Enemy;
		}
		Frame.EnemyCentre /= FMath::Max(1, Enemies.Num());
		Frame.ArenaCentre = (Focus + Frame.EnemyCentre) * 0.5f;
		return Frame;
	}

	constexpr int32 MENU_CAMERA_TEST_SETTLE_FRAMES = 3;

	void MenuCameraTestAddLoadout(AActor *Actor)
	{
		ULoadoutComponent *Loadout = NewObject<ULoadoutComponent>(Actor);
		Actor->AddInstanceComponent(Loadout);
		Loadout->RegisterComponent();
	}

	constexpr float TARGET_TEST_PERSON_HEIGHT = 180.0f;
	constexpr float TARGET_TEST_GOLEM_HEIGHT = 400.0f;
	constexpr int32 TARGET_TEST_SEVERAL = 3;
	constexpr int32 TARGET_TEST_ONE = 1;
	const FVector TARGET_TEST_ALLY(0.0f, 250.0f, 0.0f);

	constexpr float INTEL_TEST_OFF_SUBJECT = CameraFraming::THIRD_LINE * 0.5f;
	constexpr float INTEL_TEST_FAR_BELOW = 10000.0f;
	constexpr float INTEL_TEST_CAPSULE_RADIUS = 40.0f;
	constexpr float INTEL_TEST_CAPSULE_HALF_HEIGHT = 90.0f;
	constexpr float INTEL_TEST_TALK_RADIUS = 300.0f;
	constexpr float INTEL_TEST_SHAPE_TOLERANCE = 1.0f;

	FVector2D ProjectInTurnView(const FTransform &View, const FVector &Point)
	{
		FVector2D Screen(TNumericLimits<float>::Max(), TNumericLimits<float>::Max());
		CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Point, Screen);
		return Screen;
	}
}

BEGIN_DEFINE_SPEC(FCombatCameraSpec, "WoR.Combat.Camera",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FCombatCameraSpec)

void FCombatCameraSpec::Define()
{
	Describe("SelectMode", [this]()
	{
		It("shows the turn view on your own turn and pans out on others", [this]()
		{
			TestEqual(TEXT("own turn"), FCombatCameraRules::SelectMode(true, false, false), ECombatCameraMode::Turn);
			TestEqual(TEXT("other turn"), FCombatCameraRules::SelectMode(false, false, false), ECombatCameraMode::NotYourTurn);
		});

		It("lets a playing sequence own the view, whoever acts", [this]()
		{
			TestEqual(TEXT("own action"), FCombatCameraRules::SelectMode(true, true, false), ECombatCameraMode::Action);
			TestEqual(TEXT("enemy action"), FCombatCameraRules::SelectMode(false, true, false), ECombatCameraMode::Action);
		});

		It("stays static whenever camera movement is off", [this]()
		{
			TestEqual(TEXT("own turn"), FCombatCameraRules::SelectMode(true, false, true), ECombatCameraMode::Static);
			TestEqual(TEXT("sequence"), FCombatCameraRules::SelectMode(false, true, true), ECombatCameraMode::Static);
		});
	});

	Describe("ShouldPlayCinematic (D-078)", [this]()
	{
		It("by default follows camera movement", [this]()
		{
			TestTrue(TEXT("movement on: plays"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::FollowCameraMovement, false, false, true));
			TestFalse(TEXT("movement off: skipped"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::FollowCameraMovement, true, false, true));
		});

		It("can be forced on or off whatever the camera movement", [this]()
		{
			TestTrue(TEXT("on, movement off"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::On, true, false, true));
			TestFalse(TEXT("off, movement on"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::Off, false, false, true));
		});

		It("plays enemy cinematics unless that setting is off", [this]()
		{
			TestTrue(TEXT("enemy, setting on"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::FollowCameraMovement, false, true, true));
			TestFalse(TEXT("enemy, setting off"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::FollowCameraMovement, false, true, false));
			TestTrue(TEXT("own side, enemy setting off"), FCombatCameraRules::ShouldPlayCinematic(ESkillCinematics::FollowCameraMovement, false, false, false));
		});
	});

	Describe("TemplateKindFor", [this]()
	{
		It("picks Spell for spells and the execution type for other skills", [this]()
		{
			USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
			UAbilityData *Melee = NewObject<UAbilityData>(GetTransientPackage());
			Melee->ExecutionType = EAbilityExecutionType::Melee;
			UAbilityData *Ranged = NewObject<UAbilityData>(GetTransientPackage());
			Ranged->ExecutionType = EAbilityExecutionType::Ranged;

			TestEqual(TEXT("spell"), FCombatCameraRules::TemplateKindFor(Spell, EActionType::Spell), ECameraTemplateKind::Spell);
			TestEqual(TEXT("melee ability"), FCombatCameraRules::TemplateKindFor(Melee, EActionType::Ability), ECameraTemplateKind::Melee);
			TestEqual(TEXT("ranged ability"), FCombatCameraRules::TemplateKindFor(Ranged, EActionType::Ability), ECameraTemplateKind::Ranged);
			TestEqual(TEXT("no skill"), FCombatCameraRules::TemplateKindFor(nullptr, EActionType::Ability), ECameraTemplateKind::Melee);
		});
	});

	Describe("ComputeView", [this]()
	{
		It("puts the centred-wide turn view behind and above the character, facing the enemies", [this]()
		{
			const FTransform View = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, CombatCameraTestFrame());
			TestTrue(TEXT("behind"), View.GetLocation().X < 0.0f);
			TestTrue(TEXT("above"), View.GetLocation().Z > 0.0f);
			TestTrue(TEXT("centred"), FMath::IsNearlyZero(View.GetLocation().Y));
			TestTrue(TEXT("faces the enemies"), View.GetRotation().GetForwardVector().X > 0.0f);
		});

		It("puts the over-the-shoulder view closer than centred-wide and off to one side", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FVector Wide = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, Frame).GetLocation();
			const FVector Shoulder = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::OverTheShoulder, Frame).GetLocation();
			TestTrue(TEXT("closer"), Shoulder.Size2D() < Wide.Size2D());
			TestFalse(TEXT("to one side"), FMath::IsNearlyZero(Shoulder.Y));
		});

		It("views the tactical turn from the side of the fight", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FTransform View = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::Tactical, Frame);
			TestTrue(TEXT("side-on"), FMath::Abs(View.GetLocation().Y) > FMath::Abs(View.GetLocation().X - Frame.ArenaCentre.X));
		});

		It("frames the hand-over wide low from behind the party: members near left and right, the enemy whole in the middle (B-600g, §6)", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FTransform Wide = FCombatCameraRules::ComputeWideView(Frame);
			const FVector2D Left = ProjectInTurnView(Wide, WIDE_TEST_LEFT_MEMBER);
			const FVector2D Right = ProjectInTurnView(Wide, WIDE_TEST_RIGHT_MEMBER);
			const FVector2D Enemy = ProjectInTurnView(Wide, Frame.EnemyCentre);
			TestTrue(TEXT("behind the party"), Wide.GetLocation().X < WIDE_TEST_LEFT_MEMBER.X);
			TestTrue(TEXT("low: below the centred-wide turn view"), Wide.GetLocation().Z < TURN_TEST_CENTRED_WIDE_LOCATION.Z);
			TestTrue(FString::Printf(TEXT("a member near the left (%s)"), *CameraFraming::GetThirdsCell(Left)),
					 CameraFraming::IsOnScreen(Wide, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, WIDE_TEST_LEFT_MEMBER) && Left.X < 0.0f);
			TestTrue(FString::Printf(TEXT("a member near the right (%s)"), *CameraFraming::GetThirdsCell(Right)),
					 CameraFraming::IsOnScreen(Wide, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, WIDE_TEST_RIGHT_MEMBER) && Right.X > 0.0f);
			TestTrue(TEXT("the enemy in the middle band"), FMath::Abs(Enemy.X) <= CameraFraming::THIRD_LINE && FMath::Abs(Enemy.Y) <= CameraFraming::THIRD_LINE);
			const FVector Up = FVector::UpVector * TURN_TEST_HALF_HEIGHT;
			TestTrue(TEXT("the whole enemy, head to feet"),
					 CameraFraming::IsOnScreen(Wide, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.EnemyCentre + Up) &&
						 CameraFraming::IsOnScreen(Wide, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.EnemyCentre - Up));
			FCombatCameraFrame Other = Frame;
			Other.Focus = TURN_TEST_ONE_ENEMY;
			TestTrue(TEXT("the same wide whoever acts"), FCombatCameraRules::ComputeWideView(Other).Equals(Wide, TURN_TEST_LOCATION_TOLERANCE));
		});

		It("pushes an enemy's turn view in from the hand-over wide toward that enemy (B-600g, §6)", [this]()
		{
			FCombatCameraFrame Frame = CombatCameraTestFrame();
			Frame.Focus = TURN_TEST_ONE_ENEMY;
			const FVector Wide = FCombatCameraRules::ComputeWideView(Frame).GetLocation();
			const FTransform View = FCombatCameraRules::ComputeView(ECombatCameraMode::NotYourTurn, ETurnViewStyle::OverTheShoulder, Frame);
			TestTrue(TEXT("closer to the enemy than the wide"), FVector::Dist(View.GetLocation(), Frame.Focus) < FVector::Dist(Wide, Frame.Focus));
			TestTrue(TEXT("still on the party's side"), View.GetLocation().X < (Frame.ArenaCentre.X));
			TestTrue(TEXT("looks at the enemy"), ProjectInTurnView(View, Frame.Focus).Equals(FVector2D::ZeroVector, TURN_TEST_LAYOUT_TOLERANCE));
			TestTrue(TEXT("a slow push, not a sweep"), FCombatCameraRules::EnemyPushInSeconds > FCombatCameraRules::SweepSeconds);
		});

		It("keeps the over-the-shoulder camera at about chest height (B-600g, §6)", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const float Rise = static_cast<float>(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame).GetLocation().Z - Frame.Focus.Z);
			TestTrue(FString::Printf(TEXT("chest height (%.0f cm above the fighter's centre)"), Rise), Rise >= TURN_TEST_CHEST_MIN_RISE && Rise <= TURN_TEST_CHEST_MAX_RISE);
		});

		It("keeps the static view in one place whoever acts", [this]()
		{
			FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FVector First = FCombatCameraRules::ComputeView(ECombatCameraMode::Static, ETurnViewStyle::CentredWide, Frame).GetLocation();
			Frame.Focus = FVector(0.0f, 400.0f, 0.0f);
			const FVector Second = FCombatCameraRules::ComputeView(ECombatCameraMode::Static, ETurnViewStyle::Tactical, Frame).GetLocation();
			TestTrue(TEXT("same place"), First.Equals(Second));
		});
	});

	Describe("the turn-view setting (B-398, study R1)", [this]()
	{
		It("over the shoulder puts the hero in the lower-left third and the enemy centre in the middle band, 1 or 3 enemies", [this]()
		{
			const TArray<FVector> Three = TurnTestThreeEnemies();
			const FCombatCameraFrame Frames[] = {TurnViewTestFrame(FVector::ZeroVector, {TURN_TEST_ONE_ENEMY}),
												 TurnViewTestFrame(FVector::ZeroVector, Three)};
			for (const FCombatCameraFrame &Frame : Frames)
			{
				const FTransform View = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::OverTheShoulder, Frame);
				const FVector2D Hero = ProjectInTurnView(View, Frame.Focus);
				const FVector2D Centre = ProjectInTurnView(View, Frame.EnemyCentre);
				const FString Where = FString::Printf(TEXT("hero %s, enemy centre %s"), *CameraFraming::GetThirdsCell(Hero), *CameraFraming::GetThirdsCell(Centre));
				TestTrue(FString::Printf(TEXT("hero on screen (%s)"), *Where),
						 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.Focus));
				TestTrue(FString::Printf(TEXT("hero in the left third (%s)"), *Where), Hero.X < -CameraFraming::THIRD_LINE);
				TestTrue(FString::Printf(TEXT("hero below the middle (%s)"), *Where), Hero.Y < 0.0f);
				TestTrue(FString::Printf(TEXT("enemy centre in the middle band (%s)"), *Where),
						 FMath::Abs(Centre.X) <= CameraFraming::THIRD_LINE && FMath::Abs(Centre.Y) <= CameraFraming::THIRD_LINE);
			}
			const FTransform ThreeView = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::OverTheShoulder, Frames[1]);
			for (const FVector &Enemy : Three)
			{
				TestTrue(TEXT("every one of three enemies on screen"),
						 CameraFraming::IsOnScreen(ThreeView, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Enemy));
			}
		});

		It("gives every party member the same over-the-shoulder layout", [this]()
		{
			const FCombatCameraFrame First = TurnViewTestFrame(FVector::ZeroVector, {TURN_TEST_ONE_ENEMY});
			const FCombatCameraFrame Beside = TurnViewTestFrame(TURN_TEST_SIDE_MEMBER, TurnTestThreeEnemies());
			const FVector2D FirstHero = ProjectInTurnView(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, First), First.Focus);
			const FVector2D BesideHero = ProjectInTurnView(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Beside), Beside.Focus);
			TestTrue(TEXT("a member beside the first, same spot"), FirstHero.Equals(BesideHero, TURN_TEST_LAYOUT_TOLERANCE));
		});

		It("frames over the shoulder as E33 at 5 to 14 m: hero left third, 50 to 60% of the frame, the whole enemy in the middle (B-600g, §6)", [this]()
		{
			const FVector Up = FVector::UpVector * TURN_TEST_HALF_HEIGHT;
			float FirstShare = -1.0f;
			for (const float Range : TURN_TEST_RANGES)
			{
				const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, {FVector(Range, 0.0f, 0.0f)});
				const FTransform View = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame);
				const FVector2D Hero = ProjectInTurnView(View, Frame.Focus);
				const float Share = static_cast<float>(ProjectInTurnView(View, Frame.Focus + Up).Y - ProjectInTurnView(View, Frame.Focus - Up).Y) * 0.5f;
				const FVector2D Enemy = ProjectInTurnView(View, Frame.EnemyCentre);
				const FString Name = FString::Printf(TEXT("%.0f m: hero %s, %.2f of the frame"), Range / 100.0f, *CameraFraming::GetThirdsCell(Hero), Share);
				TestTrue(Name + TEXT(": hero in the left third"), Hero.X < -CameraFraming::THIRD_LINE);
				TestTrue(Name + TEXT(": hero about half to two thirds of the frame tall"), Share >= TURN_TEST_HERO_MIN_FRAME_SHARE && Share <= TURN_TEST_HERO_MAX_FRAME_SHARE);
				TestTrue(Name + TEXT(": the enemy centre to centre-right"), Enemy.X >= -TURN_TEST_LAYOUT_TOLERANCE && Enemy.X <= CameraFraming::THIRD_LINE);
				TestTrue(Name + TEXT(": the whole enemy"),
						 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.EnemyCentre + Up) &&
							 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.EnemyCentre - Up));
				if (FirstShare < 0.0f)
				{
					FirstShare = Share;
				}
				TestTrue(Name + TEXT(": the same size at every range"), FMath::IsNearlyEqual(Share, FirstShare, TURN_TEST_HERO_SIZE_TOLERANCE));
			}
		});

		It("fits every enemy and the hero in the turn view for 1 to the most a fight has (3), in every style; the hero stays left and low over the shoulder (S-18)", [this]()
		{
			const ETurnViewStyle Styles[] = {ETurnViewStyle::OverTheShoulder, ETurnViewStyle::CentredWide, ETurnViewStyle::Tactical};
			for (const float Range : FIT_TEST_ENEMY_RANGES)
			for (int32 Count = 1; Count <= FIT_TEST_MAX_ENEMIES; ++Count)
			{
				TArray<FVector> Line;
				for (int32 Index = 0; Index < Count; ++Index)
				{
					Line.Add(FVector(Range, (Index - (Count - 1) * 0.5f) * FIT_TEST_ENEMY_SPACING, 0.0f));
				}
				FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, Line);
				Frame.Enemies = Line;
				for (const ETurnViewStyle Style : Styles)
				{
					for (int32 Depth = 0; Depth <= FCombatCameraRules::MaxMenuDepth; ++Depth)
					{
						const FTransform View = FCombatCameraRules::ComputeTurnView(Style, Frame, Depth);
						const FString Name = FString::Printf(TEXT("%d enemies at %.0f m, %s, depth %d"), Count, Range / 100.0f, *UEnum::GetValueAsString(Style), Depth);
						for (const FVector &Enemy : Line)
						{
							TestTrue(Name + TEXT(": every enemy on screen"),
									 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Enemy));
						}
						TestTrue(Name + TEXT(": the hero on screen"),
								 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.Focus));
						if (Style == ETurnViewStyle::OverTheShoulder)
						{
							const FVector2D Hero = ProjectInTurnView(View, Frame.Focus);
							TestTrue(Name + FString::Printf(TEXT(": the hero left and low (%s)"), *CameraFraming::GetThirdsCell(Hero)), Hero.X < 0.0f && Hero.Y < 0.0f);
						}
					}
				}
			}
			// S-18 follow-up: a full fight (3) 4 m ahead already fits Over the Shoulder, at the grid's spacing and twice it, so it never pulls out there.
			const auto FullLine = [](float Range, float Spacing)
			{
				TArray<FVector> Line;
				for (int32 Index = 0; Index < FIT_TEST_MAX_ENEMIES; ++Index)
				{
					Line.Add(FVector(Range, (Index - (FIT_TEST_MAX_ENEMIES - 1) * 0.5f) * Spacing, 0.0f));
				}
				return Line;
			};
			for (const float Spacing : {CombatGridConstants::CELL_SPACING, FIT_TEST_ENEMY_SPACING})
			{
				FCombatCameraFrame Fitted = TurnViewTestFrame(FVector::ZeroVector, {});
				Fitted.EnemyCentre = FVector(FIT_TEST_NEAR_RANGE, 0.0f, 0.0f);
				FCombatCameraFrame Unfitted = Fitted;
				Fitted.Enemies = FullLine(FIT_TEST_NEAR_RANGE, Spacing);
				TestTrue(FString::Printf(TEXT("3 enemies 4 m ahead, %.0f apart: Over the Shoulder keeps its own place"), Spacing),
						 FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Fitted).Equals(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Unfitted)));
			}
			// The check means something: 2 m ahead, the old fixed view loses an end, and the fit brings it back.
			FCombatCameraFrame Close = TurnViewTestFrame(FVector::ZeroVector, {});
			Close.EnemyCentre = FVector(FIT_TEST_CLOSE_RANGE, 0.0f, 0.0f);
			const FTransform Old = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Close);
			Close.Enemies = FullLine(FIT_TEST_CLOSE_RANGE, FIT_TEST_ENEMY_SPACING);
			const FTransform New = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Close);
			const auto AllOn = [](const FTransform &View, const TArray<FVector> &Points)
			{
				return Algo::AllOf(Points, [&View](const FVector &Point) { return CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Point); });
			};
			TestFalse(TEXT("2 m ahead the old fixed view loses an end of a 3-wide line"), AllOn(Old, Close.Enemies));
			TestTrue(TEXT("and the fitted view holds all three"), AllOn(New, Close.Enemies));
		});

		It("brings the party mates into the turn view when that stays close (S-18)", [this]()
		{
			FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, {TURN_TEST_ONE_ENEMY});
			Frame.Enemies = {TURN_TEST_ONE_ENEMY};
			Frame.PartyMates = {FVector(0.0f, -FIT_TEST_MATE_SPACING, 0.0f), FVector(0.0f, FIT_TEST_MATE_SPACING, 0.0f)};
			const FTransform View = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame);
			for (const FVector &Mate : Frame.PartyMates)
			{
				TestTrue(FString::Printf(TEXT("mate at %s on screen"), *Mate.ToCompactString()),
						 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Mate));
			}
			TestTrue(TEXT("the enemy still on screen"),
					 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, TURN_TEST_ONE_ENEMY));
		});

		It("keeps the centred-wide turn view where B-156 put it", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FTransform View = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, Frame);
			TestTrue(TEXT("same place"), View.GetLocation().Equals(TURN_TEST_CENTRED_WIDE_LOCATION, TURN_TEST_LOCATION_TOLERANCE));
			TestTrue(TEXT("ComputeView's turn is ComputeTurnView"),
					 View.Equals(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame)));
		});

		It("names the setting and each style for the player", [this]()
		{
			TestFalse(TEXT("setting name"), FCombatCameraRules::GetTurnViewSettingName().IsEmpty());
			const FText Wide = FCombatCameraRules::GetTurnViewStyleName(ETurnViewStyle::CentredWide);
			const FText Shoulder = FCombatCameraRules::GetTurnViewStyleName(ETurnViewStyle::OverTheShoulder);
			TestFalse(TEXT("named"), Wide.IsEmpty() || Shoulder.IsEmpty());
			TestFalse(TEXT("distinct"), Wide.EqualTo(Shoulder));
		});
	});

	Describe("calm menus (B-399, study R2, R3)", [this]()
	{
		It("gives the base turn view at menu depth 0 and one step closer and lower at depth 1, aimed the same", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, {TURN_TEST_ONE_ENEMY});
			for (const ETurnViewStyle Style : {ETurnViewStyle::CentredWide, ETurnViewStyle::OverTheShoulder, ETurnViewStyle::Tactical})
			{
				const FString Name = UEnum::GetValueAsString(Style);
				const FTransform Base = FCombatCameraRules::ComputeTurnView(Style, Frame);
				const FTransform Main = FCombatCameraRules::ComputeTurnView(Style, Frame, CommandMenuRules::MAIN_MENU_DEPTH);
				const FTransform Sub = FCombatCameraRules::ComputeTurnView(Style, Frame, CommandMenuRules::SUBMENU_DEPTH);
				TestTrue(FString::Printf(TEXT("%s: depth 0 is the base view"), *Name), Main.Equals(Base));
				TestTrue(FString::Printf(TEXT("%s: ComputeView's turn passes the depth"), *Name),
						 Sub.Equals(FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, Style, Frame, CommandMenuRules::SUBMENU_DEPTH)));
				TestTrue(FString::Printf(TEXT("%s: closer to the character"), *Name),
						 FVector::Dist2D(Sub.GetLocation(), Frame.Focus) < FVector::Dist2D(Base.GetLocation(), Frame.Focus));
				TestTrue(FString::Printf(TEXT("%s: lower"), *Name), Sub.GetLocation().Z < Base.GetLocation().Z);
				const FVector2D BaseCentre = ProjectInTurnView(Base, Frame.EnemyCentre);
				const FVector2D SubCentre = ProjectInTurnView(Sub, Frame.EnemyCentre);
				TestTrue(FString::Printf(TEXT("%s: the enemy centre keeps its side of the frame, in the middle band"), *Name),
						 BaseCentre.X * SubCentre.X >= -TURN_TEST_LAYOUT_TOLERANCE && FMath::Abs(SubCentre.Y) <= CameraFraming::THIRD_LINE);
			}
			const FTransform WideSub = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame, CommandMenuRules::SUBMENU_DEPTH);
			TestTrue(TEXT("centred wide: still aimed at the enemy centre"),
					 ProjectInTurnView(WideSub, Frame.EnemyCentre).Equals(FVector2D::ZeroVector, TURN_TEST_LAYOUT_TOLERANCE));
		});

		It("keeps the over-the-shoulder layout one step in: hero left and below the middle, enemy centre mid-frame", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, TurnTestThreeEnemies());
			const FTransform Sub = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame, CommandMenuRules::SUBMENU_DEPTH);
			const FVector2D Hero = ProjectInTurnView(Sub, Frame.Focus);
			const FVector2D Centre = ProjectInTurnView(Sub, Frame.EnemyCentre);
			const FString Where = FString::Printf(TEXT("hero %s, enemy centre %s"), *CameraFraming::GetThirdsCell(Hero), *CameraFraming::GetThirdsCell(Centre));
			TestTrue(FString::Printf(TEXT("hero on screen (%s)"), *Where),
					 CameraFraming::IsOnScreen(Sub, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Frame.Focus));
			TestTrue(FString::Printf(TEXT("hero left, below the middle (%s)"), *Where), Hero.X < -CameraFraming::THIRD_LINE && Hero.Y < 0.0f);
			TestTrue(FString::Printf(TEXT("enemy centre mid-frame (%s)"), *Where), Centre.Equals(FVector2D::ZeroVector, TURN_TEST_LAYOUT_TOLERANCE));
		});

		It("holds the one step for deeper menus and reads a negative depth as the main menu", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FTransform Sub = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame, CommandMenuRules::SUBMENU_DEPTH);
			TestTrue(TEXT("deeper holds the step"),
					 Sub.Equals(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame, FCombatCameraRules::MaxMenuDepth + 1)));
			TestTrue(TEXT("negative is the base"),
					 FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame, -1).Equals(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame)));
		});

		It("follows a sub-menu, and keeps a target picker at the depth it was opened from (Q-399)", [this]()
		{
			using namespace CommandMenuRules;
			TestEqual(TEXT("closed"), CameraDepthFor(ECombatMenuDepth::Closed, ECombatMenuDepth::Main), MAIN_MENU_DEPTH);
			TestEqual(TEXT("main menu"), CameraDepthFor(ECombatMenuDepth::Main, ECombatMenuDepth::Main), MAIN_MENU_DEPTH);
			TestEqual(TEXT("a sub-menu"), CameraDepthFor(ECombatMenuDepth::Submenu, ECombatMenuDepth::Main), SUBMENU_DEPTH);
			TestEqual(TEXT("Attack's target picker"), CameraDepthFor(ECombatMenuDepth::TargetSelection, ECombatMenuDepth::Main), MAIN_MENU_DEPTH);
			TestEqual(TEXT("a skill's target picker"), CameraDepthFor(ECombatMenuDepth::TargetSelection, ECombatMenuDepth::Submenu), SUBMENU_DEPTH);
			TestEqual(TEXT("a skill's Allies / Enemies step"), CameraDepthFor(ECombatMenuDepth::TargetCategory, ECombatMenuDepth::Submenu), SUBMENU_DEPTH);
		});
	});

	Describe("target cut with several enemies (B-400, study R3 / §9, Q-400)", [this]()
	{
		It("re-aims from the boss-height turn view it is given, in every style (B-400 x B-405; B-600f: Over the Shoulder too)", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, TurnTestThreeEnemies());
			const FVector Feet = TurnTestThreeEnemies()[0];
			for (const ETurnViewStyle Style : {ETurnViewStyle::CentredWide, ETurnViewStyle::OverTheShoulder})
			{
				const FTransform Base = FCombatCameraRules::ComputeTurnView(Style, Frame, CommandMenuRules::MAIN_MENU_DEPTH);
				const FTransform Low = FBossFramingRules::ApplyHeight(Base, EEnemyCameraHeight::Low, Style, Frame);
				const FTransform FromLow = FCombatCameraRules::ComputeTargetViewFrom(Style, Frame, Low, Feet, TARGET_TEST_PERSON_HEIGHT, TARGET_TEST_SEVERAL);
				const FString Name = UEnum::GetValueAsString(Style);
				TestTrue(FString::Printf(TEXT("%s: the re-aim stands where the low turn view stands"), *Name),
						 FromLow.GetLocation().Equals(Low.GetLocation()));
				TestTrue(FString::Printf(TEXT("%s: the boss height is really lower"), *Name), Low.GetLocation().Z < Base.GetLocation().Z);
			}
		});

		It("keeps each target's feet, head and HP bar on screen, in every style, for several positions and sizes", [this]()
		{
			const TArray<FVector> Enemies = TurnTestThreeEnemies();
			const FCombatCameraFrame Frames[] = {TurnViewTestFrame(FVector::ZeroVector, Enemies), TurnViewTestFrame(TURN_TEST_SIDE_MEMBER, Enemies)};
			TArray<FVector> Targets = Enemies;
			Targets.Add(TARGET_TEST_ALLY);
			for (const FCombatCameraFrame &Frame : Frames)
			{
				for (const ETurnViewStyle Style : {ETurnViewStyle::CentredWide, ETurnViewStyle::OverTheShoulder, ETurnViewStyle::Tactical})
				{
					for (const FVector &Feet : Targets)
					{
						for (const float Height : {TARGET_TEST_PERSON_HEIGHT, TARGET_TEST_GOLEM_HEIGHT})
						{
							const FTransform View = FCombatCameraRules::ComputeTargetView(Style, Frame, Feet, Height, CommandMenuRules::MAIN_MENU_DEPTH, TARGET_TEST_SEVERAL);
							const FVector Head = Feet + FVector::UpVector * Height;
							const FVector Bar = FCombatCameraRules::GetTargetHealthBarPoint(Feet, Height);
							const FString Name = FString::Printf(TEXT("%s, target %s, %.0f cm"), *UEnum::GetValueAsString(Style), *Feet.ToString(), Height);
							for (const FVector &Point : {Feet, Head, Bar})
							{
								TestTrue(FString::Printf(TEXT("%s: %s on screen"), *Name, *CameraFraming::GetThirdsCell(ProjectInTurnView(View, Point))),
										 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Point));
							}
						}
					}
				}
			}
		});

		It("gives the turn view itself for one target, in every style and at either menu depth", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, {TURN_TEST_ONE_ENEMY});
			for (const ETurnViewStyle Style : {ETurnViewStyle::CentredWide, ETurnViewStyle::OverTheShoulder, ETurnViewStyle::Tactical})
			{
				for (const int32 Depth : {CommandMenuRules::MAIN_MENU_DEPTH, CommandMenuRules::SUBMENU_DEPTH})
				{
					const FTransform View = FCombatCameraRules::ComputeTargetView(Style, Frame, TURN_TEST_ONE_ENEMY, TARGET_TEST_PERSON_HEIGHT, Depth, TARGET_TEST_ONE);
					TestTrue(FString::Printf(TEXT("%s depth %d: no move"), *UEnum::GetValueAsString(Style), Depth),
							 View.Equals(FCombatCameraRules::ComputeTurnView(Style, Frame, Depth)));
				}
			}
		});

		It("over the shoulder (B-600f, Q-600f): stays low behind the character where the turn view stands and turns to face each target; a short blend", [this]()
		{
			const TArray<FVector> Enemies = TurnTestThreeEnemies();
			for (const FVector &Member : {FVector::ZeroVector, TURN_TEST_SIDE_MEMBER})
			{
				const FCombatCameraFrame Frame = TurnViewTestFrame(Member, Enemies);
				const FTransform Turn = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame);
				for (const FVector &Feet : Enemies)
				{
					const FTransform View = FCombatCameraRules::ComputeTargetView(ETurnViewStyle::OverTheShoulder, Frame, Feet, TARGET_TEST_PERSON_HEIGHT,
																				  CommandMenuRules::MAIN_MENU_DEPTH, TARGET_TEST_SEVERAL);
					const FString Name = FString::Printf(TEXT("member %s, target %s"), *Member.ToCompactString(), *Feet.ToCompactString());
					TestTrue(Name + TEXT(": the turn view's own spot (no move up or across: no top-down view)"),
							 View.GetLocation().Equals(Turn.GetLocation(), TURN_TEST_LOCATION_TOLERANCE));
					TestTrue(Name + TEXT(": behind the character (the lens on the party's side of it)"),
							 FVector::DotProduct(Member - View.GetLocation(), Frame.TowardEnemies) > 0.0f);
					TestTrue(Name + TEXT(": the target centred left to right"), FMath::Abs(ProjectInTurnView(View, Feet).X) < CameraFraming::THIRD_LINE);
				}
			}
			TestTrue(TEXT("a short blend, no cut"), FCombatCameraRules::GetTargetViewBlendSeconds(ETurnViewStyle::OverTheShoulder) > 0.0f);
		});

		It("centred wide: the same place, re-aimed toward the target; a short blend", [this]()
		{
			const TArray<FVector> Enemies = TurnTestThreeEnemies();
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, Enemies);
			const FTransform Turn = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame);
			const FVector Side = Enemies[0];
			const FTransform View = FCombatCameraRules::ComputeTargetView(ETurnViewStyle::CentredWide, Frame, Side, TARGET_TEST_PERSON_HEIGHT,
																		  CommandMenuRules::MAIN_MENU_DEPTH, TARGET_TEST_SEVERAL);
			TestTrue(TEXT("same place"), View.GetLocation().Equals(Turn.GetLocation(), TURN_TEST_LOCATION_TOLERANCE));
			TestTrue(TEXT("the target nearer the middle"), FMath::Abs(ProjectInTurnView(View, Side).X) < FMath::Abs(ProjectInTurnView(Turn, Side).X));
			TestTrue(TEXT("a short blend"), FCombatCameraRules::GetTargetViewBlendSeconds(ETurnViewStyle::CentredWide) > 0.0f);
		});

		It("cycles the highlight forward and back, wrapping at both ends", [this]()
		{
			using CommandMenuRules::CycleIndex;
			TestEqual(TEXT("next"), CycleIndex(0, 1, TARGET_TEST_SEVERAL), 1);
			TestEqual(TEXT("wraps forward"), CycleIndex(TARGET_TEST_SEVERAL - 1, 1, TARGET_TEST_SEVERAL), 0);
			TestEqual(TEXT("wraps back"), CycleIndex(0, -1, TARGET_TEST_SEVERAL), TARGET_TEST_SEVERAL - 1);
			TestEqual(TEXT("a big step is one step"), CycleIndex(0, TARGET_TEST_SEVERAL + 1, TARGET_TEST_SEVERAL), 1);
			TestEqual(TEXT("no step"), CycleIndex(1, 0, TARGET_TEST_SEVERAL), 1);
			TestEqual(TEXT("out of range: the first"), CycleIndex(INDEX_NONE, 1, TARGET_TEST_SEVERAL), 0);
			TestEqual(TEXT("one target stays"), CycleIndex(0, 1, TARGET_TEST_ONE), 0);
			TestEqual(TEXT("none"), CycleIndex(0, 1, 0), INDEX_NONE);
		});
	});

	Describe("Intel's close-up (B-587, D-262)", [this]()
	{
		It("frames each enemy and ally from the front, nearer than the target view, in the screen's left two-thirds", [this]()
		{
			const TArray<FVector> Enemies = TurnTestThreeEnemies();
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, Enemies);
			TArray<FVector> Subjects = Enemies;
			Subjects.Append({FVector::ZeroVector, TARGET_TEST_ALLY});
			for (const FVector &Feet : Subjects)
			{
				for (const float Height : {TARGET_TEST_PERSON_HEIGHT, TARGET_TEST_GOLEM_HEIGHT})
				{
					const FTransform View = FCombatCameraRules::ComputeIntelView(Frame, Feet, Height);
					const FTransform Target = FCombatCameraRules::ComputeTargetView(ETurnViewStyle::OverTheShoulder, Frame, Feet, Height,
																					CommandMenuRules::MAIN_MENU_DEPTH, TARGET_TEST_SEVERAL);
					const FVector Head = Feet + FVector::UpVector * Height;
					const FString Name = FString::Printf(TEXT("%s, %.0f cm"), *Feet.ToString(), Height);
					for (const FVector &Point : {Feet, Head})
					{
						TestTrue(FString::Printf(TEXT("%s: on screen"), *Name),
								 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Point));
						TestTrue(FString::Printf(TEXT("%s: left of the panel (D-262 a)"), *Name), ProjectInTurnView(View, Point).X < CameraFraming::THIRD_LINE);
					}
					TestTrue(FString::Printf(TEXT("%s: left of centre"), *Name), ProjectInTurnView(View, Feet).X < 0.0f);
					const float CloseHeight = ProjectInTurnView(View, Head).Y - ProjectInTurnView(View, Feet).Y;
					const float TargetHeight = ProjectInTurnView(Target, Head).Y - ProjectInTurnView(Target, Feet).Y;
					TestTrue(FString::Printf(TEXT("%s: nearer than the target view (D-262 c)"), *Name), CloseHeight > TargetHeight);
					const bool bEnemy = Feet.X > Frame.ArenaCentre.X;
					TestTrue(FString::Printf(TEXT("%s: from the side it faces (front)"), *Name), bEnemy ? View.GetLocation().X < Feet.X : View.GetLocation().X > Feet.X);
				}
			}
		});

		It("moves to a clear angle when another fighter stands in front of the character (B-587 QA)", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(FVector::ZeroVector, TurnTestThreeEnemies());
			const FVector Feet = TARGET_TEST_ALLY;
			const FVector Middle = Feet + FVector::UpVector * TARGET_TEST_PERSON_HEIGHT * 0.5f;
			const FTransform Clear = FCombatCameraRules::ComputeIntelView(Frame, Feet, TARGET_TEST_PERSON_HEIGHT);
			const FVector InFront = (Clear.GetLocation() + Middle) * 0.5f;
			const FTransform View = FCombatCameraRules::ComputeIntelView(Frame, Feet, TARGET_TEST_PERSON_HEIGHT, {InFront});
			TestFalse(TEXT("another angle"), View.Equals(Clear));
			const float BlockerDepth = FVector::DotProduct(InFront - View.GetLocation(), View.GetRotation().GetForwardVector());
			const float AllyDepth = FVector::DotProduct(Middle - View.GetLocation(), View.GetRotation().GetForwardVector());
			const bool bOffTheAlly = BlockerDepth >= AllyDepth
				|| FMath::Abs(ProjectInTurnView(View, InFront).X - ProjectInTurnView(View, Middle).X) > INTEL_TEST_OFF_SUBJECT;
			TestTrue(TEXT("the fighter in front is off the ally"), bOffTheAlly);
			TestTrue(TEXT("the ally still in frame, left of the panel"), CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Feet)
				&& ProjectInTurnView(View, Middle).X < CameraFraming::THIRD_LINE);
			const FVector FarBelow = Middle - FVector::UpVector * INTEL_TEST_FAR_BELOW;
			TestTrue(TEXT("nobody in front: the first angle"), FCombatCameraRules::ComputeIntelView(Frame, Feet, TARGET_TEST_PERSON_HEIGHT, {FarBelow}).Equals(Clear));
		});
	});

	Describe("the cinematic window (B-370, D-162, Q-370)", [this]()
	{
		const float Read = FCombatCameraRules::MinDefenseReadSeconds;

		It("cuts a placed window short so it ends the read time before the first defendable moment", [this, Read]()
		{
			FCinematicWindowTiming Timing;
			Timing.bHasAuthoredWindow = true;
			Timing.AuthoredStart = 0.0f;
			Timing.AuthoredEnd = 3.0f;
			Timing.bHasDefendable = true;
			Timing.FirstDefendable = 2.0f;
			float End = 0.0f;
			TestTrue(TEXT("a window"), FCombatCameraRules::ResolveWindowEnd(Timing, End));
			TestEqual(TEXT("clamped"), End, 2.0f - Read, KINDA_SMALL_NUMBER);
			Timing.AuthoredEnd = 0.5f;
			FCombatCameraRules::ResolveWindowEnd(Timing, End);
			TestEqual(TEXT("an early placed end stays"), End, 0.5f, KINDA_SMALL_NUMBER);
			Timing.FirstDefendable = Read * 0.5f;
			FCombatCameraRules::ResolveWindowEnd(Timing, End);
			TestEqual(TEXT("a hit too soon: no cinematic"), End, 0.0f, KINDA_SMALL_NUMBER);
		});

		It("runs to the wind-up end when no range is placed, still clamped", [this, Read]()
		{
			FCinematicWindowTiming Timing;
			Timing.bHasWindUpEnd = true;
			Timing.WindUpEnd = 1.0f;
			Timing.bHasDefendable = true;
			Timing.FirstDefendable = 3.0f;
			float End = 0.0f;
			FCombatCameraRules::ResolveWindowEnd(Timing, End);
			TestEqual(TEXT("the wind-up end"), End, 1.0f, KINDA_SMALL_NUMBER);
			Timing.bHasWindUpEnd = false;
			FCombatCameraRules::ResolveWindowEnd(Timing, End);
			TestEqual(TEXT("no wind-up leg: the read time alone"), End, 3.0f - Read, KINDA_SMALL_NUMBER);
			TestFalse(TEXT("nothing placed, nothing to defend: no hand-off"), FCombatCameraRules::ResolveWindowEnd(FCinematicWindowTiming(), End));
		});

		It("hands the defending viewer to Defence and everyone else to the watch view", [this]()
		{
			TestEqual(TEXT("defending"), FCombatCameraRules::SelectHandOffMode(true, true, false), ECombatCameraMode::Defence);
			TestEqual(TEXT("defending, no sequence"), FCombatCameraRules::SelectHandOffMode(true, false, false), ECombatCameraMode::Defence);
			TestEqual(TEXT("not defending keeps the cinematic"), FCombatCameraRules::SelectHandOffMode(false, true, false), ECombatCameraMode::Action);
			TestEqual(TEXT("not defending, no sequence: watch"), FCombatCameraRules::SelectHandOffMode(false, false, false), ECombatCameraMode::NotYourTurn);
			TestEqual(TEXT("movement off: static (D-078)"), FCombatCameraRules::SelectHandOffMode(true, true, true), ECombatCameraMode::Static);
		});

		Describe("the side-on Defence view (B-402, R10, R10b)", [this]()
		{
			const FVector Attacker(1000.0f, 0.0f, 0.0f);
			const float HalfHeight = 90.0f;
			const auto WholeOnScreen = [this, HalfHeight](const FTransform &View, const FVector &Who, const TCHAR *Name)
			{
				for (const float Z : {-HalfHeight, 0.0f, HalfHeight})
				{
					TestTrue(FString::Printf(TEXT("%s on screen at %+.0f cm"), Name, Z),
							 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Who + FVector(0.0f, 0.0f, Z)));
				}
			};

			It("one target at the strike point (melee): a low side-on two-shot with both fighters whole on screen, from the weapon side", [this, WholeOnScreen]()
			{
				const FVector Defender = FVector::ZeroVector;
				const FVector Attacker(300.0f, 0.0f, 0.0f);  // S-119: side-on is the melee shot; as they stand (ranged) is defender-weighted
				const FTransform View = FCombatCameraRules::ComputeDefenceView({Defender}, Attacker);
				WholeOnScreen(View, Defender, TEXT("defender"));
				WholeOnScreen(View, Attacker, TEXT("attacker"));
				const FVector Mid = (Defender + Attacker) * 0.5f;
				TestTrue(TEXT("side-on: further across the axis than along it"),
						 FMath::Abs(View.GetLocation().Y) > FMath::Abs(View.GetLocation().X - Mid.X));
				TestTrue(TEXT("the attacker's right (weapon) side"), View.GetLocation().Y < 0.0f);
				const FTransform Turn = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, CombatCameraTestFrame());
				TestTrue(TEXT("low: below the turn view"), View.GetLocation().Z < Turn.GetLocation().Z);
				TestTrue(TEXT("nearer the defender than the attacker"),
						 FVector::Dist(View.GetLocation(), Defender) < FVector::Dist(View.GetLocation(), Attacker));
			});

			It("S-119: one target as they stand (ranged): defender-weighted, the defender at least 30% tall, the attacker and its shot's path in frame", [this, WholeOnScreen]()
			{
				constexpr float DEFENDER_MIN_SHARE = 0.3f;
				constexpr float BODY_HALF_HEIGHT = 88.0f;
				constexpr float LENS_HALF_TAN = 0.5625f;  // 90 degrees on a 16:9 lens
				const FVector Defender = FVector::ZeroVector;
				const FTransform Turn = FCombatCameraRules::ComputeView(ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, CombatCameraTestFrame());
				for (const FVector &Attacker : {FVector(1000.0f, 0.0f, 0.0f), FVector(1450.0f, 0.0f, 0.0f)})
				{
					const FTransform View = FCombatCameraRules::ComputeDefenceView({Defender}, Attacker);
					const float Share = FCombatCameraRules::GetHeightShare(View, Defender, BODY_HALF_HEIGHT, LENS_HALF_TAN);
					TestTrue(*FString::Printf(TEXT("attacker at %.0f: the defender reads large (%.2f)"), Attacker.X, Share), Share >= DEFENDER_MIN_SHARE);
					WholeOnScreen(View, Defender, TEXT("defender"));
					WholeOnScreen(View, Attacker, TEXT("attacker (its wind-up and launch)"));
					for (const float Along : {0.25f, 0.5f, 0.75f})
					{
						TestTrue(*FString::Printf(TEXT("attacker at %.0f: the shot's path on screen at %.0f%%"), Attacker.X, Along * 100.0f),
								 CameraFraming::IsOnScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, FMath::Lerp(Attacker, Defender, Along)));
					}
					TestTrue(TEXT("the attacker's right (weapon) side"), View.GetLocation().Y < 0.0f);
					TestTrue(TEXT("low: below the turn view"), View.GetLocation().Z < Turn.GetLocation().Z);
					TestTrue(TEXT("behind the defender's shoulder: nearer it than the attacker"),
							 FVector::Dist(View.GetLocation(), Defender) < FVector::Dist(View.GetLocation(), Attacker));
				}
			});

			It("S-119b: a party of 3, ranged: over the defender's shoulder, the attacker clear of a front-row enemy in the line of sight", [this, WholeOnScreen]()
			{
				constexpr float DEFENDER_MIN_SHARE = 0.3f;
				constexpr float BODY_HALF_HEIGHT = 88.0f;
				constexpr float LENS_HALF_TAN = 0.5625f;  // 90 degrees on a 16:9 lens
				constexpr float MOST_OFF_AXIS_DEGREES = 30.0f;	// over the shoulder: looking within this of the defender-to-attacker line
				constexpr float BODY_HALF_WIDTH = 45.0f;  // two bodies closer across than their half widths at their depths overlap
				const FVector Defender = FVector::ZeroVector;
				const FVector Attacker(1450.0f, 0.0f, 0.0f);
				const TArray<FVector> Mates = {FVector(0.0f, -300.0f, 0.0f), FVector(0.0f, 300.0f, 0.0f)};
				bool bOverShoulder = false;
				const FTransform Open = FCombatCameraRules::ComputeDefenceView({Defender}, Attacker, Mates, &bOverShoulder);
				TestTrue(TEXT("far apart: over the shoulder"), bOverShoulder);
				// a melee enemy right on the open shot's line of sight to the attacker
				const FVector Blocker = FMath::Lerp(Open.GetLocation(), Attacker, 0.7f) * FVector(1.0f, 1.0f, 0.0f);
				TArray<FVector> Others = Mates;
				Others.Add(Blocker);
				const FTransform View = FCombatCameraRules::ComputeDefenceView({Defender}, Attacker, Others, &bOverShoulder);
				TestTrue(TEXT("still over the shoulder"), bOverShoulder);

				const float Share = FCombatCameraRules::GetHeightShare(View, Defender, BODY_HALF_HEIGHT, LENS_HALF_TAN);
				TestTrue(*FString::Printf(TEXT("the defender reads large (%.2f)"), Share), Share >= DEFENDER_MIN_SHARE);
				const FVector Look = View.GetRotation().GetForwardVector().GetSafeNormal2D();
				const float OffAxis = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Look, (Attacker - Defender).GetSafeNormal2D())));
				TestTrue(*FString::Printf(TEXT("behind the shoulder: %.0f degrees off the line to the attacker"), OffAxis), OffAxis <= MOST_OFF_AXIS_DEGREES);
				TestTrue(TEXT("behind the defender"), View.GetLocation().X < Defender.X);
				WholeOnScreen(View, Defender, TEXT("defender"));
				WholeOnScreen(View, Attacker, TEXT("attacker"));

				FVector2D AttackerScreen;
				TestTrue(TEXT("the attacker in front"), CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Attacker, AttackerScreen));
				const FVector Forward = View.GetRotation().GetForwardVector();
				const float AttackerDepth = FVector::DotProduct(Attacker - View.GetLocation(), Forward);
				for (const FVector &Body : Others)
				{
					FVector2D BodyScreen;
					const float Depth = FVector::DotProduct(Body - View.GetLocation(), Forward);
					if (Depth <= 0.0f || Depth >= AttackerDepth ||
						!CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Body, BodyScreen))
					{
						continue;
					}
					const float HalfTan = FMath::Tan(FMath::DegreesToRadians(FCombatCameraRules::DefaultFieldOfView * 0.5f));
					const float Overlap = (BODY_HALF_WIDTH / AttackerDepth + BODY_HALF_WIDTH / Depth) / HalfTan;
					TestTrue(*FString::Printf(TEXT("(%.0f, %.0f) doesn't hide the attacker (%.2f apart across, overlap under %.2f)"), Body.X, Body.Y,
											  FMath::Abs(BodyScreen.X - AttackerScreen.X), Overlap),
							 FMath::Abs(BodyScreen.X - AttackerScreen.X) >= Overlap);
				}

				FCombatCameraRules::ComputeDefenceView({Defender}, FVector(300.0f, 0.0f, 0.0f), Mates, &bOverShoulder);
				TestFalse(TEXT("at the strike point (melee): side-on, not over the shoulder"), bOverShoulder);
			});

			It("several targets: a wide side-on shot that holds every target and the attacker", [this, Attacker, WholeOnScreen]()
			{
				const TArray<FVector> Party = {FVector(0.0f, -300.0f, 0.0f), FVector::ZeroVector, FVector(0.0f, 300.0f, 0.0f)};
				const FTransform Wide = FCombatCameraRules::ComputeDefenceView(Party, Attacker);
				for (int32 Index = 0; Index < Party.Num(); ++Index)
				{
					WholeOnScreen(Wide, Party[Index], *FString::Printf(TEXT("target %d"), Index));
				}
				WholeOnScreen(Wide, Attacker, TEXT("attacker"));
				const FTransform Two = FCombatCameraRules::ComputeDefenceView({FVector::ZeroVector}, Attacker);
				const FVector Mid = (FVector::ZeroVector + Attacker) * 0.5f;
				TestTrue(TEXT("wider than the two-shot"), FVector::Dist2D(Wide.GetLocation(), Mid) > FVector::Dist2D(Two.GetLocation(), Mid));
			});

			It("keeps both fighters on screen when the attacker has closed in to melee range", [this, WholeOnScreen]()
			{
				const FVector Close(150.0f, 0.0f, 0.0f);
				const FTransform View = FCombatCameraRules::ComputeDefenceView({FVector::ZeroVector}, Close);
				WholeOnScreen(View, FVector::ZeroVector, TEXT("defender"));
				WholeOnScreen(View, Close, TEXT("attacker"));
			});

			It("S-119: holds both fighters' middles near the frame's vertical centre, at the strike point and as they stand", [this]()
			{
				constexpr float MOST_OFF_CENTRE = 0.1f;  // of the half-frame: 45% to 55% down
				for (const FVector &Attacker : {FVector(180.0f, 0.0f, 0.0f), FVector(1000.0f, 0.0f, 0.0f)})
				{
					const FTransform View = FCombatCameraRules::ComputeDefenceView({FVector::ZeroVector}, Attacker);
					for (const FVector &Who : {FVector::ZeroVector, Attacker})
					{
						FVector2D Screen;
						const bool bInFront = CameraFraming::ProjectToScreen(View, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Who, Screen);
						TestTrue(*FString::Printf(TEXT("attacker at %.0f: %s mid-frame (%.2f of the half-frame off centre)"), Attacker.X,
												  Who.IsZero() ? TEXT("defender") : TEXT("attacker"), Screen.Y),
								 bInFront && FMath::Abs(Screen.Y) <= MOST_OFF_CENTRE);
					}
				}
			});
		});

		It("keeps a shot still while the viewer defends: no shake and no FOV punch (B-402, R10, R11)", [this]()
		{
			FCameraShotContext Context;
			Context.Targets = {FVector(1000.0f, 0.0f, 0.0f)};
			Context.bCritical = true;
			const FCameraShot Punch = FCombatCameraRules::ComputeShot(ECameraShotMoment::Impact, Context, FSkillCameraTuning());
			const FCameraShot Steady = FCombatCameraRules::SteadyForDefence(Punch, true);
			TestEqual(TEXT("defending: no shake"), Steady.ShakeScale, 0.0f);
			TestEqual(TEXT("defending: no punch"), Steady.FieldOfView, FCombatCameraRules::DefaultFieldOfView);
			TestTrue(TEXT("defending: same framing"), Steady.End.Equals(Punch.End));
			TestTrue(TEXT("the test shot has a shake to drop"), Punch.ShakeScale > 0.0f);
			const FCameraShot Free = FCombatCameraRules::SteadyForDefence(Punch, false);
			TestEqual(TEXT("not defending: the shake stays"), Free.ShakeScale, Punch.ShakeScale);
			TestEqual(TEXT("not defending: the punch stays"), Free.FieldOfView, Punch.FieldOfView);

			Context.bRanged = false;
			Context.bAllowRush = true;
			const FCameraShot Rush = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context, FSkillCameraTuning());
			TestTrue(TEXT("the test rush has blur to drop"), Rush.MotionBlur > 0.0f);
			TestEqual(TEXT("defending: no rush blur"), FCombatCameraRules::SteadyForDefence(Rush, true).MotionBlur, 0.0f);
			TestEqual(TEXT("not defending: the rush blur stays"), FCombatCameraRules::SteadyForDefence(Rush, false).MotionBlur, Rush.MotionBlur);
		});

		It("reads nothing from a skill without a montage", [this]()
		{
			const FCinematicWindowTiming Timing = FCombatCameraRules::ReadWindowTiming(NewObject<UAbilityData>(GetTransientPackage()), 1.0f, false);
			TestFalse(TEXT("no window"), Timing.bHasAuthoredWindow);
			TestFalse(TEXT("nothing to defend"), Timing.bHasDefendable);
		});
	});

	Describe("shot patterns (B-371, Q-371)", [this]()
	{
		const auto Context = [](TArray<FVector> Targets = {FVector(1000.0f, 0.0f, 0.0f)})
		{
			FCameraShotContext Out;
			Out.Targets = MoveTemp(Targets);
			return Out;
		};

		It("winds up over the caster's shoulder and pushes in", [this, Context]()
		{
			const FCameraShot Shot = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), FSkillCameraTuning());
			TestTrue(TEXT("behind the caster"), Shot.End.GetLocation().X < 0.0f);
			TestTrue(TEXT("pushes in"), Shot.Start.GetLocation().X < Shot.End.GetLocation().X);
			TestTrue(TEXT("right shoulder"), Shot.End.GetLocation().Y > 0.0f);
			TestTrue(TEXT("over time"), Shot.BlendSeconds > 0.0f);
			FSkillCameraTuning Left;
			Left.Side = ECameraShotSide::Left;
			TestTrue(TEXT("left shoulder when tuned"), FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), Left).End.GetLocation().Y < 0.0f);
		});

		It("rushes in fast with motion blur on a melee wind-up; a spell keeps the slow push (B-403, R5)", [this, Context]()
		{
			const FCameraShot Melee = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), FSkillCameraTuning());
			FCameraShotContext SpellContext = Context();
			SpellContext.bRanged = true;
			const FCameraShot Spell = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, SpellContext, FSkillCameraTuning());
			TestTrue(TEXT("melee: a short rush (0.3 s or less)"), Melee.BlendSeconds > 0.0f && Melee.BlendSeconds <= 0.3f);
			TestTrue(TEXT("melee: motion blur"), Melee.MotionBlur > 0.0f);
			TestTrue(TEXT("melee: moves toward the target"), Melee.End.GetLocation().X - Melee.Start.GetLocation().X > 0.0f);
			TestTrue(TEXT("spell: slower than the rush"), Spell.BlendSeconds > Melee.BlendSeconds);
			TestEqual(TEXT("spell: no blur"), Spell.MotionBlur, 0.0f);
			FCameraShotContext Calm = Context();
			Calm.bAllowRush = false;
			const FCameraShot Still = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Calm, FSkillCameraTuning());
			TestEqual(TEXT("movement off: no blur"), Still.MotionBlur, 0.0f);
			TestTrue(TEXT("movement off: the slow push"), Still.BlendSeconds > Melee.BlendSeconds);
		});

		It("frames caster and target side-on on impact, low, with a small FOV punch and a light shake, larger on a crit (B-403, R6)", [this, Context]()
		{
			const FCameraShot Hit = FCombatCameraRules::ComputeShot(ECameraShotMoment::Impact, Context(), FSkillCameraTuning());
			const FVector Caster = FVector::ZeroVector;
			const FVector Target(1000.0f, 0.0f, 0.0f);
			const FVector Look = Hit.End.GetRotation().GetForwardVector();
			TestTrue(TEXT("side-on: looks across the caster-target line"), FMath::Abs(Look.X) < 0.5f);
			TestTrue(TEXT("three-quarter front: on the caster's side of the middle"), Hit.End.GetLocation().X < 500.0f);
			TestTrue(TEXT("low"), Hit.End.GetLocation().Z < 100.0f);
			TestTrue(TEXT("caster on screen"), CameraFraming::IsOnScreen(Hit.End, Hit.FieldOfView, CameraFraming::DEFAULT_ASPECT, Caster));
			TestTrue(TEXT("target on screen"), CameraFraming::IsOnScreen(Hit.End, Hit.FieldOfView, CameraFraming::DEFAULT_ASPECT, Target));
			FCameraShotContext Close = Context({FVector(150.0f, 0.0f, 0.0f)});
			const FCameraShot Melee = FCombatCameraRules::ComputeShot(ECameraShotMoment::Impact, Close, FSkillCameraTuning());
			TestTrue(TEXT("melee distance: both on screen"),
					 CameraFraming::IsOnScreen(Melee.End, Melee.FieldOfView, CameraFraming::DEFAULT_ASPECT, Caster)
						 && CameraFraming::IsOnScreen(Melee.End, Melee.FieldOfView, CameraFraming::DEFAULT_ASPECT, FVector(150.0f, 0.0f, 0.0f)));
			const float Punch = FCombatCameraRules::DefaultFieldOfView - Hit.FieldOfView;
			TestTrue(TEXT("a small FOV punch (10 degrees or less)"), Punch > 0.0f && Punch <= 10.0f);
			TestTrue(TEXT("no big shake on a normal hit"), Hit.ShakeScale <= 0.5f);
			TestTrue(TEXT("a shake"), Hit.ShakeScale > 0.0f);
			FCameraShotContext CritContext = Context();
			CritContext.bCritical = true;
			const FCameraShot Crit = FCombatCameraRules::ComputeShot(ECameraShotMoment::Impact, CritContext, FSkillCameraTuning());
			TestTrue(TEXT("crit: a bigger punch"), Crit.FieldOfView < Hit.FieldOfView);
			TestTrue(TEXT("crit: a bigger shake"), Crit.ShakeScale > Hit.ShakeScale);
			FSkillCameraTuning Calm;
			Calm.ShakeScale = 0.0f;
			const FCameraShot Still = FCombatCameraRules::ComputeShot(ECameraShotMoment::Impact, CritContext, Calm);
			TestEqual(TEXT("no shake when tuned off"), Still.ShakeScale, 0.0f);
			TestEqual(TEXT("no punch when tuned off"), Still.FieldOfView, FCombatCameraRules::DefaultFieldOfView);
		});

		It("pulls out for several targets, further the wider they stand", [this, Context]()
		{
			TestEqual(TEXT("one target: Impact"), FCombatCameraRules::ImpactMomentFor(1), ECameraShotMoment::Impact);
			TestEqual(TEXT("two: Spread"), FCombatCameraRules::ImpactMomentFor(2), ECameraShotMoment::Spread);
			const FCameraShot Close = FCombatCameraRules::ComputeShot(ECameraShotMoment::Spread,
				Context({FVector(1000.0f, -100.0f, 0.0f), FVector(1000.0f, 100.0f, 0.0f)}), FSkillCameraTuning());
			const FCameraShot Far = FCombatCameraRules::ComputeShot(ECameraShotMoment::Spread,
				Context({FVector(1000.0f, -600.0f, 0.0f), FVector(1000.0f, 600.0f, 0.0f)}), FSkillCameraTuning());
			TestTrue(TEXT("wider spread: further back"), Far.End.GetLocation().X < Close.End.GetLocation().X);
		});

		It("holds a spread still for the whole effect: no move after the pull-out, no shake, no punch (B-403, R8)", [this, Context]()
		{
			const TArray<FVector> Targets = {FVector(1000.0f, -600.0f, 0.0f), FVector(1000.0f, 600.0f, 0.0f)};
			FCameraShotContext CritContext = Context(Targets);
			CritContext.bCritical = true;
			const FCameraShot Spread = FCombatCameraRules::ComputeShot(ECameraShotMoment::Spread, CritContext, FSkillCameraTuning());
			TestTrue(TEXT("one transform: nothing to blend"), Spread.Start.Equals(Spread.End));
			TestTrue(TEXT("held long after its blend"), FCombatCameraRules::BlendShot(Spread, 10.0f).Equals(Spread.End));
			TestEqual(TEXT("no shake, even on a crit"), Spread.ShakeScale, 0.0f);
			TestEqual(TEXT("no FOV punch"), Spread.FieldOfView, FCombatCameraRules::DefaultFieldOfView);
			for (const FVector &Target : Targets)
			{
				TestTrue(TEXT("every target on screen"), CameraFraming::IsOnScreen(Spread.End, Spread.FieldOfView, CameraFraming::DEFAULT_ASPECT, Target));
			}
		});

		It("follows the projectile on the Cast shot, or holds on the target", [this, Context]()
		{
			FCameraShotContext Flying = Context();
			Flying.Projectile = FVector(400.0f, 0.0f, 600.0f);
			const FCameraShot Follow = FCombatCameraRules::ComputeShot(ECameraShotMoment::Cast, Flying, FSkillCameraTuning());
			const FVector ToProjectile = (Flying.Projectile.GetValue() - Follow.End.GetLocation()).GetSafeNormal();
			TestTrue(TEXT("looks at the projectile"), FVector::DotProduct(Follow.End.GetRotation().GetForwardVector(), ToProjectile) > 0.99f);
			FSkillCameraTuning Hold;
			Hold.bFollowProjectile = false;
			const FCameraShot Held = FCombatCameraRules::ComputeShot(ECameraShotMoment::Cast, Flying, Hold);
			const FVector ToTarget = (FVector(1000.0f, 0.0f, 0.0f) - Held.End.GetLocation()).GetSafeNormal();
			TestTrue(TEXT("tuned off: looks at the target"), FVector::DotProduct(Held.End.GetRotation().GetForwardVector(), ToTarget) > 0.99f);
		});

		It("changes with the tuning: distance and style", [this, Context]()
		{
			const float Base = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), FSkillCameraTuning()).End.GetLocation().X;
			FSkillCameraTuning Twice;
			Twice.DistanceScale = 2.0f;
			TestEqual(TEXT("twice as far back"), FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), Twice).End.GetLocation().X, Base * 2.0, 0.01);
			FSkillCameraTuning Close, Wide;
			Close.Style = ECameraShotStyle::Close;
			Wide.Style = ECameraShotStyle::Wide;
			TestTrue(TEXT("Wide sits further back than Close"),
					 FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), Wide).End.GetLocation().X
						 < FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), Close).End.GetLocation().X);
			FCameraShotContext Ranged = Context();
			Ranged.bRanged = true;
			TestTrue(TEXT("Default frames a ranged skill wide"),
					 FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Ranged, FSkillCameraTuning()).End.GetLocation().X < Base);
		});

		It("blends from start to end and holds at the end", [this, Context]()
		{
			const FCameraShot Shot = FCombatCameraRules::ComputeShot(ECameraShotMoment::WindUp, Context(), FSkillCameraTuning());
			TestTrue(TEXT("at the start"), FCombatCameraRules::BlendShot(Shot, 0.0f).GetLocation().Equals(Shot.Start.GetLocation(), 0.1f));
			TestTrue(TEXT("at the end"), FCombatCameraRules::BlendShot(Shot, 1.0f).GetLocation().Equals(Shot.End.GetLocation(), 0.1f));
			TestTrue(TEXT("held past the end"), FCombatCameraRules::BlendShot(Shot, 2.0f).GetLocation().Equals(Shot.End.GetLocation(), 0.1f));
		});

		It("plays a skill's own CameraSequence instead (a signature move)", [this]()
		{
			UAbilityData *Plain = NewObject<UAbilityData>(GetTransientPackage());
			TestTrue(TEXT("no sequence: the patterns"), FCombatCameraRules::UsesShotPatterns(Plain));
			UAbilityData *Signature = NewObject<UAbilityData>(GetTransientPackage());
			Signature->CameraSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/LS_SignatureTest.LS_SignatureTest")));
			TestFalse(TEXT("its own sequence wins"), FCombatCameraRules::UsesShotPatterns(Signature));
			TestFalse(TEXT("no skill: nothing"), FCombatCameraRules::UsesShotPatterns(nullptr));
		});
	});

	Describe("wide beats and the party handover (B-404, study R12, R16)", [this]()
	{
		It("cuts to the hand-over wide after an action, holds, then sweeps fast into the next hero's view (B-600g, §6)", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(TURN_TEST_SIDE_MEMBER, {TURN_TEST_ONE_ENEMY});
			const FTurnChangePlan Plan = FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::Turn, ETurnViewStyle::OverTheShoulder, Frame);
			const FTransform Wide = FCombatCameraRules::ComputeWideView(Frame);
			const FTransform Turn = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame);
			TestTrue(TEXT("a wide beat"), Plan.bWideBeat);
			TestTrue(TEXT("through the hand-over wide"), Plan.WideView.GetLocation().Equals(Wide.GetLocation(), TURN_TEST_LOCATION_TOLERANCE));
			TestTrue(TEXT("ends on the next hero's turn view"), Plan.TurnView.GetLocation().Equals(Turn.GetLocation(), TURN_TEST_LOCATION_TOLERANCE));
			TestTrue(TEXT("the wide is higher than the turn view"), Plan.WideView.GetLocation().Z > Plan.TurnView.GetLocation().Z);
			TestEqual(TEXT("a hard cut into the wide"), Plan.BeatBlendSeconds, 0.0f);
			TestEqual(TEXT("held the wide's least time"), Plan.BeatSeconds, FCombatCameraRules::WideMinSeconds);
			TestEqual(TEXT("then the fast sweep"), Plan.HandoverBlendSeconds, FCombatCameraRules::SweepSeconds);
			TestTrue(TEXT("hit end to the next menu about 1 s (E33)"), Plan.BeatSeconds + Plan.HandoverBlendSeconds <= 1.0f);
		});

		It("sweeps sooner when the wide already showed (the leap home cut to it), never before the least time (B-600g)", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const float Partly = FCombatCameraRules::WideMinSeconds * 0.5f;
			TestEqual(TEXT("part of the least time shown: the rest"),
					  FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::Turn, ETurnViewStyle::OverTheShoulder, Frame, Partly).BeatSeconds,
					  FCombatCameraRules::WideMinSeconds - Partly);
			TestEqual(TEXT("shown long enough: sweep at once"),
					  FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::Turn, ETurnViewStyle::OverTheShoulder, Frame, FCombatCameraRules::WideMinSeconds * 2.0f).BeatSeconds,
					  0.0f);
		});

		It("goes through the wide after every action, single-target too, but not on the first turn or with movement off (B-600g)", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			const FTurnChangePlan FirstTurn = FCombatCameraRules::PlanTurnChange(false, ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, Frame);
			const FTurnChangePlan MovementOff = FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::Static, ETurnViewStyle::CentredWide, Frame);
			TestTrue(TEXT("any action: the wide (the plan has no target count)"),
					 FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, Frame).bWideBeat);
			TestFalse(TEXT("first turn: nobody acted"), FirstTurn.bWideBeat);
			TestTrue(TEXT("first turn: straight to the turn view"),
					 FirstTurn.TurnView.Equals(FCombatCameraRules::ComputeTurnView(ETurnViewStyle::CentredWide, Frame), TURN_TEST_LOCATION_TOLERANCE));
			TestFalse(TEXT("movement off: the static view"), MovementOff.bWideBeat);
			const FTransform Static = FCombatCameraRules::ComputeView(ECombatCameraMode::Static, ETurnViewStyle::CentredWide, Frame);
			TestTrue(TEXT("movement off still ends on the static view"), MovementOff.TurnView.GetLocation().Equals(Static.GetLocation(), TURN_TEST_LOCATION_TOLERANCE));
		});

		It("before an enemy's turn: the wide, then no sweep but a slow push-in toward the enemy (B-600g, §6)", [this]()
		{
			FCombatCameraFrame Frame = CombatCameraTestFrame();
			Frame.Focus = TURN_TEST_ONE_ENEMY;
			const FTurnChangePlan EnemyTurn = FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::NotYourTurn, ETurnViewStyle::OverTheShoulder, Frame);
			TestTrue(TEXT("the wide"), EnemyTurn.bWideBeat);
			TestTrue(TEXT("ends on the push-in"),
					 EnemyTurn.TurnView.Equals(FCombatCameraRules::ComputeView(ECombatCameraMode::NotYourTurn, ETurnViewStyle::OverTheShoulder, Frame), TURN_TEST_LOCATION_TOLERANCE));
			TestEqual(TEXT("over the slow push-in's time"), EnemyTurn.HandoverBlendSeconds, FCombatCameraRules::EnemyPushInSeconds);
		});
	});

	Describe("boss cinematics and named attacks (B-406)", [this]()
	{
		It("plays a boss cinematic only with a sequence, a local viewer and cinematics on", [this]()
		{
			using R = FCombatCameraRules;
			TestFalse(TEXT("empty field: nothing"), R::ShouldPlayBossCinematic(false, true, ESkillCinematics::FollowCameraMovement, false));
			TestFalse(TEXT("no viewer (headless): nothing"), R::ShouldPlayBossCinematic(true, false, ESkillCinematics::FollowCameraMovement, false));
			TestTrue(TEXT("set and watched: plays"), R::ShouldPlayBossCinematic(true, true, ESkillCinematics::FollowCameraMovement, false));
			TestFalse(TEXT("camera movement off: skipped by default (D-078)"), R::ShouldPlayBossCinematic(true, true, ESkillCinematics::FollowCameraMovement, true));
			TestTrue(TEXT("cinematics forced on: plays"), R::ShouldPlayBossCinematic(true, true, ESkillCinematics::On, true));
			TestFalse(TEXT("cinematics off: nothing"), R::ShouldPlayBossCinematic(true, true, ESkillCinematics::Off, false));
			TestTrue(TEXT("a cap so a broken sequence can't hang the fight"), R::BossCinematicMaxSeconds > 0.0f);
		});

		It("opens an enemy's named attack on the front shot, every other skill on the wind-up", [this]()
		{
			FSkillCameraTuning Named;
			Named.bNamedAttack = true;
			TestEqual(TEXT("enemy, named"), FCombatCameraRules::OpeningMomentFor(Named, true), ECameraShotMoment::NamedAttack);
			TestEqual(TEXT("party member, named"), FCombatCameraRules::OpeningMomentFor(Named, false), ECameraShotMoment::WindUp);
			TestEqual(TEXT("enemy, not named"), FCombatCameraRules::OpeningMomentFor(FSkillCameraTuning(), true), ECameraShotMoment::WindUp);
		});

		It("frames the named attack from in front of the enemy, looking back at it, pushing in", [this]()
		{
			FCameraShotContext Context;
			Context.Targets = {FVector(1000.0f, 0.0f, 0.0f)};
			const FCameraShot Shot = FCombatCameraRules::ComputeShot(ECameraShotMoment::NamedAttack, Context, FSkillCameraTuning());
			TestTrue(TEXT("in front of the caster, toward its targets"), Shot.End.GetLocation().X > 0.0f);
			TestTrue(TEXT("short of the targets"), Shot.Start.GetLocation().X < 1000.0f);
			TestTrue(TEXT("looks back at the caster"), Shot.End.GetRotation().GetForwardVector().X < 0.0f);
			TestTrue(TEXT("pushes in"), Shot.End.GetLocation().X < Shot.Start.GetLocation().X);
			TestTrue(TEXT("over time"), Shot.BlendSeconds > 0.0f);
			TestEqual(TEXT("no shake"), Shot.ShakeScale, 0.0f);
		});

		It("opens a boss with no opening sequence on a slow push-in from in front of it (S-88)", [this]()
		{
			constexpr float BOSS_HALF_HEIGHT = 150.0f;
			const FVector Boss(1000.0f, 0.0f, 0.0f);
			const float VerticalHalfTan = FCombatCameraRules::GetVerticalHalfTan(FCombatCameraRules::DefaultFieldOfView, 16.0f / 9.0f, true);
			const FCameraShot Shot = FCombatCameraRules::ComputeBossEntranceShot(Boss, BOSS_HALF_HEIGHT, {FVector::ZeroVector, FVector(0.0f, 200.0f, 0.0f)}, VerticalHalfTan);
			TestTrue(TEXT("between the boss and the party"), Shot.End.GetLocation().X < Boss.X && Shot.Start.GetLocation().X > 0.0f);
			TestTrue(TEXT("looks at the boss"), Shot.End.GetRotation().GetForwardVector().X > 0.0f);
			TestTrue(TEXT("pushes in"), Shot.End.GetLocation().X > Shot.Start.GetLocation().X);
			TestEqual(TEXT("slower than a named attack"), Shot.BlendSeconds, FCombatCameraRules::BossEntrancePushSeconds);
			TestTrue(TEXT("the push ends inside the hold"), FCombatCameraRules::BossEntrancePushSeconds <= FCombatCameraRules::BossEntranceSeconds);
			UBossTitleWidget *Title = NewObject<UBossTitleWidget>(GetTransientPackage());
			Title->SetBossName(FText::FromString(TEXT("V")));
			TestEqual(TEXT("the title keeps the name"), Title->GetBossName().ToString(), FString(TEXT("V")));
		});

		It("gives a mini-boss with no boss data the entrance too, on a push that clearly closes in (S-92)", [this]()
		{
			using R = FCombatCameraRules;
			TestTrue(TEXT("Boss rank"), R::HasCodeEntrance(EEncounterRank::Boss));
			TestTrue(TEXT("MiniBoss rank"), R::HasCodeEntrance(EEncounterRank::MiniBoss));
			TestFalse(TEXT("Normal rank"), R::HasCodeEntrance(EEncounterRank::Normal));
			TestFalse(TEXT("Elite rank"), R::HasCodeEntrance(EEncounterRank::Elite));
			constexpr float CLEAR_PUSH_RATIO = 0.5f; // ending under half its start distance reads as clearly closing in
			constexpr float BOSS_HALF_HEIGHT = 100.0f;  // a mini-boss of about 2 m
			const FVector Boss(1000.0f, 0.0f, 0.0f);
			const float VerticalHalfTan = R::GetVerticalHalfTan(R::DefaultFieldOfView, 16.0f / 9.0f, true);
			const FCameraShot Shot = R::ComputeBossEntranceShot(Boss, BOSS_HALF_HEIGHT, {FVector::ZeroVector, FVector(0.0f, 200.0f, 0.0f)}, VerticalHalfTan);
			const float StartDistance = FVector::Dist2D(Shot.Start.GetLocation(), Boss);
			const float EndDistance = FVector::Dist2D(Shot.End.GetLocation(), Boss);
			TestTrue(FString::Printf(TEXT("ends at under half its start distance (%.0f -> %.0f)"), StartDistance, EndDistance), EndDistance < StartDistance * CLEAR_PUSH_RATIO);
			const FCameraShot Close = R::ComputeBossEntranceShot(Boss, BOSS_HALF_HEIGHT, {FVector(800.0f, 0.0f, 0.0f)}, VerticalHalfTan);
			TestTrue(TEXT("starts short of a near party"), Close.Start.GetLocation().X > 800.0f);
		});

		It("S-104: frames an enemy arming a charged skill, only on the arm turn and with cinematics on", [this]()
		{
			using R = FCombatCameraRules;
			constexpr int32 CHARGED = 2;
			TestTrue(TEXT("an enemy arms"), R::PlaysArmBeat(CHARGED, false, true, true));
			TestFalse(TEXT("not its deferred fire"), R::PlaysArmBeat(CHARGED, true, true, true));
			TestFalse(TEXT("not an instant skill"), R::PlaysArmBeat(0, false, true, true));
			TestFalse(TEXT("not the party's own arm"), R::PlaysArmBeat(CHARGED, false, false, true));
			TestFalse(TEXT("not with cinematics off"), R::PlaysArmBeat(CHARGED, false, true, false));
			TestFalse(TEXT("camera movement off turns it off (cinematics follow it)"),
					  R::PlaysArmBeat(CHARGED, false, true, R::ShouldPlayCinematic(ESkillCinematics::FollowCameraMovement, true, true, true)));
		});

		It("S-104: the arm beat is a short push-in in front of the caster, inside its hold", [this]()
		{
			using R = FCombatCameraRules;
			constexpr float SHORT_BEAT_SECONDS = 1.0f; // the brief: about 0.8-1.0 s
			constexpr float HUMAN_HALF_HEIGHT = 90.0f;
			const FVector Caster(1000.0f, 0.0f, 0.0f);
			const float VerticalHalfTan = R::GetVerticalHalfTan(R::DefaultFieldOfView, 16.0f / 9.0f, true);
			const FCameraShot Shot = R::ComputeArmShot(Caster, HUMAN_HALF_HEIGHT, {FVector::ZeroVector, FVector(0.0f, 200.0f, 0.0f)}, VerticalHalfTan);
			TestTrue(TEXT("between the caster and the party"), Shot.End.GetLocation().X < Caster.X && Shot.Start.GetLocation().X > 0.0f);
			TestTrue(TEXT("looks at the caster"), Shot.End.GetRotation().GetForwardVector().X > 0.0f);
			TestTrue(TEXT("pushes in"), Shot.End.GetLocation().X > Shot.Start.GetLocation().X);
			TestEqual(TEXT("its push"), Shot.BlendSeconds, R::ArmBeatPushSeconds);
			TestTrue(TEXT("the push ends inside the beat"), R::ArmBeatPushSeconds <= R::ArmBeatSeconds);
			TestTrue(TEXT("short"), R::ArmBeatSeconds <= SHORT_BEAT_SECONDS);
			const FCameraShot Entrance = R::ComputeBossEntranceShot(Caster, HUMAN_HALF_HEIGHT, {FVector::ZeroVector}, VerticalHalfTan);
			// S-107b: the caster fills the frame at least as much as a boss entrance does (that one reads ~60-70% of the height)
			TestTrue(TEXT("S-107b: as close as a boss entrance or closer"), FVector::Dist2D(Shot.End.GetLocation(), Caster) <= FVector::Dist2D(Entrance.End.GetLocation(), Caster));
			// S-104b: a camera already on the caster (right after its hand-over) must cut to the front, not glide from behind the party
			TestTrue(TEXT("S-104b: the arm shot cuts in"), Shot.bCut);
			TestTrue(TEXT("S-104b: the boss entrance cuts in too"), Entrance.bCut);
		});

		It("S-107c/d: the arm beat and the boss entrance end with the whole subject at ~65% of the frame height, centred, feet in frame", [this]()
		{
			using R = FCombatCameraRules;
			constexpr float FILL_TOLERANCE = 0.03f;
			constexpr float GAME_ASPECT = 16.0f / 9.0f;
			constexpr float WIDE_EDITOR_ASPECT = 2.85f;  // the editor's PIE viewport in the S-107b shot
			const TArray<FVector> Party = {FVector::ZeroVector, FVector(0.0f, 200.0f, 0.0f)};
			const FVector Centre(1500.0f, 0.0f, 150.0f);
			// where a point lands on screen, -1 (bottom) to 1 (top)
			const auto ScreenY = [](const FTransform &Camera, const FVector &Point, float VerticalHalfTan) -> float
			{
				const FVector Local = Camera.InverseTransformPosition(Point);
				return static_cast<float>(Local.Z / (Local.X * VerticalHalfTan));
			};
			TestEqual(TEXT("the engine's default keeps the vertical FOV: the same at any aspect"),
					  R::GetVerticalHalfTan(R::DefaultFieldOfView, WIDE_EDITOR_ASPECT, false), R::GetVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, false));
			TestTrue(TEXT("a kept horizontal FOV narrows the vertical one on a wide screen"),
					 R::GetVerticalHalfTan(R::DefaultFieldOfView, WIDE_EDITOR_ASPECT, true) < R::GetVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, true));
			for (const float HalfHeight : {90.0f, 150.0f, 220.0f})
			{
				for (const float Aspect : {GAME_ASPECT, WIDE_EDITOR_ASPECT})
				{
					for (const bool bKeepsHorizontalFov : {false, true})
					{
						const float VerticalHalfTan = R::GetVerticalHalfTan(R::DefaultFieldOfView, Aspect, bKeepsHorizontalFov);
						const FCameraShot Shots[] = {R::ComputeArmShot(Centre, HalfHeight, Party, VerticalHalfTan),
													 R::ComputeBossEntranceShot(Centre, HalfHeight, Party, VerticalHalfTan)};
						for (const FCameraShot &Shot : Shots)
						{
							const float Head = ScreenY(Shot.End, Centre + FVector::UpVector * HalfHeight, VerticalHalfTan);
							const float Feet = ScreenY(Shot.End, Centre - FVector::UpVector * HalfHeight, VerticalHalfTan);
							const FString Case = FString::Printf(TEXT("%s, half-height %.0f, aspect %.2f, %s FOV kept"),
																 &Shot == &Shots[0] ? TEXT("arm beat") : TEXT("entrance"), HalfHeight, Aspect,
																 bKeepsHorizontalFov ? TEXT("horizontal") : TEXT("vertical"));
							TestEqual(*(TEXT("fills ~65% of the height: ") + Case), (Head - Feet) * 0.5f, R::FitFrameHeightShare, FILL_TOLERANCE);
							TestTrue(*(TEXT("feet in frame: ") + Case), Feet > -1.0f);
							TestTrue(*(TEXT("head in frame: ") + Case), Head < 1.0f);
							TestEqual(*(TEXT("aimed at the body centre: ") + Case), ScreenY(Shot.End, Centre, VerticalHalfTan), 0.0f, FILL_TOLERANCE);
						}
					}
				}
			}
			const float WideHalfTan = R::GetVerticalHalfTan(R::DefaultFieldOfView, WIDE_EDITOR_ASPECT, true);
			const FCameraShot Tall = R::ComputeArmShot(Centre, 220.0f, Party, WideHalfTan);
			TestTrue(TEXT("a big caster still gets a push in"), FVector::Dist(Tall.Start.GetLocation(), Centre) > FVector::Dist(Tall.End.GetLocation(), Centre));
			const float GameHalfTan = R::GetVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, false);
			TestTrue(TEXT("a taller caster is framed from farther"),
					 FVector::Dist(R::ComputeArmShot(Centre, 220.0f, Party, GameHalfTan).End.GetLocation(), Centre) >
						 FVector::Dist(R::ComputeArmShot(Centre, 90.0f, Party, GameHalfTan).End.GetLocation(), Centre));
			TestEqual(TEXT("a caster with no height is framed as the smallest one, not from inside it"),
					  FVector::Dist(R::ComputeArmShot(Centre, 0.0f, Party, GameHalfTan).End.GetLocation(), Centre),
					  FVector::Dist(R::ComputeArmShot(Centre, R::FitMinHalfHeight, Party, GameHalfTan).End.GetLocation(), Centre),
					  static_cast<double>(FILL_TOLERANCE));
			const FCameraShot NearParty = R::ComputeArmShot(Centre, 220.0f, {Centre - FVector(300.0f, 0.0f, 0.0f)}, GameHalfTan);
			TestTrue(TEXT("a near party caps the push: it never runs backwards"),
					 FVector::Dist(NearParty.End.GetLocation(), Centre) <= FVector::Dist(NearParty.Start.GetLocation(), Centre) + FILL_TOLERANCE);
			const FCameraShot NearEntrance = R::ComputeBossEntranceShot(Centre, 400.0f, {Centre - FVector(1000.0f, 0.0f, 0.0f)}, GameHalfTan);
			TestTrue(TEXT("nor the entrance's, for a boss too big for the room"),
					 FVector::Dist(NearEntrance.End.GetLocation(), Centre) <= FVector::Dist(NearEntrance.Start.GetLocation(), Centre) + FILL_TOLERANCE);

			// S-107d: the real projection decides; its M[1][1] is 1 / the vertical half-tan at the view's FOV
			constexpr float NARROW_SHOT_FOV = 60.0f;
			for (const bool bKeepsHorizontalFov : {false, true})
			{
				const float ViewHalfTan = R::GetVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, bKeepsHorizontalFov);
				TestEqual(TEXT("S-107d: the projection's own vertical half-tan, same FOV"),
						  R::VerticalHalfTanFromProjection(1.0f / ViewHalfTan, R::DefaultFieldOfView, R::DefaultFieldOfView), ViewHalfTan, FILL_TOLERANCE);
				TestEqual(TEXT("S-107d: scaled to the shot's FOV, whichever axis is kept"),
						  R::VerticalHalfTanFromProjection(1.0f / ViewHalfTan, R::DefaultFieldOfView, NARROW_SHOT_FOV),
						  R::GetVerticalHalfTan(NARROW_SHOT_FOV, GAME_ASPECT, bKeepsHorizontalFov), FILL_TOLERANCE);
			}

			// S-107e: the combat lens decides, not whichever camera holds the view (PIE logged 0.562 arm beat, 0.750 entrance)
			const FIntPoint FullHd(1920, 1080);
			const FIntPoint WideEditor(1653, 580);
			const float LensHalfTan = R::GetLensVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, FullHd, AspectRatio_MaintainYFOV);
			TestEqual(TEXT("S-107e: a 16:9 lens at 1080p, vertical kept: tan 45 / (16/9), the arm beat's 0.562"), LensHalfTan, 0.5625f, FILL_TOLERANCE);
			TestEqual(TEXT("S-107e: the vertical kept goes through the lens's aspect: any viewport gives the same"),
					  R::GetLensVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, WideEditor, AspectRatio_MaintainYFOV), LensHalfTan, FILL_TOLERANCE);
			TestEqual(TEXT("S-107e: a 4:3 lens gives the entrance's wrong 0.750"),
					  R::GetLensVerticalHalfTan(R::DefaultFieldOfView, 4.0f / 3.0f, FullHd, AspectRatio_MaintainYFOV), 0.75f, FILL_TOLERANCE);
			TestEqual(TEXT("S-107e: the horizontal kept goes through the viewport's aspect"),
					  R::GetLensVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, WideEditor, AspectRatio_MaintainXFOV),
					  R::GetVerticalHalfTan(R::DefaultFieldOfView, 1653.0f / 580.0f, true), FILL_TOLERANCE);
			TestEqual(TEXT("S-107e: no viewport: the 16:9 fallback"),
					  R::GetLensVerticalHalfTan(R::DefaultFieldOfView, GAME_ASPECT, FIntPoint::ZeroValue, AspectRatio_MaintainYFOV), LensHalfTan, FILL_TOLERANCE);
		});

		It("S-113: the turn view takes the narrowest lens that still shows everyone, eases to it, and a melee defend is framed at the strike", [this]()
		{
			using R = FCombatCameraRules;
			constexpr float SCREEN_MARGIN = 0.1f;  // the S-18 fit's
			constexpr float BODY_HALF_HEIGHT = 88.0f;
			constexpr float LENS_HALF_TAN = 0.5625f;  // 90 degrees on a 16:9 lens (S-107e)
			constexpr float TOLERANCE = 0.01f;
			const auto Looking = [](const FVector &From, const FVector &At) { return FTransform(FRotationMatrix::MakeFromX(At - From).ToQuat(), From); };
			const auto AllShown = [&](const FTransform &View, const TArray<FVector> &Points, float Fov)
			{
				return !Points.ContainsByPredicate([&](const FVector &Point)
					{ return !CameraFraming::IsOnScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Point, SCREEN_MARGIN); });
			};

			FCombatCameraFrame Frame;
			Frame.Focus = FVector::ZeroVector;
			const FTransform View = Looking(FVector(-600.0f, 0.0f, 50.0f), FVector(1200.0f, 0.0f, 0.0f));
			Frame.Enemies = {FVector(1800.0f, -150.0f, 0.0f), FVector(1800.0f, 150.0f, 0.0f)};
			TestEqual(TEXT("a tight enemy line: the floor"), R::ComputeTurnFieldOfView(Frame, View), R::TurnFieldOfViewFloor);
			Frame.PartyMates = {FVector(-900.0f, 0.0f, 0.0f)};
			TestEqual(TEXT("a mate behind the camera doesn't widen it (S-18 drops mates that don't fit)"), R::ComputeTurnFieldOfView(Frame, View),
					  R::TurnFieldOfViewFloor);
			Frame.PartyMates.Reset();

			Frame.Enemies = {FVector(1800.0f, -1400.0f, 0.0f), FVector(1800.0f, 1400.0f, 0.0f)};
			const float Spread = R::ComputeTurnFieldOfView(Frame, View);
			TArray<FVector> Everyone = Frame.Enemies;
			Everyone.Add(Frame.Focus);
			TestTrue(TEXT("a spread line: narrower than the default, wider than the floor"), Spread > R::TurnFieldOfViewFloor && Spread < R::DefaultFieldOfView);
			TestTrue(TEXT("everyone on screen at it"), AllShown(View, Everyone, Spread));
			TestFalse(TEXT("and it's the narrowest: a step narrower loses someone"), AllShown(View, Everyone, Spread - R::TurnFieldOfViewStep));
			Frame.Enemies = {FVector(1800.0f, -5000.0f, 0.0f), FVector(1800.0f, 5000.0f, 0.0f)};
			TestEqual(TEXT("nothing narrower fits: the default, as S-18 left it"), R::ComputeTurnFieldOfView(Frame, View), R::DefaultFieldOfView);

			const FTransform Ahead = Looking(FVector::ZeroVector, FVector(1000.0f, 0.0f, 0.0f));
			TestEqual(TEXT("height share: 88 half-height at 450 on a 0.5625 lens"), R::GetHeightShare(Ahead, FVector(450.0f, 0.0f, 0.0f), BODY_HALF_HEIGHT, LENS_HALF_TAN),
					  BODY_HALF_HEIGHT / (450.0f * LENS_HALF_TAN), TOLERANCE);
			TestEqual(TEXT("behind the camera: none"), R::GetHeightShare(Ahead, FVector(-450.0f, 0.0f, 0.0f), BODY_HALF_HEIGHT, LENS_HALF_TAN), 0.0f);

			FCameraShot Eased;
			Eased.StartFieldOfView = R::DefaultFieldOfView;
			Eased.FieldOfView = 60.0f;
			Eased.BlendSeconds = 1.0f;
			TestEqual(TEXT("the lens eases: at the start"), R::GetPunchedFieldOfView(Eased, 0.0f), R::DefaultFieldOfView, TOLERANCE);
			TestEqual(TEXT("halfway"), R::GetPunchedFieldOfView(Eased, 0.5f), 75.0f, TOLERANCE);
			TestEqual(TEXT("at the end"), R::GetPunchedFieldOfView(Eased, 1.0f), 60.0f, TOLERANCE);
			Eased.StartFieldOfView = 0.0f;
			TestEqual(TEXT("no start lens: no ease"), R::GetPunchedFieldOfView(Eased, 0.0f), 60.0f, TOLERANCE);

			FCameraShot Cut;  // S-116: an attack cut out of the turn view's lens
			Cut.bCut = true;
			Cut.StartFieldOfView = 60.0f;
			Cut.FieldOfView = R::DefaultFieldOfView;
			Cut.DelaySeconds = 1.0f;  // a cut's lens eases from the cut, not after the move's delay
			TestEqual(TEXT("S-116: a cut's lens starts where the turn view's was"), R::GetPunchedFieldOfView(Cut, 0.0f), 60.0f, TOLERANCE);
			TestEqual(TEXT("S-116: halfway through the cut's ease"), R::GetPunchedFieldOfView(Cut, R::CutLensEaseSeconds * 0.5f), 75.0f, TOLERANCE);
			TestEqual(TEXT("S-116: eased in by the end"), R::GetPunchedFieldOfView(Cut, R::CutLensEaseSeconds), R::DefaultFieldOfView, TOLERANCE);

			const FVector Defender = FVector::ZeroVector;
			const auto SmallestShare = [&](const FVector &Attacker)
			{
				const FTransform End = R::ComputeDefendShot({Defender}, Attacker).End;
				return FMath::Min(R::GetHeightShare(End, Defender, BODY_HALF_HEIGHT, LENS_HALF_TAN), R::GetHeightShare(End, Attacker, BODY_HALF_HEIGHT, LENS_HALF_TAN));
			};
			constexpr float STRIKE_MIN_SHARE = 0.3f;
			constexpr float STRIKE_OVER_HOME = 1.5f;
			const float AtStrike = SmallestShare(FVector(180.0f, 0.0f, 0.0f));
			const float FromHome = SmallestShare(FVector(1000.0f, 0.0f, 0.0f));
			TestTrue(*FString::Printf(TEXT("framed at the strike, both read large (smaller %.2f)"), AtStrike), AtStrike >= STRIKE_MIN_SHARE);
			TestTrue(*FString::Printf(TEXT("far larger than framed from home (%.2f)"), FromHome), AtStrike > FromHome * STRIKE_OVER_HOME);
		});

		It("keeps each phase's cinematic with its phase", [this]()
		{
			UBossData *Data = NewObject<UBossData>(GetTransientPackage());
			FBossPhase First;
			First.CinematicSequence = TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/LS_BossPhaseTest.LS_BossPhaseTest")));
			Data->Phases = {First, FBossPhase()};
			UBossPhaseComponent *Phases = NewObject<UBossPhaseComponent>(GetTransientPackage());
			Phases->Setup(Data);
			TestFalse(TEXT("phase 0: its sequence"), Phases->GetPhaseCinematic(0).IsNull());
			TestTrue(TEXT("phase 1: empty"), Phases->GetPhaseCinematic(1).IsNull());
			TestTrue(TEXT("out of range: empty"), Phases->GetPhaseCinematic(2).IsNull());
			TestTrue(TEXT("its boss data"), Phases->GetBossData() == Data);
		});
	});

	Describe("no reset between actions (B-401, study R4)", [this]()
	{
		It("sends the second action of a turn back to the same turn transform, with the same sweep as a turn change (B-600g)", [this]()
		{
			const FCombatCameraFrame Frame = TurnViewTestFrame(TURN_TEST_SIDE_MEMBER, {TURN_TEST_ONE_ENEMY});
			for (const ETurnViewStyle Style : {ETurnViewStyle::CentredWide, ETurnViewStyle::OverTheShoulder, ETurnViewStyle::Tactical})
			{
				const FTurnChangePlan TurnStart = FCombatCameraRules::PlanTurnChange(true, ECombatCameraMode::Turn, Style, Frame);
				const FSameTurnReturnPlan Return = FCombatCameraRules::PlanSameTurnReturn(true, ECombatCameraMode::Turn, Style, Frame);
				const FString Name = UEnum::GetValueAsString(Style);
				TestTrue(Name + TEXT(": a return"), Return.bReturn);
				TestTrue(Name + TEXT(": the turn start's own transform"), Return.TurnView.Equals(TurnStart.TurnView, TURN_TEST_LOCATION_TOLERANCE));
				TestTrue(Name + TEXT(": a blend, not a cut"), Return.BlendSeconds > 0.0f);
				TestEqual(Name + TEXT(": the turn change's sweep (E33: back over the same shoulder)"), Return.BlendSeconds, TurnStart.HandoverBlendSeconds);
			}
		});

		It("leaves the camera alone before any action, on an enemy's watch view and with movement off", [this]()
		{
			const FCombatCameraFrame Frame = CombatCameraTestFrame();
			TestFalse(TEXT("asked again without acting (a refused pick)"),
					  FCombatCameraRules::PlanSameTurnReturn(false, ECombatCameraMode::Turn, ETurnViewStyle::CentredWide, Frame).bReturn);
			TestFalse(TEXT("an enemy's turn"),
					  FCombatCameraRules::PlanSameTurnReturn(true, ECombatCameraMode::NotYourTurn, ETurnViewStyle::CentredWide, Frame).bReturn);
			TestFalse(TEXT("movement off: the static view"),
					  FCombatCameraRules::PlanSameTurnReturn(true, ECombatCameraMode::Static, ETurnViewStyle::CentredWide, Frame).bReturn);
		});
	});
}

BEGIN_DEFINE_SPEC(FCombatCameraDirectorSpec, "WoR.Combat.Camera.Director",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
TUniquePtr<FWoRTestWorld> TestWorld;
ACombatOrchestrator *Orchestrator = nullptr;
AActor *Hero = nullptr;
AActor *Foe = nullptr;

UBossPhaseComponent *MakeFoeABoss(const TSoftObjectPtr<ULevelSequence> &Opening = TSoftObjectPtr<ULevelSequence>())
{
	UBossData *Data = NewObject<UBossData>(GetTransientPackage());
	Data->OpeningSequence = Opening;
	Data->Phases.Add(FBossPhase());
	UBossPhaseComponent *Phases = NewObject<UBossPhaseComponent>(Foe);
	Foe->AddInstanceComponent(Phases);
	Phases->RegisterComponent();
	Phases->Setup(Data);
	return Phases;
}
END_DEFINE_SPEC(FCombatCameraDirectorSpec)

void FCombatCameraDirectorSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
		Orchestrator = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>() : nullptr;
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
	});

	It("gives every combatant a camera for the fight and removes them after", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
		{
			return;
		}

		Orchestrator->StartCombat({Hero}, {Foe});
		TestTrue(TEXT("in combat"), Director->IsInCombat());
		TestEqual(TEXT("one camera per combatant"), Director->GetCameraCount(), 2);
		TestNotNull(TEXT("hero has a camera"), Hero->FindComponentByClass<UCombatCameraComponent>());
		TestNotNull(TEXT("follows the first turn"), Director->GetViewedActor());

		Orchestrator->ForceEndCombat(ECombatState::Victory);
		TestFalse(TEXT("out of combat"), Director->IsInCombat());
		TestEqual(TEXT("no cameras left"), Director->GetCameraCount(), 0);
		TestNull(TEXT("hero's camera removed"), Hero->FindComponentByClass<UCombatCameraComponent>());
	});

	It("fits only standing combatants in the turn view: never a fallen or hidden one (S-18)", [this]()
	{
		UCharacterDataComponent *FoeData = Foe ? Foe->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestTrue(TEXT("setup"), FoeData != nullptr))
		{
			return;
		}

		FoeData->bIsAlive = true;
		TestTrue(TEXT("a living, shown enemy is fitted"), UCombatCameraDirector::IsStandingForFraming(Foe));
		FoeData->bIsAlive = false;
		TestFalse(TEXT("a fallen enemy is not"), UCombatCameraDirector::IsStandingForFraming(Foe));
		FoeData->bIsAlive = true;
		Foe->SetActorHiddenInGame(true);
		TestFalse(TEXT("a hidden enemy is not"), UCombatCameraDirector::IsStandingForFraming(Foe));
		TestFalse(TEXT("nothing is not"), UCombatCameraDirector::IsStandingForFraming(nullptr));
	});

	It("fires the turn handover once per turn start, whoever acts (B-404, study R16)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		AActor *SecondHero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Hero && SecondHero && Foe))
		{
			return;
		}
		Director->BeginCombat({Hero, SecondHero}, {Foe}, nullptr);
		TestEqual(TEXT("none before the first turn"), Director->GetHandoverCount(), 0);
		const TArray<AActor *> TurnOrder = {Hero, SecondHero, Foe, Hero, Hero};
		for (int32 Turn = 0; Turn < TurnOrder.Num(); ++Turn)
		{
			Orchestrator->OnActorTurnStarted.Broadcast(TurnOrder[Turn], Turn + 1);
			TestEqual(FString::Printf(TEXT("one handover after turn start %d"), Turn + 1), Director->GetHandoverCount(), Turn + 1);
		}
		TestTrue(TEXT("follows the last turn"), Director->GetViewedActor() == Hero);
		Director->EndCombat();
		Director->BeginCombat({Hero, SecondHero}, {Foe}, nullptr);
		TestEqual(TEXT("a new fight counts from zero"), Director->GetHandoverCount(), 0);
		Director->EndCombat();
	});

	It("fires a pending handover exactly once when a turn, or an action, starts inside the beat (B-404)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		AActor *SecondHero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && SecondHero && Foe))
		{
			return;
		}
		Viewer->SetAsLocalPlayerController();
		Director->SetViewerForTests(Viewer);
		Director->BeginCombat({Hero, SecondHero}, {Foe}, Executor);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 1);
		TestEqual(TEXT("first turn: at once"), Director->GetHandoverCount(), 1);

		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActorTurnStarted.Broadcast(SecondHero, 2);
		TestTrue(TEXT("hero -> hero after an action: a wide beat"), Director->IsHandoverPending());
		TestEqual(TEXT("the beat holds the handover"), Director->GetHandoverCount(), 1);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 3);
		TestFalse(TEXT("the next turn ran the pending one"), Director->IsHandoverPending());
		TestEqual(TEXT("the pending one once, then turn 3's own"), Director->GetHandoverCount(), 3);

		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActorTurnStarted.Broadcast(SecondHero, 4);
		TestTrue(TEXT("a wide beat again"), Director->IsHandoverPending());
		Executor->OnActionStarted.Broadcast(SecondHero, FAction(), 0);
		TestFalse(TEXT("the action ran the pending one"), Director->IsHandoverPending());
		TestEqual(TEXT("once for turn 4"), Director->GetHandoverCount(), 4);
		Executor->OnActionStarted.Broadcast(SecondHero, FAction(), 0);
		TestEqual(TEXT("a second action of the turn adds none"), Director->GetHandoverCount(), 4);
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
	});

	It("S-129: the camera holds on a self buff's caster before the next turn's hand-over, so its effect reads", [this]()
	{
		constexpr int32 TICKS_INSIDE_HOLD = 50;  // 0.5 s of the 0.8 s hold
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && Foe))
		{
			return;
		}
		Viewer->SetAsLocalPlayerController();
		Director->BeginCombat({Hero}, {Foe}, Executor);
		Director->SetViewerForTests(Viewer);
		USpellData *SelfSpell = NewObject<USpellData>(GetTransientPackage());
		SelfSpell->TargetType = ETargetType::Self;
		FAction SelfCast;
		SelfCast.ActionType = EActionType::Spell;
		SelfCast.SpellData = SelfSpell;
		SelfCast.Targets = {Foe};

		for (const bool bBuff : {true, false})
		{
			SelfSpell->BaseDamage = bBuff ? 0 : 10;  // a self spell with damage is no support cast
			const TCHAR *What = bBuff ? TEXT("Buff") : TEXT("Self spell with damage");
			Orchestrator->OnActorTurnStarted.Broadcast(Foe, 1);
			TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
			Executor->OnActionStarted.Broadcast(Foe, SelfCast, 0);
			const int32 HandoversBefore = Director->GetHandoverCount();
			Orchestrator->OnActorTurnStarted.Broadcast(Hero, 2);
			TestEqual(FString::Printf(TEXT("%s: the hero's turn start is held"), What), Director->IsTurnStartHeld(), bBuff);
			TestWorld->Tick(TICKS_INSIDE_HOLD);
			TestEqual(FString::Printf(TEXT("%s: still held on the caster 0.5 s on"), What), Director->IsTurnStartHeld(), bBuff);
			TestEqual(FString::Printf(TEXT("%s: no hand-over yet"), What), Director->GetHandoverCount(), HandoversBefore);
			TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
			TestFalse(FString::Printf(TEXT("%s: the hold is over"), What), Director->IsTurnStartHeld());
			TestTrue(FString::Printf(TEXT("%s: then the hero's turn"), What), Director->GetHandoverCount() > HandoversBefore && Director->GetViewedActor() == Hero);
		}
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
	});

	It("S-104: an enemy arming a charged skill gets the arm beat, and the next turn's camera waits for it", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && Foe))
		{
			return;
		}
		Viewer->SetAsLocalPlayerController();
		Director->BeginCombat({Hero}, {Foe}, Executor);
		Director->SetViewerForTests(Viewer);
		Orchestrator->OnActorTurnStarted.Broadcast(Foe, 1);
		UAbilityData *Charged = NewObject<UAbilityData>(GetTransientPackage());
		Charged->ActivationDelay = 2;
		FAction Arm;
		Arm.ActionType = EActionType::Ability;
		Arm.SkillData = Charged;
		Arm.Targets = {Hero};

		Executor->OnActionStarted.Broadcast(Foe, Arm, 0);
		TestTrue(TEXT("the beat plays"), Director->IsArmBeatPlaying());
		TestEqual(TEXT("on the caster's shot"), Director->GetCurrentMode(), ECombatCameraMode::Action);
		TestTrue(TEXT("S-107b: no command menu or turn order over the beat"), Director->IsArmBeatHidingHud());
		const int32 HandoversBefore = Director->GetHandoverCount();
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 2);
		TestEqual(TEXT("the hero's turn camera waits for the beat"), Director->GetHandoverCount(), HandoversBefore);
		TestTrue(TEXT("S-107b: the HUD stays hidden while the turn waits for the beat"), Director->IsArmBeatHidingHud());
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("the beat is over"), Director->IsArmBeatPlaying());
		TestFalse(TEXT("S-107b: the HUD is back"), Director->IsArmBeatHidingHud());
		TestTrue(TEXT("then the hero's turn"), Director->GetHandoverCount() > HandoversBefore && Director->GetViewedActor() == Hero);

		Executor->OnActionStarted.Broadcast(Hero, Arm, 0);
		TestFalse(TEXT("the party's own arm has no beat"), Director->IsArmBeatPlaying());
		FAction Fire = Arm;
		Fire.bIsDeferredFire = true;
		Executor->OnActionStarted.Broadcast(Foe, Fire, 0);
		TestFalse(TEXT("nor the charged skill's fire"), Director->IsArmBeatPlaying());
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
	});

	It("S-107b: in a fight, the next action request waits for an enemy's arm beat and goes out when the HUD comes back", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>(GetTransientPackage());
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && Foe))
		{
			return;
		}
		TStrongObjectPtr<UBossCinematicRecorder> HeldRecorder(Recorder);
		Viewer->SetAsLocalPlayerController();
		Orchestrator->StartCombat({Hero}, {Foe});
		Director->SetViewerForTests(Viewer);
		ON_SCOPE_EXIT
		{
			Director->SetViewerForTests(nullptr);
		};
		Recorder->Listen(Director);
		Recorder->ListenRequests(Orchestrator);
		UAbilityData *Charged = NewObject<UAbilityData>(GetTransientPackage());
		TStrongObjectPtr<UAbilityData> HeldCharged(Charged);
		Charged->ActivationDelay = 2;
		FAction Arm;
		Arm.ActionType = EActionType::Ability;
		Arm.SkillData = Charged;
		Arm.Targets = {Hero};

		Executor->OnActionStarted.Broadcast(Foe, Arm, 0);
		if (!TestTrue(TEXT("the beat plays and hides the HUD"), Director->IsArmBeatHidingHud() && Recorder->HudHidden.Num() > 0 && Recorder->HudHidden.Last()))
		{
			Orchestrator->ForceEndCombat(ECombatState::Victory);
			return;
		}
		const int32 RequestsBefore = Recorder->Requested.Num();
		Orchestrator->OnActionCompleted();
		TestWorld->Tick(BEAT_TEST_SETTLE_TICKS);
		TestTrue(TEXT("the next request is held"), Orchestrator->IsHoldingForArmBeat());
		TestEqual(TEXT("no menu under the beat"), Recorder->Requested.Num(), RequestsBefore);

		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("the HUD is back"), Director->IsArmBeatHidingHud());
		TestFalse(TEXT("shown by the beat's end"), Recorder->HudHidden.Last());
		TestFalse(TEXT("the hold is released"), Orchestrator->IsHoldingForArmBeat());
		TestEqual(TEXT("the held request went out once"), Recorder->Requested.Num(), RequestsBefore + 1);
		Orchestrator->ForceEndCombat(ECombatState::Victory);
	});

	It("S-122: the next turn waits for a hit reaction still playing: no menu request until it ends; S-122b: the HUD stays up", [this]()
	{
		constexpr float HIT_REACTION_SECONDS = 0.5f;
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>(GetTransientPackage());
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && Viewer && Hero && Foe))
		{
			return;
		}
		TStrongObjectPtr<UBossCinematicRecorder> HeldRecorder(Recorder);
		Viewer->SetAsLocalPlayerController();
		Orchestrator->StartCombat({Hero}, {Foe});
		Director->SetViewerForTests(Viewer);
		ON_SCOPE_EXIT
		{
			Director->SetViewerForTests(nullptr);
			Director->SetHitReactionSecondsForTests({});
		};
		Recorder->Listen(Director);
		Recorder->ListenRequests(Orchestrator);
		const AActor *Ended = Orchestrator->GetCurrentActor();

		Director->SetHitReactionSecondsForTests(HIT_REACTION_SECONDS);
		const int32 RequestsBefore = Recorder->Requested.Num();
		const int32 HudChangesBefore = Recorder->HudHidden.Num();
		Orchestrator->OnActionCompleted();
		TestWorld->Tick(BEAT_TEST_SETTLE_TICKS);
		TestTrue(TEXT("the turn moved on"), Orchestrator->GetCurrentActor() != Ended);
		TestTrue(TEXT("the camera holds the turn start over the hit"), Director->IsTurnStartHeld());
		TestFalse(TEXT("S-122b: the HUD stays up (turn order, HP bars)"), Director->IsArmBeatHidingHud());
		TestEqual(TEXT("S-122b: no HUD hide"), Recorder->HudHidden.Num(), HudChangesBefore);
		TestTrue(TEXT("the next request is held"), Orchestrator->IsHoldingForArmBeat());
		TestEqual(TEXT("no menu over the hit"), Recorder->Requested.Num(), RequestsBefore);

		Director->SetHitReactionSecondsForTests(0.0f);  // the reaction has played out
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("the turn start has played"), Director->IsTurnStartHeld());
		TestEqual(TEXT("S-122b: still no HUD hide"), Recorder->HudHidden.Num(), HudChangesBefore);
		TestFalse(TEXT("the hold is released"), Orchestrator->IsHoldingForArmBeat());
		TestEqual(TEXT("the held request went out once"), Recorder->Requested.Num(), RequestsBefore + 1);

		const int32 RequestsNoHit = Recorder->Requested.Num();
		Orchestrator->OnActionCompleted();
		TestWorld->Tick(BEAT_TEST_SETTLE_TICKS);
		TestFalse(TEXT("no hit reaction playing: no hold"), Director->IsTurnStartHeld() || Orchestrator->IsHoldingForArmBeat());
		TestEqual(TEXT("the request goes out at once"), Recorder->Requested.Num(), RequestsNoHit + 1);
		Orchestrator->ForceEndCombat(ECombatState::Victory);
	});

	It("S-123: a fighter acting again waits until it is home: no menu request while it still moves home", [this]()
	{
		constexpr float HOME_MOVE_SECONDS = 0.5f;
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UTurnManager *TurnManager = TestWorld->GetSubsystem<UTurnManager>();
		UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>(GetTransientPackage());
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && TurnManager && Viewer && Hero && Foe))
		{
			return;
		}
		TStrongObjectPtr<UBossCinematicRecorder> HeldRecorder(Recorder);
		Viewer->SetAsLocalPlayerController();
		Orchestrator->StartCombat({Hero}, {Foe});
		Director->SetViewerForTests(Viewer);
		ON_SCOPE_EXIT
		{
			Director->SetViewerForTests(nullptr);
			Director->SetHomeMoveSecondsForTests({});
		};
		Recorder->Listen(Director);
		Recorder->ListenRequests(Orchestrator);
		if (!TestTrue(TEXT("the hero's turn"), Orchestrator->GetCurrentActor() == Hero))
		{
			return;
		}

		TurnManager->GrantBonusTurn(Hero);
		Director->SetHomeMoveSecondsForTests(HOME_MOVE_SECONDS);  // its return animation still plays
		const int32 RequestsBefore = Recorder->Requested.Num();
		Orchestrator->OnActionCompleted();
		TestWorld->Tick(BEAT_TEST_SETTLE_TICKS);
		TestTrue(TEXT("the hero acts again"), Orchestrator->GetCurrentActor() == Hero);
		TestTrue(TEXT("the camera holds its turn start"), Director->IsTurnStartHeld());
		TestTrue(TEXT("its request is held"), Orchestrator->IsHoldingForArmBeat());
		TestEqual(TEXT("no menu while it still moves home"), Recorder->Requested.Num(), RequestsBefore);

		Director->SetHomeMoveSecondsForTests(0.0f);  // home
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("the turn start has played"), Director->IsTurnStartHeld());
		TestEqual(TEXT("the menu request went out once"), Recorder->Requested.Num(), RequestsBefore + 1);
		Orchestrator->ForceEndCombat(ECombatState::Victory);
	});

	It("S-119c: the defend shot the plan and the hand-off share keeps the attacker clear of every other standing fighter", [this]()
	{
		constexpr float BODY_HALF_WIDTH = 45.0f; // matches CombatCameraDefence::BodyHalfWidth (CombatCameraTypes.cpp)
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		AActor *Mate = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *Blocker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Executor && Hero && Foe && Mate && Blocker))
		{
			return;
		}
		const auto PlaceAt = [](AActor *Fighter, const FVector &Location)
		{
			if (!Fighter->GetRootComponent())  // test fighters are bare actors: no root, nothing to move
			{
				USceneComponent *Root = NewObject<USceneComponent>(Fighter);
				Fighter->SetRootComponent(Root);
				Root->RegisterComponent();
			}
			Fighter->SetActorLocation(Location);
		};
		const FVector AttackerAt(1450.0f, 0.0f, 0.0f);
		PlaceAt(Hero, FVector::ZeroVector);
		PlaceAt(Mate, FVector(0.0f, 300.0f, 0.0f));
		PlaceAt(Foe, AttackerAt);
		// the Breaker in front of the Ember, on the line the unchecked shot looks down
		const FTransform Unchecked = FCombatCameraRules::ComputeDefenceView({FVector::ZeroVector}, AttackerAt);
		PlaceAt(Blocker, FMath::Lerp(Unchecked.GetLocation(), AttackerAt, 0.7f) * FVector(1.0f, 1.0f, 0.0f));
		Director->BeginCombat({Hero, Mate}, {Foe, Blocker}, Executor);

		bool bOverShoulder = false;
		const FTransform View = Director->ComputeDefendShotFor(Foe, {Hero}, AttackerAt, &bOverShoulder).End;
		TestTrue(TEXT("over the defender's shoulder"), bOverShoulder);
		TestTrue(TEXT("checked against the mate and the blocker (not the attacker or the defender)"),
				 View.Equals(FCombatCameraRules::ComputeDefendShot({FVector::ZeroVector}, AttackerAt, {Mate->GetActorLocation(), Blocker->GetActorLocation()}).End));
		const float HalfTan = FMath::Tan(FMath::DegreesToRadians(FCombatCameraRules::DefaultFieldOfView * 0.5f));
		const auto BlockerHidesAttacker = [&](const FTransform &Shot)
		{
			const FVector Forward = Shot.GetRotation().GetForwardVector();
			const float AttackerDepth = FVector::DotProduct(AttackerAt - Shot.GetLocation(), Forward);
			const float BlockerDepth = FVector::DotProduct(Blocker->GetActorLocation() - Shot.GetLocation(), Forward);
			FVector2D AttackerScreen;
			FVector2D BlockerScreen;
			if (BlockerDepth <= 0.0f || BlockerDepth >= AttackerDepth ||
				!CameraFraming::ProjectToScreen(Shot, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, AttackerAt, AttackerScreen) ||
				!CameraFraming::ProjectToScreen(Shot, FCombatCameraRules::DefaultFieldOfView, CameraFraming::DEFAULT_ASPECT, Blocker->GetActorLocation(), BlockerScreen))
			{
				return false;
			}
			const float Overlap = (BODY_HALF_WIDTH / AttackerDepth + BODY_HALF_WIDTH / BlockerDepth) / HalfTan;
			return FMath::Abs(AttackerScreen.X - BlockerScreen.X) < Overlap;
		};
		TestTrue(TEXT("the unchecked view is hidden by the blocker (the setup matters)"), BlockerHidesAttacker(Unchecked));
		TestFalse(TEXT("the checked view keeps the attacker clear of the blocker"), BlockerHidesAttacker(View));

		if (UCharacterDataComponent *BlockerData = Blocker->FindComponentByClass<UCharacterDataComponent>())
		{
			BlockerData->bIsAlive = false;
			TestTrue(TEXT("a fallen fighter blocks nothing"),
					 Director->ComputeDefendShotFor(Foe, {Hero}, AttackerAt).End.Equals(FCombatCameraRules::ComputeDefendShot({FVector::ZeroVector}, AttackerAt, {Mate->GetActorLocation()}).End));
		}
		Director->EndCombat();
	});

	It("returns to the same hero's turn view between actions of one turn, through the wide, with no turn change (B-401, B-600g)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		AActor *SecondHero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && SecondHero && Foe))
		{
			return;
		}
		Viewer->SetAsLocalPlayerController();
		Director->BeginCombat({Hero, SecondHero}, {Foe}, Executor);
		Director->SetViewerForTests(Viewer);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 1);
		Orchestrator->OnActionRequested.Broadcast(Hero);
		TestEqual(TEXT("the turn start's own ask is no return"), Director->GetSameTurnReturnCount(), 0);

		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActionRequested.Broadcast(Hero);
		TestEqual(TEXT("asked again after an action: a return"), Director->GetSameTurnReturnCount(), 1);
		TestTrue(TEXT("E33: the hand-over wide between actions of one turn too (B-600g)"), Director->IsHandoverPending());
		TestEqual(TEXT("on the wide"), Director->GetCurrentMode(), ECombatCameraMode::NotYourTurn);
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("then the sweep"), Director->IsHandoverPending());
		TestEqual(TEXT("the same hero's turn view again"), Director->GetCurrentMode(), ECombatCameraMode::Turn);
		TestTrue(TEXT("still Hero"), Director->GetViewedActor() == Hero);
		TestEqual(TEXT("no handover between actions of one turn"), Director->GetHandoverCount(), 1);
		Orchestrator->OnActionRequested.Broadcast(Hero);
		TestEqual(TEXT("no action since the last ask: none"), Director->GetSameTurnReturnCount(), 1);
		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActionRequested.Broadcast(Hero);
		TestEqual(TEXT("a third action's ask: a return"), Director->GetSameTurnReturnCount(), 2);
		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActionRequested.Broadcast(SecondHero);
		TestEqual(TEXT("another actor asked after Hero acted: no return"), Director->GetSameTurnReturnCount(), 2);
		TestTrue(TEXT("still following Hero"), Director->GetViewedActor() == Hero);

		Orchestrator->OnActorTurnStarted.Broadcast(SecondHero, 2);
		TestTrue(TEXT("hero -> hero after acting: the wide beat"), Director->IsHandoverPending());
		Orchestrator->OnActionRequested.Broadcast(SecondHero);
		TestEqual(TEXT("a new turn's ask is no return"), Director->GetSameTurnReturnCount(), 2);

		Director->SetCameraMovementOff(true);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 3);
		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActionRequested.Broadcast(Hero);
		TestEqual(TEXT("movement off: no return"), Director->GetSameTurnReturnCount(), 2);
		TestEqual(TEXT("movement off: static"), Director->GetCurrentMode(), ECombatCameraMode::Static);
		Director->SetCameraMovementOff(false);

		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Director->PreviewKillShot(EKillShotKind::Normal);
		if (TestEqual(TEXT("the kill shot is on screen"), Director->GetCurrentMode(), ECombatCameraMode::KillShot))
		{
			Orchestrator->OnActionRequested.Broadcast(Hero);
			TestEqual(TEXT("asked again under a kill shot: no return"), Director->GetSameTurnReturnCount(), 2);
			TestEqual(TEXT("the kill shot stays"), Director->GetCurrentMode(), ECombatCameraMode::KillShot);
		}
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
		Director->BeginCombat({Hero, SecondHero}, {Foe}, Executor);
		TestEqual(TEXT("a new fight counts from zero"), Director->GetSameTurnReturnCount(), 0);
		Director->EndCombat();
	});

	It("drops a pending handover when the fight ends, and never fires one for a preview (B-404)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		AActor *SecondHero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && SecondHero && Foe))
		{
			return;
		}
		Viewer->SetAsLocalPlayerController();
		Director->SetViewerForTests(Viewer);
		Director->BeginCombat({Hero, SecondHero}, {Foe}, Executor);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 1);
		Executor->OnActionStarted.Broadcast(Hero, FAction(), 0);
		Orchestrator->OnActorTurnStarted.Broadcast(SecondHero, 2);
		TestTrue(TEXT("a wide beat"), Director->IsHandoverPending());
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
		TestFalse(TEXT("the fight's end dropped it"), Director->IsHandoverPending());
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestEqual(TEXT("its timer was cleared: nothing fires later"), Director->GetHandoverCount(), 1);

		Director->SetViewerForTests(Viewer);
		Director->BeginCombat({Hero, SecondHero}, {Foe}, Executor);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 1);
		TestTrue(TEXT("a preview plays a beat"), Director->PreviewHandover(1));
		TestEqual(TEXT("a preview fires nothing at its start"), Director->GetHandoverCount(), 1);
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestEqual(TEXT("nor at its end"), Director->GetHandoverCount(), 1);
		TestTrue(TEXT("the turn is unchanged"), Director->GetViewedActor() == Hero);
		TestTrue(TEXT("a second preview"), Director->PreviewHandover(1));
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 2);
		TestEqual(TEXT("the flushed preview fires nothing"), Director->GetHandoverCount(), 2);
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
	});

	It("cuts to the wide after every action, single-target too, then sweeps to the next hero or pushes in on an enemy's turn (B-600g, E33)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		AActor *SecondHero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Executor && Viewer && Hero && SecondHero && Foe))
		{
			return;
		}
		Viewer->SetAsLocalPlayerController();
		Director->BeginCombat({Hero, SecondHero}, {Foe}, Executor);
		Director->SetViewerForTests(Viewer);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 1);

		FAction SingleTarget;
		SingleTarget.Targets = {Foe};
		Executor->OnActionStarted.Broadcast(Hero, SingleTarget, 0);
		Orchestrator->OnActorTurnStarted.Broadcast(SecondHero, 2);
		TestTrue(TEXT("single target: the wide beat too"), Director->IsHandoverPending());
		TestEqual(TEXT("on the wide"), Director->GetCurrentMode(), ECombatCameraMode::NotYourTurn);
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("then the sweep"), Director->IsHandoverPending());
		TestEqual(TEXT("into the next hero's turn view"), Director->GetCurrentMode(), ECombatCameraMode::Turn);
		TestTrue(TEXT("the next hero"), Director->GetViewedActor() == SecondHero);
		TestEqual(TEXT("its handover"), Director->GetHandoverCount(), 2);

		Executor->OnActionStarted.Broadcast(SecondHero, SingleTarget, 0);
		Orchestrator->OnActorTurnStarted.Broadcast(Foe, 3);
		TestTrue(TEXT("before an enemy's turn: the wide beat"), Director->IsHandoverPending());
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestFalse(TEXT("the beat ended"), Director->IsHandoverPending());
		TestEqual(TEXT("then the push-in on the enemy, no sweep"), Director->GetCurrentMode(), ECombatCameraMode::NotYourTurn);
		TestTrue(TEXT("the enemy"), Director->GetViewedActor() == Foe);

		Executor->OnActionStarted.Broadcast(Foe, SingleTarget, 0);
		Orchestrator->OnActorTurnStarted.Broadcast(Hero, 4);
		TestTrue(TEXT("after an enemy's attack: the wide beat"), Director->IsHandoverPending());
		TestWorld->Tick(BEAT_TEST_TICKS_PAST_BEAT);
		TestEqual(TEXT("then the hero's turn view"), Director->GetCurrentMode(), ECombatCameraMode::Turn);
		Director->SetViewerForTests(nullptr);
		Director->EndCombat();
	});

	It("keeps the turn-view setting across a fight restart and on a new orchestrator (B-398, saved)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		USaveSubsystem *Save = TestWorld->GetSubsystem<USaveSubsystem>();
		if (!TestTrue(TEXT("setup"), Director && Save && Hero && Foe))
		{
			return;
		}
		Save->SetTurnViewStyle(ETurnViewStyle::CentredWide);

		Orchestrator->StartCombat({Hero}, {Foe});
		TestEqual(TEXT("the first fight starts Centred Wide"), Director->GetTurnViewStyle(), ETurnViewStyle::CentredWide);
		Director->SetTurnViewStyle(ETurnViewStyle::OverTheShoulder);
		TestEqual(TEXT("the choice is in the save"), Save->GetTurnViewStyle(), ETurnViewStyle::OverTheShoulder);
		Orchestrator->ForceEndCombat(ECombatState::Victory);

		Director->TurnViewStyle = ETurnViewStyle::CentredWide;
		Director->BeginCombat({Hero}, {Foe}, nullptr);
		TestEqual(TEXT("a restarted fight keeps it"), Director->GetTurnViewStyle(), ETurnViewStyle::OverTheShoulder);
		Director->EndCombat();

		ACombatOrchestrator *Next = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
		UCombatCameraDirector *NextDirector = Next ? Next->GetCameraDirector() : nullptr;
		if (!TestNotNull(TEXT("second orchestrator"), NextDirector))
		{
			return;
		}
		NextDirector->BeginCombat({Hero}, {Foe}, nullptr);
		TestEqual(TEXT("a new orchestrator starts with it"), NextDirector->GetTurnViewStyle(), ETurnViewStyle::OverTheShoulder);
		NextDirector->EndCombat();

		Save->SetTurnViewStyle(static_cast<ETurnViewStyle>(TURN_TEST_UNKNOWN_STYLE));
		TestEqual(TEXT("an unknown saved value reads as the default"), Save->GetTurnViewStyle(), ETurnViewStyle::OverTheShoulder);
		Save->SetTurnViewStyle(ETurnViewStyle::OverTheShoulder);
	});

	It("defaults the turn view to over the shoulder, an older save's stored style too (B-600g, Q-600g)", [this]()
	{
		TestEqual(TEXT("new settings"), USaveSubsystem::ReadTurnViewStyle(FSavedSettings()), ETurnViewStyle::OverTheShoulder);
		FSavedSettings Older;
		Older.TurnViewStyle = static_cast<uint8>(ETurnViewStyle::CentredWide);
		TestEqual(TEXT("an older save's Centred Wide gives way"), USaveSubsystem::ReadTurnViewStyle(Older), ETurnViewStyle::OverTheShoulder);
		Older.TurnViewStyle = static_cast<uint8>(ETurnViewStyle::Tactical);
		TestEqual(TEXT("an older save's Tactical is kept"), USaveSubsystem::ReadTurnViewStyle(Older), ETurnViewStyle::Tactical);
		Older.TurnViewStyle = static_cast<uint8>(ETurnViewStyle::CentredWide);
		Older.bTurnViewStylePicked = true;
		TestEqual(TEXT("a style picked since is kept"), USaveSubsystem::ReadTurnViewStyle(Older), ETurnViewStyle::CentredWide);
		USaveSubsystem *Save = TestWorld->GetSubsystem<USaveSubsystem>();
		if (TestNotNull(TEXT("save"), Save))
		{
			Save->SetTurnViewStyle(ETurnViewStyle::Tactical);
			TestEqual(TEXT("setting it marks it picked"), Save->GetTurnViewStyle(), ETurnViewStyle::Tactical);
			Save->SetTurnViewStyle(ETurnViewStyle::OverTheShoulder);
		}
	});

	It("starts a fight with the saved camera movement switch, and the switch writes it back (B-453b)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		USaveSubsystem *Save = TestWorld->GetSubsystem<USaveSubsystem>();
		if (!TestTrue(TEXT("setup"), Director && Save && Hero && Foe))
		{
			return;
		}
		Save->SetFightCameraMovementOff(true);
		Director->BeginCombat({Hero}, {Foe}, nullptr);
		TestTrue(TEXT("the fight starts still"), Director->IsCameraMovementOff());
		Director->SetCameraMovementOff(false);
		TestFalse(TEXT("the switch is in the save"), Save->IsFightCameraMovementOff());
		Director->EndCombat();
		Director->BeginCombat({Hero}, {Foe}, nullptr);
		TestFalse(TEXT("the next fight moves"), Director->IsCameraMovementOff());
		Director->EndCombat();
	});

	It("moves the camera once per menu-depth change and never while browsing one depth (B-399)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UCombatCommandMenuSubsystem *Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		if (!TestTrue(TEXT("setup"), Director && Menu && Viewer && Hero && Foe))
		{
			return;
		}
		Director->SetViewerForTests(Viewer);
		MenuCameraTestAddLoadout(Hero);
		MenuCameraTestAddLoadout(Foe);
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe});
		TestWorld->Tick(MENU_CAMERA_TEST_SETTLE_FRAMES);
		ON_SCOPE_EXIT
		{
			Menu->ClearCombatOrchestrator();
			Director->SetViewerForTests(nullptr);
			if (Orchestrator->GetCombatState() != ECombatState::Idle)
			{
				Orchestrator->ForceEndCombat(ECombatState::Victory);
			}
		};
		if (!TestTrue(TEXT("the hero's menu is open on the hero's turn view"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero &&
																				   Director->GetViewedActor() == Hero &&
																				   Director->GetCurrentMode() == ECombatCameraMode::Turn))
		{
			return;
		}
		TestEqual(TEXT("main menu: depth 0"), Director->GetMenuDepth(), CommandMenuRules::MAIN_MENU_DEPTH);
		TestEqual(TEXT("main menu: no menu move"), Director->GetMenuStepCount(), 0);

		FPieMenuButtonData Abilities;
		Abilities.Category = EPieMenuCategory::Abilities;
		FPieMenuButtonData Items;
		Items.Category = EPieMenuCategory::Items;
		Menu->HandleSelection(Abilities);
		TestEqual(TEXT("a sub-menu: depth 1"), Director->GetMenuDepth(), CommandMenuRules::SUBMENU_DEPTH);
		TestEqual(TEXT("a sub-menu: one move"), Director->GetMenuStepCount(), 1);

		Menu->HandleSelection(Items);
		TestWorld->Tick(MENU_CAMERA_TEST_SETTLE_FRAMES);
		TestEqual(TEXT("browsing: no further move"), Director->GetMenuStepCount(), 1);

		Menu->HandleBack();
		TestEqual(TEXT("cancel: depth 0"), Director->GetMenuDepth(), CommandMenuRules::MAIN_MENU_DEPTH);
		TestEqual(TEXT("cancel: one move back"), Director->GetMenuStepCount(), 2);

		Director->SetCameraMovementOff(true);
		Menu->HandleSelection(Abilities);
		TestEqual(TEXT("movement off: the depth is kept"), Director->GetMenuDepth(), CommandMenuRules::SUBMENU_DEPTH);
		TestEqual(TEXT("movement off: the static view holds (R15)"), Director->GetMenuStepCount(), 2);
		Director->SetCameraMovementOff(false);
	});

	It("turns to each highlighted target with two enemies, back on cancel, and holds with movement off (B-400, B-600f)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UCombatCommandMenuSubsystem *Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		AActor *SecondFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Menu && Viewer && Hero && Foe && SecondFoe))
		{
			return;
		}
		Director->SetViewerForTests(Viewer);
		for (AActor *Actor : {Hero, Foe, SecondFoe})
		{
			MenuCameraTestAddLoadout(Actor);
		}
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero}, {Foe, SecondFoe});
		TestWorld->Tick(MENU_CAMERA_TEST_SETTLE_FRAMES);
		ON_SCOPE_EXIT
		{
			Menu->ClearCombatOrchestrator();
			Director->SetViewerForTests(nullptr);
			if (Orchestrator->GetCombatState() != ECombatState::Idle)
			{
				Orchestrator->ForceEndCombat(ECombatState::Victory);
			}
		};
		if (!TestTrue(TEXT("the hero's menu is open on the hero's turn view"), Menu->IsOpen() && Menu->GetCurrentActor() == Hero &&
																				   Director->GetViewedActor() == Hero &&
																				   Director->GetCurrentMode() == ECombatCameraMode::Turn))
		{
			return;
		}
		FPieMenuButtonData Attack;
		Attack.Category = EPieMenuCategory::Attack;
		Menu->HandleSelection(Attack);
		if (!TestEqual(TEXT("the picker offers both enemies"), Menu->GetHighlightTargetCount(), 2))
		{
			return;
		}
		AActor *First = Menu->GetHighlightedTarget();
		TestNotNull(TEXT("the first target is highlighted on open"), First);
		TestTrue(TEXT("the director follows it"), Director->GetHighlightedTarget() == First && Director->IsTargetViewShowing());
		TestEqual(TEXT("one move"), Director->GetTargetMoveCount(), 1);

		Menu->CycleHighlightedTarget(1);
		AActor *Second = Menu->GetHighlightedTarget();
		TestTrue(TEXT("cycling moves to the other enemy"), Second && Second != First && Director->GetHighlightedTarget() == Second);
		TestEqual(TEXT("one move per press"), Director->GetTargetMoveCount(), 2);
		Menu->CycleHighlightedTarget(1);
		TestTrue(TEXT("and wraps"), Menu->GetHighlightedTarget() == First);
		Menu->HighlightTarget(First);
		TestEqual(TEXT("hovering the highlighted target: no move"), Director->GetTargetMoveCount(), 3);

		Menu->HandleBack();
		TestNull(TEXT("cancel clears the highlight"), Menu->GetHighlightedTarget());
		TestFalse(TEXT("cancel: back to the turn view"), Director->IsTargetViewShowing());
		TestEqual(TEXT("cancel: one move back"), Director->GetTargetMoveCount(), 4);
		TestEqual(TEXT("the menu depth is untouched (Q-399)"), Director->GetMenuDepth(), CommandMenuRules::MAIN_MENU_DEPTH);

		Director->SetCameraMovementOff(true);
		Menu->HandleSelection(Attack);
		Menu->CycleHighlightedTarget(1);
		TestFalse(TEXT("movement off: no target view"), Director->IsTargetViewShowing());
		TestEqual(TEXT("movement off: the static view holds (R15)"), Director->GetTargetMoveCount(), 4);
		Menu->HandleBack();
		Director->SetCameraMovementOff(false);
	});

	It("cuts to Intel's close-up on open and each tab change, back on close, and holds with movement off (B-587, D-262)", [this]()
	{
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		UCombatCommandMenuSubsystem *Menu = TestWorld->GetSubsystem<UCombatCommandMenuSubsystem>();
		APlayerController *Viewer = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<APlayerController>() : nullptr;
		AActor *Ally = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *SecondFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Director && Menu && Viewer && Hero && Ally && Foe && SecondFoe))
		{
			return;
		}
		Director->SetViewerForTests(Viewer);
		for (AActor *Actor : {Hero, Ally, Foe, SecondFoe})
		{
			MenuCameraTestAddLoadout(Actor);
		}
		Menu->SetCombatOrchestrator(Orchestrator);
		Orchestrator->StartCombat({Hero, Ally}, {Foe, SecondFoe});
		TestWorld->Tick(MENU_CAMERA_TEST_SETTLE_FRAMES);
		UBattleHUDWidget *HUD = CreateWidget<UBattleHUDWidget>(TestWorld->GetWorld(), UBattleHUDWidget::StaticClass());
		ON_SCOPE_EXIT
		{
			if (HUD)
			{
				HUD->Teardown();
			}
			Menu->ClearCombatOrchestrator();
			Director->SetViewerForTests(nullptr);
			if (Orchestrator->GetCombatState() != ECombatState::Idle)
			{
				Orchestrator->ForceEndCombat(ECombatState::Victory);
			}
		};
		const UCombatCameraComponent *TurnCamera = Director->GetViewedActor() ? Director->GetViewedActor()->FindComponentByClass<UCombatCameraComponent>() : nullptr;
		const ACameraActor *CameraActor = TurnCamera ? TurnCamera->GetCameraActor() : nullptr;
		if (!TestTrue(TEXT("a party member's turn view, and the HUD"), HUD && CameraActor && Director->GetCurrentMode() == ECombatCameraMode::Turn))
		{
			return;
		}
		HUD->Initialise({Hero, Ally}, {Foe, SecondFoe});
		const FTransform Turn = CameraActor->GetActorTransform();

		HUD->OpenIntel(0);
		TestTrue(TEXT("open: the close-up"), Director->IsIntelViewShowing());
		TestEqual(TEXT("open: one move"), Director->GetIntelMoveCount(), 1);
		TestFalse(TEXT("a cut: there at once, with no tick (D-262 b)"), CameraActor->GetActorTransform().Equals(Turn));
		const int32 TabCount = HUD->GetIntelCardOrder().Num();
		for (int32 Step = 1; Step < TabCount; ++Step)
		{
			HUD->StepIntelTab(1);
			TestEqual(FString::Printf(TEXT("tab %d: one move per tab"), HUD->GetIntelTab() + 1), Director->GetIntelMoveCount(), Step + 1);
			TestTrue(FString::Printf(TEXT("tab %d: the close-up"), HUD->GetIntelTab() + 1), Director->IsIntelViewShowing());
		}
		const int32 MovesOpen = Director->GetIntelMoveCount();
		HUD->SelectIntelTab(HUD->GetIntelTab());
		TestEqual(TEXT("a push on the same tab: no new cut"), Director->GetIntelMoveCount(), MovesOpen);

		HUD->CloseIntel();
		TestFalse(TEXT("close: the close-up is gone"), Director->IsIntelViewShowing());
		TestEqual(TEXT("close: one move back"), Director->GetIntelMoveCount(), MovesOpen + 1);
		TestTrue(TEXT("close: the turn view again, by a cut"), CameraActor->GetActorTransform().Equals(Turn, TURN_TEST_LOCATION_TOLERANCE));

		HUD->OpenIntel(0);
		HUD->SetStatusPanelOpen(true);
		TestFalse(TEXT("the status panel replacing Intel cuts back too"), Director->IsIntelViewShowing());
		TestTrue(TEXT("to the turn view"), CameraActor->GetActorTransform().Equals(Turn, TURN_TEST_LOCATION_TOLERANCE));
		HUD->SetStatusPanelOpen(false);

		Director->SetCameraMovementOff(true);
		const int32 MovesBeforeOff = Director->GetIntelMoveCount();
		const FTransform Still = CameraActor->GetActorTransform();
		HUD->OpenIntel(0);
		HUD->StepIntelTab(1);
		TestTrue(TEXT("movement off: Intel still opens"), HUD->IsIntelOpen());
		TestFalse(TEXT("movement off: no close-up (D-262 d)"), Director->IsIntelViewShowing());
		TestEqual(TEXT("movement off: no move"), Director->GetIntelMoveCount(), MovesBeforeOff);
		TestTrue(TEXT("movement off: the camera stays still"), CameraActor->GetActorTransform().Equals(Still));
		Director->SetCameraMovementOff(false);
		TestTrue(TEXT("movement back on with Intel open: the close-up again"), Director->IsIntelViewShowing());

		AActor *NextActor = Director->GetViewedActor() == Hero ? Ally : Hero;
		const int32 MovesBeforeTurn = Director->GetIntelMoveCount();
		Orchestrator->OnActorTurnStarted.Broadcast(NextActor, 2);
		TestTrue(TEXT("the next party member's turn"), Director->GetViewedActor() == NextActor);
		TestTrue(TEXT("a new turn with Intel open: the close-up again"), Director->IsIntelViewShowing());
		TestEqual(TEXT("one move for it"), Director->GetIntelMoveCount(), MovesBeforeTurn + 1);
		HUD->CloseIntel();
		TestFalse(TEXT("closed: the turn view"), Director->IsIntelViewShowing());
	});

	It("sizes a recruit by its body, not the talk sphere around it (B-587 QA)", [this]()
	{
		AActor *Recruit = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<AActor>() : nullptr;
		if (!TestNotNull(TEXT("setup"), Recruit))
		{
			return;
		}
		UCapsuleComponent *Capsule = NewObject<UCapsuleComponent>(Recruit);
		Capsule->InitCapsuleSize(INTEL_TEST_CAPSULE_RADIUS, INTEL_TEST_CAPSULE_HALF_HEIGHT);
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Recruit->SetRootComponent(Capsule);
		Capsule->RegisterComponent();
		USphereComponent *Talk = NewObject<USphereComponent>(Recruit);
		Talk->SetSphereRadius(INTEL_TEST_TALK_RADIUS);
		Talk->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Talk->SetupAttachment(Capsule);
		Talk->RegisterComponent();
		FVector Feet;
		float Height = 0.0f;
		UCombatCameraDirector::GetTargetShape(Recruit, Feet, Height);
		TestEqual(TEXT("the capsule's height"), Height, INTEL_TEST_CAPSULE_HALF_HEIGHT * 2.0f, INTEL_TEST_SHAPE_TOLERANCE);
		TestEqual(TEXT("its feet"), static_cast<float>(Feet.Z), static_cast<float>(Capsule->GetComponentLocation().Z) - INTEL_TEST_CAPSULE_HALF_HEIGHT, INTEL_TEST_SHAPE_TOLERANCE);
	});

	Describe("boss cinematics (B-406)", [this]()
	{
		It("plays nothing for a boss with empty fields: turn 1 starts at once", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			MakeFoeABoss();
			UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>();
			Recorder->Listen(Director);
			Orchestrator->StartCombat({Hero}, {Foe});
			TestFalse(TEXT("nothing plays"), Director->IsBossCinematicPlaying());
			TestNotNull(TEXT("turn 1 started"), Director->GetViewedActor());
			TestEqual(TEXT("no HUD broadcast"), Recorder->HudHidden.Num(), 0);
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});

		It("starts at once with an opening set but no viewer (headless)", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			MakeFoeABoss(TSoftObjectPtr<ULevelSequence>(FSoftObjectPath(TEXT("/Game/Test/LS_BossOpeningTest.LS_BossOpeningTest"))));
			Orchestrator->StartCombat({Hero}, {Foe});
			TestFalse(TEXT("nothing plays without a viewer"), Director->IsBossCinematicPlaying());
			TestNotNull(TEXT("turn 1 started"), Director->GetViewedActor());
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});

		It("runs an opening before the first turn, the HUD hidden, then starts turn 1", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			MakeFoeABoss();
			Director->BossCinematicPreviewSeconds = 1.0f;
			UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>();
			Recorder->Listen(Director);
			Orchestrator->StartCombat({Hero}, {Foe});
			TestEqual(TEXT("the opening plays"), Director->GetBossCinematicKind(), EBossCinematicKind::Opening);
			TestNull(TEXT("no turn yet"), Director->GetViewedActor());
			TestTrue(TEXT("the fight waits"), Orchestrator->IsWaitingForAsyncAction());
			TestTrue(TEXT("HUD hidden"), Recorder->HudHidden.Num() == 1 && Recorder->HudHidden[0]);

			Director->FinishBossCinematic();
			TestFalse(TEXT("ended"), Director->IsBossCinematicPlaying());
			TestTrue(TEXT("HUD back"), Recorder->HudHidden.Num() == 2 && !Recorder->HudHidden[1]);
			TestTrue(TEXT("finished: Opening"), Recorder->Finished.Num() == 1 && Recorder->Finished[0] == EBossCinematicKind::Opening);
			TestNotNull(TEXT("turn 1 started after it"), Director->GetViewedActor());
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});

		It("plays a phase cinematic on the phase event, the HUD hidden around it", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			UBossPhaseComponent *Phases = MakeFoeABoss();
			UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>();
			Recorder->Listen(Director);
			Orchestrator->StartCombat({Hero}, {Foe});
			Director->BossCinematicPreviewSeconds = 1.0f;
			Phases->EnterNextPhase();
			TestEqual(TEXT("the phase cinematic plays"), Director->GetBossCinematicKind(), EBossCinematicKind::Phase);
			TestTrue(TEXT("HUD hidden"), Recorder->HudHidden.Num() == 1 && Recorder->HudHidden[0]);
			Director->FinishBossCinematic();
			TestTrue(TEXT("HUD back"), Recorder->HudHidden.Num() == 2 && !Recorder->HudHidden[1]);
			TestTrue(TEXT("finished: Phase"), Recorder->Finished.Num() == 1 && Recorder->Finished[0] == EBossCinematicKind::Phase);
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});

		It("never plays one for a normal enemy", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			Director->BossCinematicPreviewSeconds = 1.0f;
			Orchestrator->StartCombat({Hero}, {Foe});
			TestFalse(TEXT("no opening"), Director->IsBossCinematicPlaying());
			TestFalse(TEXT("no preview either"), Director->PreviewBossCinematic(EBossCinematicKind::Phase, 0));
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});
	});

	Describe("the boss cinematic skip (B-406b)", [this]()
	{
		It("skips an opening: the HUD comes back and turn 1 starts", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			TestFalse(TEXT("nothing to skip outside a fight"), ACombatPlayerController::SkipBossCinematic(TestWorld->GetWorld()));
			MakeFoeABoss();
			Director->BossCinematicPreviewSeconds = 1.0f;
			UBossCinematicRecorder *Recorder = NewObject<UBossCinematicRecorder>();
			Recorder->Listen(Director);
			Orchestrator->StartCombat({Hero}, {Foe});
			TestNull(TEXT("turn 1 waits for the opening"), Director->GetViewedActor());

			TestTrue(TEXT("skipped"), ACombatPlayerController::SkipBossCinematic(TestWorld->GetWorld()));
			TestFalse(TEXT("ended"), Director->IsBossCinematicPlaying());
			TestTrue(TEXT("HUD back"), Recorder->HudHidden.Num() == 2 && !Recorder->HudHidden[1]);
			TestTrue(TEXT("finished: Opening"), Recorder->Finished.Num() == 1 && Recorder->Finished[0] == EBossCinematicKind::Opening);
			TestNotNull(TEXT("turn 1 started"), Director->GetViewedActor());
			TestFalse(TEXT("the fight goes on"), Orchestrator->IsWaitingForAsyncAction());
			TestFalse(TEXT("nothing left to skip"), ACombatPlayerController::SkipBossCinematic(TestWorld->GetWorld()));
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});

		It("skips a phase cinematic: the held action request goes out", [this]()
		{
			UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
			if (!TestTrue(TEXT("setup"), Director && Hero && Foe))
			{
				return;
			}
			Orchestrator->StartCombat({Hero}, {Foe});
			const int32 FirstTurn = Orchestrator->GetCurrentTurnNumber();
			Director->HoldForBossCinematic(EBossCinematicKind::Phase, Foe, FCombatCameraRules::BossCinematicMaxSeconds);
			Orchestrator->OnActionCompleted();
			const int32 HeldTurn = Orchestrator->GetCurrentTurnNumber();
			if (!TestTrue(TEXT("the next turn started"), HeldTurn > FirstTurn))
			{
				return;
			}
			TestTrue(TEXT("its action request is held"), Orchestrator->IsWaitingForAsyncAction());

			TestTrue(TEXT("skipped"), ACombatPlayerController::SkipBossCinematic(TestWorld->GetWorld()));
			TestFalse(TEXT("ended"), Director->IsBossCinematicPlaying());
			TestFalse(TEXT("the held request went out"), Orchestrator->IsWaitingForAsyncAction());
			TestEqual(TEXT("on that same turn"), Orchestrator->GetCurrentTurnNumber(), HeldTurn);
			Orchestrator->ForceEndCombat(ECombatState::Victory);
		});
	});
}

#endif
