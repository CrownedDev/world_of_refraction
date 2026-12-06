// S-74: an enemy's size, at most 1.5x our characters (Crown)

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Combat/Actions/ApproachWarp.h"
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
}

#endif
