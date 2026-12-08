// S-74: an enemy's size, at most 1.5x our characters (Crown)

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Encounter/EncounterComponent.h"
#include "Components/SphereComponent.h"
#include "Combat/Actions/ApproachWarp.h"
#include "Combat/Grid/CombatGridSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Trial/BattleGameMode.h"

BEGIN_DEFINE_SPEC(FEnemySizeSpec, "WoR.Combat.EnemySize", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FEnemySizeSpec)

void FEnemySizeSpec::Define()
{
	It("clamps an enemy's size to 1.0 to 1.5; a new character data is our size", [this]()
	{
		UCharacterData *Data = NewObject<UCharacterData>(GetTransientPackage());
		TestEqual(TEXT("our size by default"), Data->GetEnemyScale(), EnemySizeRules::MIN_SCALE);
		Data->EnemyScale = 1.25f;
		TestEqual(TEXT("inside the range as authored"), Data->GetEnemyScale(), 1.25f);
		Data->EnemyScale = 3.0f;
		TestEqual(TEXT("never past 1.5"), Data->GetEnemyScale(), EnemySizeRules::MAX_SCALE);
		Data->EnemyScale = 0.5f;
		TestEqual(TEXT("never smaller than ours"), Data->GetEnemyScale(), EnemySizeRules::MIN_SCALE);
	});

	It("sizes a spawned enemy with its feet on the floor, and a sized target is struck from farther out", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("world"), TestWorld.Create())) return;
		ACharacter *Enemy = TestWorld.GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(FVector(0.0f, 0.0f, 100.0f)));
		if (!TestNotNull(TEXT("enemy"), Enemy) || !TestNotNull(TEXT("capsule"), Enemy->GetCapsuleComponent())) return;
		const UCapsuleComponent *Capsule = Enemy->GetCapsuleComponent();
		const float FeetBefore = static_cast<float>(Enemy->GetActorLocation().Z) - Capsule->GetScaledCapsuleHalfHeight();
		TestEqual(TEXT("our size: no extra reach"), ApproachWarp::GetSizeReach(Enemy), 0.0f);

		ABattleGameMode::ApplyEnemyScale(*Enemy, 2.0f);
		TestEqual(TEXT("clamped to 1.5 at spawn"), static_cast<float>(Enemy->GetActorScale3D().X), EnemySizeRules::MAX_SCALE);
		const float FeetAfter = static_cast<float>(Enemy->GetActorLocation().Z) - Capsule->GetScaledCapsuleHalfHeight();
		TestTrue(TEXT("its feet stay on the floor"), FMath::IsNearlyEqual(FeetAfter, FeetBefore, 0.01f));
		TestTrue(TEXT("struck from half a radius farther out"),
				 FMath::IsNearlyEqual(ApproachWarp::GetSizeReach(Enemy), Capsule->GetUnscaledCapsuleRadius() * (EnemySizeRules::MAX_SCALE - 1.0f), 0.01f));
		TestEqual(TEXT("no actor: no reach"), ApproachWarp::GetSizeReach(nullptr), 0.0f);
	});

	It("keeps a sized enemy's feet on the floor when the fight grid places it on its cell, as it does one of our size", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("world"), TestWorld.Create())) return;
		UCombatGridSubsystem *Grid = TestWorld.GetSubsystem<UCombatGridSubsystem>();
		UWorld *World = TestWorld.GetWorld();
		ACharacter *Ours = World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(FVector(0.0f, 0.0f, 300.0f)));
		ACharacter *Big = World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(FVector(0.0f, 0.0f, 300.0f)));
		if (!TestNotNull(TEXT("grid"), Grid) || !TestNotNull(TEXT("ours"), Ours) || !TestNotNull(TEXT("big"), Big)) return;
		ABattleGameMode::ApplyEnemyScale(*Big, EnemySizeRules::MAX_SCALE);

		const FVector ArenaCenter = FVector::ZeroVector;
		TestTrue(TEXT("ours has a cell"), Grid->AssignPosition(Ours, FCombatGridPosition(1, ECombatRow::Front, 0)));
		TestTrue(TEXT("the big one has a cell"), Grid->AssignPosition(Big, FCombatGridPosition(1, ECombatRow::Front, 2)));
		TestTrue(TEXT("ours placed"), Grid->PlaceActorAtGridPosition(Ours, ArenaCenter));
		TestTrue(TEXT("the big one placed"), Grid->PlaceActorAtGridPosition(Big, ArenaCenter));

		auto Feet = [](const ACharacter *Who) { return static_cast<float>(Who->GetActorLocation().Z) - Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); };
		TestTrue(TEXT("same floor as ours"), FMath::IsNearlyEqual(Feet(Big), Feet(Ours), 0.01f));
		TestEqual(TEXT("ours is not lifted"), ApproachWarp::GetSizeLift(Ours), 0.0f);
	});

	It("S-144: a map pawn is as big as it is on the battle stage, feet on the floor; its encounter reach stays the same", [this]()
	{
		FWoRTestWorld TestWorld;
		if (!TestTrue(TEXT("world"), TestWorld.Create())) return;
		ACharacter *MiniBoss = TestWorld.GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(), FTransform(FVector(0.0f, 0.0f, 100.0f)));
		if (!TestNotNull(TEXT("map pawn"), MiniBoss)) return;
		const UCapsuleComponent *Capsule = MiniBoss->GetCapsuleComponent();
		const float FeetBefore = static_cast<float>(MiniBoss->GetActorLocation().Z) - Capsule->GetScaledCapsuleHalfHeight();
		UCharacterData *Data = NewObject<UCharacterData>(GetTransientPackage());
		Data->EnemyScale = 1.25f;
		FWoRTestWorld::AddComponent<UCharacterDataComponent>(MiniBoss)->CharacterData = Data;
		const UEncounterComponent *Encounter = FWoRTestWorld::AddComponent<UEncounterComponent>(MiniBoss);  // its BeginPlay runs on the map

		TestEqual(TEXT("its battle size on the map"), static_cast<float>(MiniBoss->GetActorScale3D().X), Data->GetEnemyScale());
		const float FeetAfter = static_cast<float>(MiniBoss->GetActorLocation().Z) - Capsule->GetScaledCapsuleHalfHeight();
		TestTrue(TEXT("its feet stay on the floor"), FMath::IsNearlyEqual(FeetAfter, FeetBefore, 0.01f));
		const USphereComponent *Reach = MiniBoss->FindComponentByClass<USphereComponent>();
		if (!TestNotNull(TEXT("encounter reach"), Reach)) return;
		TestTrue(TEXT("its reach is not sized with it"), FMath::IsNearlyEqual(Reach->GetScaledSphereRadius(), Encounter->TriggerRadius, 0.01f));
	});
}

#endif
