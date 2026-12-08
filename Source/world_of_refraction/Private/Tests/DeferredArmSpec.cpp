// S-139

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Animation/AnimMontage.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Skills/Definitions/AbilityData.h"

BEGIN_DEFINE_SPEC(FDeferredArmSpec, "WoR.Combat.DeferredArm", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FDeferredArmSpec)

void FDeferredArmSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
	});

	AfterEach([this]() { TestWorld.Reset(); });

	It("S-139: a wind-up with a ritual clip on a pawn with no combat anim arms and ends the turn at once", [this]()
	{
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		AActor *Caster = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestNotNull(TEXT("executor"), Executor) || !TestNotNull(TEXT("caster"), Caster))
		{
			return;
		}
		UAbilityData *WindUp = NewObject<UAbilityData>(GetTransientPackage());
		WindUp->ActivationDelay = 1;
		WindUp->RitualCastMontage = NewObject<UAnimMontage>(GetTransientPackage());
		FAction Action;
		Action.ActionType = EActionType::Ability;
		Action.SkillData = WindUp;
		Action.Targets.Add(Caster);

		bool bTurnEnded = false;
		bool bArmSucceeded = false;
		FOnActionComplete Done = FOnActionComplete::CreateLambda([&bTurnEnded, &bArmSucceeded](const FActionResult &Result)
		{
			bTurnEnded = true;
			bArmSucceeded = Result.bSuccess;
		});
		TestTrue(TEXT("the wind-up arms"), Executor->TryArmDeferredActivation(Caster, Action, Done));
		TestTrue(TEXT("the arm turn ends (no ritual end to wait for)"), bTurnEnded);
		TestTrue(TEXT("as an arm that worked"), bArmSucceeded);
		TestFalse(TEXT("nothing is held open"), Executor->bArmingRitual);
		TestFalse(TEXT("no action in progress"), Executor->CurrentExecutionContext.IsSet());
	});
}

#endif
