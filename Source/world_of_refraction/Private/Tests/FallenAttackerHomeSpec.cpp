// S-22

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/SceneComponent.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Skills/Definitions/AbilityData.h"

namespace
{
	const FVector FALLEN_SPEC_HOME_SLOT(0.0f, 800.0f, 0.0f);
	const FRotator FALLEN_SPEC_HOME_FACING(0.0f, -90.0f, 0.0f);
	const FVector FALLEN_SPEC_BESIDE_TARGET(0.0f, 150.0f, 0.0f);
	const FRotator FALLEN_SPEC_STRIKE_FACING(0.0f, 30.0f, 0.0f);
	constexpr float FALLEN_SPEC_TOLERANCE = 1.0f;
}

BEGIN_DEFINE_SPEC(FFallenAttackerHomeSpec, "WoR.Combat.FallenAttackerHome",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UActionExecutor *Executor = nullptr;
	AActor *Attacker = nullptr;

	/** An attacker that left its home slot and now stands beside its target, mid-attack. */
	bool SetUpAttackerBesideTarget()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestWorld->Create())
		{
			return false;
		}
		Executor = TestWorld->GetSubsystem<UActionExecutor>();
		Attacker = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!Executor || !Attacker)
		{
			return false;
		}
		USceneComponent *Root = NewObject<USceneComponent>(Attacker);
		Attacker->SetRootComponent(Root);
		Root->RegisterComponent();
		Executor->GridPosition = FALLEN_SPEC_HOME_SLOT;
		Executor->GridRotation = FALLEN_SPEC_HOME_FACING;
		Executor->bHasGridPosition = true;
		Attacker->SetActorLocationAndRotation(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_STRIKE_FACING);
		return true;
	}
END_DEFINE_SPEC(FFallenAttackerHomeSpec)

void FFallenAttackerHomeSpec::Define()
{
	AfterEach([this]()
	{
		TestWorld.Reset();
		Executor = nullptr;
		Attacker = nullptr;
	});

	It("places an attacker that fell mid-attack back at its own slot, facing as before", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		Attacker->FindComponentByClass<UCharacterDataComponent>()->bIsAlive = false;

		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));

		TestTrue(TEXT("at its home slot"), Attacker->GetActorLocation().Equals(FALLEN_SPEC_HOME_SLOT, FALLEN_SPEC_TOLERANCE));
		TestTrue(TEXT("facing its home facing"),
				 Attacker->GetActorRotation().Equals(FALLEN_SPEC_HOME_FACING, FALLEN_SPEC_TOLERANCE));
	});

	It("leaves a standing attacker with no return animation where it is", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;

		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));

		TestTrue(TEXT("still beside its target"),
				 Attacker->GetActorLocation().Equals(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_TOLERANCE));
	});
}

#endif
