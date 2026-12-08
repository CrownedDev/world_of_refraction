// S-22

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
#include "Components/SceneComponent.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/CombatConstants.h"
#include "MotionWarpingComponent.h"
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

	/** S-115: a skill with the given chain legs (null = no leg), its chain started as the runner starts it. */
	UAbilityData *BeginChain(UAnimMontage *Ritual, UAnimMontage *Approach, UAnimMontage *Strike, UAnimMontage *Return)
	{
		UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
		Skill->RitualCastMontage = Ritual;
		Skill->ApproachMontage = Approach;
		Skill->SkillMontage = Strike;
		Skill->ReturnMontage = Return;
		StartAttack();
		Executor->bWaitingForAnimationEnd = true;  // as BindActionAnimationEnd sets it with an anim instance
		Executor->BeginMontageChain(Attacker, Skill, 1.0f);
		return Skill;
	}

	/** S-115: one chain leg's montage ends; the next leg starts on the next tick. */
	void EndLeg(UAnimMontage *Montage, bool bInterrupted = false)
	{
		Executor->OnActionAnimationEnded(Montage, bInterrupted);
		TestWorld->Tick(1);
	}

	bool IsPlaying(EMontagePhase Phase, const UAnimMontage *Montage) const
	{
		return Executor->MontagePhase == Phase && Executor->CurrentChainMontage == Montage;
	}

	FVector GetWarpTarget() const
	{
		const UMotionWarpingComponent *Warp = Attacker->FindComponentByClass<UMotionWarpingComponent>();
		const FMotionWarpingTarget *Target = Warp ? Warp->FindWarpTarget(CombatConstants::WARP_TARGET_NAME) : nullptr;
		return Target ? Target->GetLocation() : FVector(TNumericLimits<float>::Max());
	}

	static UAnimMontage *NewMontage()
	{
		return NewObject<UAnimMontage>(GetTransientPackage());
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
		const float DashLeft = Executor->GetHomeDashSecondsLeft(Attacker);
		TestTrue(*FString::Printf(TEXT("S-123: on its way, its move home has time left (%.2f s), so its next turn waits"), DashLeft),
				 DashLeft > 0.0f && DashLeft < UActionExecutor::FALLEN_HOME_DASH_SECONDS);

		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);
		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
		TestEqual(TEXT("S-123: home, no time left"), Executor->GetHomeDashSecondsLeft(Attacker), 0.0f);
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

	It("S-118c: a return leg starts facing the slot's way, and one that ends off its slot says past or short", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		const FVector TowardHome = (FALLEN_SPEC_HOME_SLOT - FALLEN_SPEC_BESIDE_TARGET).GetSafeNormal2D();
		constexpr float PAST_BY = 30.0f;
		constexpr float SHORT_BY = 25.0f;
		for (const float Along : {PAST_BY, -SHORT_BY})
		{
			Attacker->SetActorLocationAndRotation(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_STRIKE_FACING);
			UAnimMontage *Strike = NewMontage();
			UAnimMontage *Return = NewMontage();
			BeginChain(nullptr, nullptr, Strike, Return);
			TestFalse(TEXT("still turned from the slot's way during the strike"),
					  Attacker->GetActorRotation().Equals(FALLEN_SPEC_HOME_FACING, FALLEN_SPEC_TOLERANCE));
			EndLeg(Strike);
			TestTrue(TEXT("the return plays"), IsPlaying(EMontagePhase::Return, Return));
			TestTrue(TEXT("facing the slot's way before it plays (the warp takes its after-window motion off in this facing)"),
					 Attacker->GetActorRotation().Equals(FALLEN_SPEC_HOME_FACING, FALLEN_SPEC_TOLERANCE));
			TestTrue(TEXT("its warp target is the slot"), GetWarpTarget().Equals(FALLEN_SPEC_HOME_SLOT, FALLEN_SPEC_TOLERANCE));

			Attacker->SetActorLocation(FALLEN_SPEC_HOME_SLOT + TowardHome * Along);
			AddExpectedMessage(Along > 0.0f ? TEXT("30 cm past its slot") : TEXT("25 cm short of its slot"), EAutomationExpectedMessageFlags::Contains, 1);
			EndLeg(Return);
			TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);
			TestTrue(TEXT("moved back to its slot"), IsAtHomeSlot());
		}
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

	It("S-115: plays the chain Ritual, Approach, Skill, Return in that order, and the Skill leg holds the strike where the approach left it", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up"), SetUpAttackerBesideTarget())) return;
		Attacker->SetActorLocation(FALLEN_SPEC_HOME_SLOT);
		UAnimMontage *Ritual = NewMontage();
		UAnimMontage *Approach = NewMontage();
		UAnimMontage *Strike = NewMontage();
		UAnimMontage *Return = NewMontage();
		BeginChain(Ritual, Approach, Strike, Return);
		TestTrue(TEXT("the ritual plays first"), IsPlaying(EMontagePhase::Ritual, Ritual));

		EndLeg(Ritual);
		TestTrue(TEXT("then the approach"), IsPlaying(EMontagePhase::Approach, Approach));

		Attacker->SetActorLocation(FALLEN_SPEC_BESIDE_TARGET);  // where the approach's warp brought it
		EndLeg(Approach);
		TestTrue(TEXT("then the skill"), IsPlaying(EMontagePhase::Skill, Strike));
		TestTrue(TEXT("the skill's warp target is where it stands (no second approach)"),
				 GetWarpTarget().Equals(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_TOLERANCE));

		Attacker->SetActorLocation(FALLEN_SPEC_HOME_SLOT);  // where the return's warp brought it
		EndLeg(Strike);
		TestTrue(TEXT("then the return"), IsPlaying(EMontagePhase::Return, Return));

		EndLeg(Return);
		TestTrue(TEXT("the chain is done"), IsPlaying(EMontagePhase::Done, nullptr));
		TestFalse(TEXT("the action's wait ended"), Executor->bWaitingForAnimationEnd);
	});

	It("S-115: with no approach montage the chain is as before: the ritual (if any) goes straight to the skill, whose warp target stays the strike point", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up"), SetUpAttackerBesideTarget())) return;
		Attacker->SetActorLocation(FALLEN_SPEC_HOME_SLOT);
		Executor->GetOrCreateWarpComponent(Attacker)->AddOrUpdateWarpTargetFromLocationAndRotation(
			CombatConstants::WARP_TARGET_NAME, FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_STRIKE_FACING);
		UAnimMontage *Strike = NewMontage();
		BeginChain(nullptr, nullptr, Strike, nullptr);
		TestTrue(TEXT("no ritual: the skill plays first"), IsPlaying(EMontagePhase::Skill, Strike));
		TestTrue(TEXT("the skill still carries the approach to the strike point"),
				 GetWarpTarget().Equals(FALLEN_SPEC_BESIDE_TARGET, FALLEN_SPEC_TOLERANCE));
		EndLeg(Strike);
		TestTrue(TEXT("no return: the chain is done"), IsPlaying(EMontagePhase::Done, nullptr));

		UAnimMontage *Ritual = NewMontage();
		BeginChain(Ritual, nullptr, Strike, nullptr);
		EndLeg(Ritual);
		TestTrue(TEXT("after a ritual: straight to the skill"), IsPlaying(EMontagePhase::Skill, Strike));
	});

	It("S-115: an attack interrupted during its approach plays no strike and goes home", [this]()
	{
		if (!TestTrue(TEXT("Attacker set up beside its target"), SetUpAttackerBesideTarget())) return;
		AddExpectedMessage(TEXT("check the skill's ReturnMontage"), EAutomationExpectedMessageFlags::Contains, 1);
		UAnimMontage *Approach = NewMontage();
		UAnimMontage *Strike = NewMontage();
		BeginChain(nullptr, Approach, Strike, NewMontage());
		TestTrue(TEXT("the approach plays"), IsPlaying(EMontagePhase::Approach, Approach));

		EndLeg(Approach, true);
		TestTrue(TEXT("the chain closed without the strike"), IsPlaying(EMontagePhase::Done, nullptr));

		TestWorld->Tick(FALLEN_SPEC_FRAMES_PAST_MOVE);
		TestTrue(TEXT("at its home slot"), IsAtHomeSlot());
		TestFalse(TEXT("the move ended"), Executor->FallenDashActor.IsValid());
	});
}

#endif
