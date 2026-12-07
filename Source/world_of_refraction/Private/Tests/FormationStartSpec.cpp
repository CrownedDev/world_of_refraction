// D-042, Q-149

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/SceneComponent.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Camera/CameraFramingChecks.h"
#include "Combat/Camera/CombatCameraTypes.h"
#include "Combat/Grid/CombatGridConstants.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"

namespace
{
	constexpr int32 FORMATION_LEFT_COLUMN = 0;
	constexpr int32 FORMATION_CENTRE_COLUMN = 1;
	constexpr int32 FORMATION_RIGHT_COLUMN = 2;
	constexpr int32 FORMATION_MEMBER_SLOT = 1;
	constexpr int32 LOCAL_TEAM = 0;
}

BEGIN_DEFINE_SPEC(FFormationStartSpec, "WoR.Grid.FormationStart",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UCombatGridSubsystem *Grid = nullptr;

	bool HasCell(AActor *Actor, ECombatRow Row, int32 Column)
	{
		FCombatGridPosition Position;
		return Grid && Grid->GetActorPosition(Actor, Position) && Position.Row == Row && Position.Column == Column;
	}
END_DEFINE_SPEC(FFormationStartSpec)

void FFormationStartSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Grid = TestWorld->GetSubsystem<UCombatGridSubsystem>();
		TestNotNull(TEXT("Grid"), Grid);
	});

	AfterEach([this]()
	{
		Grid = nullptr;
		TestWorld.Reset();
	});

	It("starts a member in its chosen cell and auto-places one without a choice", [this]()
	{
		AActor *Chosen = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *Unset = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!Grid || !TestTrue(TEXT("Spawned"), Chosen && Unset)) return;
		Grid->AssignTeamWithPreferences({Chosen, Unset}, LOCAL_TEAM,
										{FGridStartPreference::Cell(ECombatRow::Back, FORMATION_LEFT_COLUMN), FGridStartPreference()});
		TestTrue(TEXT("Chosen member is Back/Left"), HasCell(Chosen, ECombatRow::Back, FORMATION_LEFT_COLUMN));
		TestTrue(TEXT("Unset member is Middle/Centre"), HasCell(Unset, ECombatRow::Middle, FORMATION_CENTRE_COLUMN));
		TestEqual(TEXT("Back row damage bonus applies"), Grid->GetDamageModifier(Chosen), CombatGridConstants::BACK_ROW_DAMAGE_MODIFIER);
	});

	It("auto-places the second of two members on one cell", [this]()
	{
		AActor *First = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *Second = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!Grid || !TestTrue(TEXT("Spawned"), First && Second)) return;
		const FGridStartPreference SameCell = FGridStartPreference::Cell(ECombatRow::Front, FORMATION_RIGHT_COLUMN);
		Grid->AssignTeamWithPreferences({First, Second}, LOCAL_TEAM, {SameCell, SameCell});
		TestTrue(TEXT("First keeps the cell"), HasCell(First, ECombatRow::Front, FORMATION_RIGHT_COLUMN));
		TestTrue(TEXT("Second is auto-placed in its row"), HasCell(Second, ECombatRow::Front, FORMATION_CENTRE_COLUMN));
	});

	It("S-114: puts a back-row actor in a column with nobody in front, and stacks it centre only when none is free", [this]()
	{
		constexpr int32 ENEMY_TEAM = 1;
		const auto Spawn = [this](int32 Count)
		{
			TArray<AActor *> Actors;
			for (int32 i = 0; i < Count; ++i)
			{
				Actors.Add(TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData()));
			}
			return Actors;
		};
		const FGridStartPreference Front = FGridStartPreference::RowOnly(ECombatRow::Front);
		const FGridStartPreference Back = FGridStartPreference::RowOnly(ECombatRow::Back);

		// the back-row actor listed first: the front row still goes first
		const TArray<AActor *> Two = Spawn(3);
		if (!Grid || !TestFalse(TEXT("Spawned"), Two.Contains(nullptr))) return;
		Grid->AssignTeamWithPreferences(Two, ENEMY_TEAM, {Back, Front, Front});
		TestTrue(TEXT("2 front: centre"), HasCell(Two[1], ECombatRow::Front, FORMATION_CENTRE_COLUMN));
		TestTrue(TEXT("2 front: left"), HasCell(Two[2], ECombatRow::Front, FORMATION_LEFT_COLUMN));
		TestTrue(TEXT("the back takes the free column, not behind the centre"), HasCell(Two[0], ECombatRow::Back, FORMATION_RIGHT_COLUMN));
		TestEqual(TEXT("its back-row damage modifier stays"), Grid->GetDamageModifier(Two[0]), CombatGridConstants::BACK_ROW_DAMAGE_MODIFIER);

		// a team is at most 3 (MAX_TEAM_SIZE), so a full front row is set directly to reach the fallback
		const TArray<AActor *> Three = Spawn(4);
		if (!TestFalse(TEXT("Spawned"), Three.Contains(nullptr))) return;
		for (int32 Column = 0; Column < CombatGridConstants::GRID_COLUMNS; ++Column)
		{
			Grid->AssignPosition(Three[Column], FCombatGridPosition(LOCAL_TEAM, ECombatRow::Front, Column));
		}
		Grid->AssignTeamWithPreferences({Three[3]}, LOCAL_TEAM, {Back});
		TestTrue(TEXT("3 front + 1 back: no free column, it stacks centre"), HasCell(Three[3], ECombatRow::Back, FORMATION_CENTRE_COLUMN));
	});

	It("starts a fight with the party's chosen cells and enemies in their placeholder rows", [this]()
	{
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		ACombatOrchestrator *Orchestrator = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Orchestrator"), Orchestrator) || !Grid) return;

		UCharacterData *LeaderData = FWoRTestWorld::NewCharacterData();
		UCharacterData *MemberData = FWoRTestWorld::NewCharacterData();
		for (UCharacterData *Data : {LeaderData, MemberData})
		{
			FPartyMember Member;
			Member.PawnClass = ACombatCharacter::StaticClass();
			Member.CharacterData = Data;
			Party->Members.Add(Member);
		}
		PartySession->SetMemberFormation(FORMATION_MEMBER_SLOT, ECombatRow::Back, FORMATION_LEFT_COLUMN);

		UCharacterData *FighterData = FWoRTestWorld::NewCharacterData();
		FighterData->CharacterClass = ECharacterClass::Generic;
		AActor *Leader = TestWorld->SpawnCombatant(LeaderData);
		AActor *Member = TestWorld->SpawnCombatant(MemberData);
		AActor *RefractorFoe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *FighterFoe = TestWorld->SpawnCombatant(FighterData);
		if (!TestTrue(TEXT("Spawned"), Leader && Member && RefractorFoe && FighterFoe)) return;

		Orchestrator->StartCombat({Leader, Member}, {RefractorFoe, FighterFoe});
		// D-134
		TestTrue(TEXT("Member starts in its chosen row"), Grid->GetActorRow(Member) == ECombatRow::Back);
		TestTrue(TEXT("Unplaced leader starts Middle"), Grid->GetActorRow(Leader) == ECombatRow::Middle);
		TestTrue(TEXT("Refractor enemy starts in the Back row"), Grid->GetActorRow(RefractorFoe) == ECombatRow::Back);
		TestTrue(TEXT("Other enemy starts in the Front row"), Grid->GetActorRow(FighterFoe) == ECombatRow::Front);
		Orchestrator->ForceEndCombat();
	});

	It("S-117: the enemy cells turn toward the party's left around the arena centre, facing the party; the party's cells stay", [this]()
	{
		if (!Grid) return;
		constexpr int32 ENEMY_TEAM = 1;
		constexpr float TOLERANCE = 0.5f;
		constexpr float BODY_HEIGHT = 176.0f;
		constexpr float BODY_HALF_HEIGHT = BODY_HEIGHT * 0.5f;
		constexpr float CAMERA_LINE_CLEARANCE_DEGREES = 10.0f;  // measured 12.1 at 15 degrees; no enemy stands straight behind the hero in the shot (Crown, S-117)
		const FVector Centre(1000.0f, 500.0f, 0.0f);
		const auto Cell = [this, &Centre](int32 Team, ECombatRow Row, int32 Column) { return Grid->CalculateWorldPosition(FCombatGridPosition(Team, Row, Column), Centre); };
		const float HalfSeparation = CombatGridConstants::TEAM_SEPARATION * 0.5f;

		TestTrue(TEXT("the party's front centre is where it was"),
				 Cell(LOCAL_TEAM, ECombatRow::Front, FORMATION_CENTRE_COLUMN).Equals(Centre - FVector(HalfSeparation, 0.0f, 0.0f), TOLERANCE));
		const FVector EnemyFront = Cell(ENEMY_TEAM, ECombatRow::Front, FORMATION_CENTRE_COLUMN) - Centre;
		TestEqual(TEXT("the enemy front centre is as far from the centre as before"), static_cast<float>(EnemyFront.Size2D()), HalfSeparation, TOLERANCE);
		TestEqual(TEXT("turned toward the party's left (-Y) by the constant"), static_cast<float>(EnemyFront.Rotation().Yaw),
				  -CombatGridConstants::ENEMY_GRID_YAW_DEGREES, TOLERANCE);
		TestEqual(TEXT("its cells keep their spacing"),
				  static_cast<float>(FVector::Dist(Cell(ENEMY_TEAM, ECombatRow::Front, FORMATION_LEFT_COLUMN), Cell(ENEMY_TEAM, ECombatRow::Front, FORMATION_RIGHT_COLUMN))),
				  2.0f * CombatGridConstants::CELL_SPACING, TOLERANCE);

		AActor *Enemy = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestNotNull(TEXT("Spawned"), Enemy)) return;
		USceneComponent *Root = NewObject<USceneComponent>(Enemy);  // a spawned combatant has none to turn
		Enemy->SetRootComponent(Root);
		Root->RegisterComponent();
		Grid->AssignPosition(Enemy, FCombatGridPosition(ENEMY_TEAM, ECombatRow::Back, FORMATION_LEFT_COLUMN));
		Grid->PlaceActorAtGridPosition(Enemy, Centre);
		const FVector TowardParty = -FRotator(0.0f, -CombatGridConstants::ENEMY_GRID_YAW_DEGREES, 0.0f).Vector();
		TestEqual(TEXT("an enemy faces the party, back along the turned line"),
				  static_cast<float>(FVector::DotProduct(Enemy->GetActorForwardVector(), TowardParty)), 1.0f, 0.001f);

		// The turn view the editor sees (over the shoulder, S-113's lens): the hero whole on the left third, the enemies centre-frame (E33)
		FCombatCameraFrame Frame;
		Frame.Focus = Cell(LOCAL_TEAM, ECombatRow::Front, FORMATION_CENTRE_COLUMN) + FVector::UpVector * BODY_HALF_HEIGHT;
		Frame.FocusHalfHeight = BODY_HALF_HEIGHT;
		Frame.PartyMates = {Cell(LOCAL_TEAM, ECombatRow::Middle, FORMATION_LEFT_COLUMN), Cell(LOCAL_TEAM, ECombatRow::Middle, FORMATION_RIGHT_COLUMN)};
		FVector Sum = FVector::ZeroVector;
		for (int32 Column = FORMATION_LEFT_COLUMN; Column <= FORMATION_RIGHT_COLUMN; ++Column)
		{
			Frame.Enemies.Add(Cell(ENEMY_TEAM, ECombatRow::Front, Column));
			Sum += Frame.Enemies.Last();
		}
		Frame.EnemyCentre = Sum / Frame.Enemies.Num();
		Frame.TowardEnemies = (Frame.EnemyCentre - Frame.Focus).GetSafeNormal2D();
		Frame.ArenaCentre = (Frame.Focus + Frame.EnemyCentre) * 0.5f;
		const FTransform View = FCombatCameraRules::ComputeTurnView(ETurnViewStyle::OverTheShoulder, Frame, 0);
		const float Fov = FCombatCameraRules::ComputeTurnFieldOfView(Frame, View, true);
		FVector2D Feet, Head, Hero, Enemies;
		CameraFraming::ProjectToScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Frame.Focus - FVector::UpVector * BODY_HALF_HEIGHT, Feet);
		CameraFraming::ProjectToScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Frame.Focus + FVector::UpVector * BODY_HALF_HEIGHT, Head);
		CameraFraming::ProjectToScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Frame.Focus, Hero);
		CameraFraming::ProjectToScreen(View, Fov, CameraFraming::DEFAULT_ASPECT, Frame.EnemyCentre, Enemies);
		const FVector TowardHero = (Frame.Focus - View.GetLocation()).GetSafeNormal2D();
		float ClosestEnemyDegrees = 180.0f;
		for (const FVector &EnemyCell : Frame.Enemies)
		{
			const float Cosine = FMath::Clamp(FVector::DotProduct(TowardHero, (EnemyCell - View.GetLocation()).GetSafeNormal2D()), -1.0f, 1.0f);
			ClosestEnemyDegrees = FMath::Min(ClosestEnemyDegrees, FMath::RadiansToDegrees(FMath::Acos(Cosine)));
		}
		const FString Measured = FString::Printf(TEXT("at %.0f degrees: FOV %.0f, hero feet %s, head %s, hero x %.2f, enemy centre %s, closest enemy %.1f degrees off the hero's camera line"),
												CombatGridConstants::ENEMY_GRID_YAW_DEGREES, Fov, *CameraFraming::GetThirdsCell(Feet), *CameraFraming::GetThirdsCell(Head), Hero.X,
												*CameraFraming::GetThirdsCell(Enemies), ClosestEnemyDegrees);
		const auto OnScreen = [](const FVector2D &Point) { return FMath::Abs(Point.X) <= 1.0 && FMath::Abs(Point.Y) <= 1.0; };
		TestTrue(*(TEXT("the hero's head and feet are on screen, ") + Measured), OnScreen(Feet) && OnScreen(Head));
		TestTrue(*(TEXT("the hero stands in the left-third band, ") + Measured),
				 Hero.X >= -FCombatCameraRules::TurnHeroBandOuter && Hero.X <= -FCombatCameraRules::TurnHeroBandInner);
		TestTrue(*(TEXT("the enemies are centre-frame, ") + Measured), FMath::Abs(Enemies.X) <= CameraFraming::THIRD_LINE);
		TestTrue(*(TEXT("no enemy stands on the hero's camera line, ") + Measured), ClosestEnemyDegrees >= CAMERA_LINE_CLEARANCE_DEGREES);
	});
}

#endif
