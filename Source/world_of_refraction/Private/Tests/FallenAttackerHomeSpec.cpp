// S-22

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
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
	/** The test world ticks 0.01 s a frame: 40 frames outlast the 0.3 s move back. */
	constexpr int32 FALLEN_SPEC_FRAMES_PAST_MOVE = 40;
	constexpr int32 FALLEN_SPEC_FRAMES_HALFWAY = 15;
	constexpr float FALLEN_SPEC_INSIDE_SHARE = 0.5f;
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
		Executor->GridPositionOwner = Attacker;
		Attacker->SetActorLocationAndRotation(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_STRIKE_FACING);
		return true;
	}

	void Fall()
	{
		Attacker->FindComponentByClass<UCharacterDataComponent>()->bIsAlive = false;
	}

	void StartAttack()
	{
		Executor->CurrentExecutionContext.Emplace();
		Executor->CurrentExecutionContext->Executor = Attacker;
	}

	bool IsAtHomeSlot() const
	{
		return Attacker->GetActorLocation().Equals(FALLEN_SPEC_HOME_SLOT, FALLEN_SPEC_TOLERANCE);
	}

	bool IsBesideTarget() const
	{
		return Attacker->GetActorLocation().Equals(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_TOLERANCE);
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

	It("moves an attacker that fell mid-attack back to its own slot (S-40: a quick move, not a jump), facing as before", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		Fall();

		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));
		TestTrue(TEXT("not jumped home at once"), IsBesideTarget());

		TestWorld->Tick(FALLEN_SPEC_FRAMES_HALFWAY);
		TestFalse(TEXT("on its way: off the target"), IsBesideTarget());
		TestFalse(TEXT("on its way: not home yet"), IsAtHomeSlot());

		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);
		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
		TestTrue(TEXT("facing its home facing"),
				 Attacker->GetActorRotation().Equals(FALLEN_SPEC_HOME_FACING, FALLEN_SPEC_TOLERANCE));
	});

	It("S-40: moves an attacker that fell mid-attack back to its slot when its action is cancelled", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		StartAttack();
		Fall();

		Executor->CancelAsyncAction();
		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);

		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
	});

	It("S-40: moves an attacker that fell mid-attack back to its slot when its attack is aborted with no return animation", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		StartAttack();
		Fall();

		Executor->InterruptAsyncAction(Attacker, nullptr);
		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);

		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
	});

	It("S-40: leaves a standing attacker where it is when its action is cancelled", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		StartAttack();

		Executor->CancelAsyncAction();
		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);

		TestTrue(TEXT("still beside its target"), IsBesideTarget());
	});

	It("S-40: a fight reset mid-move lands the fallen attacker at its slot at once (nothing moves on into the next fight)", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		Fall();
		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));
		TestWorld->Tick(FALLEN_SPEC_FRAMES_HALFWAY);

		Executor->ResetForCombat();

		TestTrue(TEXT("at its home slot at once"), IsAtHomeSlot());
		TestFalse(TEXT("no move back left running"), Executor->FallenDashActor.IsValid());
	});

	It("S-40: a revive mid-move lands the attacker at its slot and ends the move", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		Fall();
		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));
		TestWorld->Tick(FALLEN_SPEC_FRAMES_HALFWAY);

		Attacker->FindComponentByClass<UCharacterDataComponent>()->bIsAlive = true;
		TestWorld->Tick(1);

		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
		TestFalse(TEXT("the move ended"), Executor->FallenDashActor.IsValid());
	});

	It("S-40: never moves a fallen character to a slot recorded for someone else", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		Executor->GridPositionOwner = nullptr;
		StartAttack();
		Fall();

		Executor->CancelAsyncAction();
		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);

		TestTrue(TEXT("still where it fell"), IsBesideTarget());
	});

	It("S-107: brings a standing attacker whose chain ended away from its slot home (no return animation), with a warning", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		AddExpectedMessage(TEXT("check the skill's ReturnMontage"), EAutomationExpectedMessageFlags::Contains, 1);

		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));
		TestTrue(TEXT("not jumped home at once"), IsBesideTarget());

		TestWorld->Tick(FALLEN_SPEC_FRAMES_HALFWAY);
		TestFalse(TEXT("on its way: off the target"), IsBesideTarget());
		TestFalse(TEXT("on its way: not home yet"), IsAtHomeSlot());

		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);
		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
		TestFalse(TEXT("the move ended"), Executor->FallenDashActor.IsValid());
	});

	It("S-107: leaves a standing attacker that ended within the tolerance of its slot where it is", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		const FVector NearlyHome = FALLEN_SPEC_HOME_SLOT + FVector(UActionExecutor::STANDING_HOME_TOLERANCE * FALLEN_SPEC_INSIDE_SHARE, 0.0f, 0.0f);
		Attacker->SetActorLocation(NearlyHome);

		Executor->PlayReturnStep(Attacker, NewObject<UAbilityData>(GetTransientPackage()));
		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);

		TestTrue(TEXT("not moved"), Attacker->GetActorLocation().Equals(NearlyHome, FALLEN_SPEC_TOLERANCE));
		TestFalse(TEXT("no move started"), Executor->FallenDashActor.IsValid());
	});

	It("S-109b: an item's use animation is the chain's last leg: its end finishes the action, another montage's end does not", [this]()
	{
		if (!TestTrue(TEXT("User set up at its slot"), SetUpAttackerBesideTarget())) return;
		Attacker->SetActorLocation(FALLEN_SPEC_HOME_SLOT);
		StartAttack();
		UAnimMontage *Drink = NewObject<UAnimMontage>(GetTransientPackage());
		UAnimMontage *Leftover = NewObject<UAnimMontage>(GetTransientPackage());
		Executor->bWaitingForAnimationEnd = true;  // as BindActionAnimationEnd sets it with an anim instance
		Executor->PlayItemMontage(Attacker, Drink);
		TestTrue(TEXT("the item's montage is the chain leg"), Executor->CurrentChainMontage == Drink);

		Executor->OnActionAnimationEnded(Leftover, true);
		TestTrue(TEXT("a leftover montage's end is still ignored"), Executor->bWaitingForAnimationEnd);

		Executor->OnActionAnimationEnded(Drink, false);
		TestFalse(TEXT("the item's end finishes the action (no 5 s failsafe)"), Executor->bWaitingForAnimationEnd);
		TestTrue(TEXT("the chain is done"), Executor->MontagePhase == EMontagePhase::Done && Executor->CurrentChainMontage == nullptr);
	});
}

#endif
