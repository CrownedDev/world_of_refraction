// S-12: a spell that never reaches its animation end must not leave its notify bound (the next cast's AddDynamic ensure froze the editor 4.5 s)

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "HAL/IConsoleManager.h"
#include "WoRTestWorld.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatAnimInstance.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Skills/Definitions/SpellData.h"

namespace
{
	constexpr int32 NOTIFY_SPEC_SPELL_DAMAGE = 5;
	constexpr int32 NOTIFY_SPEC_START_EP = 40;
	constexpr int32 NOTIFY_SPEC_SETTLE_FRAMES = 600;

	void SetNotifySpecInstantImpacts(int32 Value)
	{
		if (IConsoleVariable *CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("wor.Combat.InstantImpacts")))
		{
			CVar->Set(Value, ECVF_SetByCode);
		}
	}
}

BEGIN_DEFINE_SPEC(FSpellNotifyBindSpec, "WoR.Combat.SpellNotifyBind", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FSpellNotifyBindSpec)

void FSpellNotifyBindSpec::Define()
{
	AfterEach([this]()
	{
		SetNotifySpecInstantImpacts(0);
		TestWorld.Reset();
	});

	It("binds a montage-less spell's notify once per cast and releases it on reset (S-12)", [this]()
	{
		SetNotifySpecInstantImpacts(1);
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestTrue(TEXT("world"), TestWorld->Create()))
		{
			return;
		}
		UWorld *World = TestWorld->GetWorld();
		ACombatOrchestrator *Orchestrator = World->SpawnActor<ACombatOrchestrator>();
		ACharacter *Hero = World->SpawnActor<ACharacter>();
		AActor *Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		if (!TestTrue(TEXT("orchestrator, hero, foe and executor"), Orchestrator && Hero && Hero->GetMesh() && Foe && Executor))
		{
			return;
		}
		UCharacterDataComponent *HeroStats = NewObject<UCharacterDataComponent>(Hero);
		HeroStats->CharacterData = FWoRTestWorld::NewCharacterData();
		HeroStats->CharacterData->CharacterClass = ECharacterClass::Generic;  // no Caster element gate
		Hero->AddInstanceComponent(HeroStats);
		HeroStats->RegisterComponent();
		UCombatAnimInstance *Anim = NewObject<UCombatAnimInstance>(Hero->GetMesh());
		Hero->GetMesh()->AnimScriptInstance = Anim;

		USpellData *Bolt = NewObject<USpellData>(GetTransientPackage());
		Bolt->Name = TEXT("Montage-less Bolt");
		Bolt->BaseDamage = NOTIFY_SPEC_SPELL_DAMAGE;
		Bolt->ExecutionType = EAbilityExecutionType::Ranged;
		Bolt->TargetType = ETargetType::Enemy;

		Orchestrator->StartCombat({Hero}, {Foe});
		FAction Cast;
		Cast.ActionType = EActionType::Spell;
		Cast.SpellData = Bolt;
		Cast.Targets.Add(Foe);
		for (int32 Round = 0; Round < 2; ++Round)
		{
			HeroStats->CurrentEP = NOTIFY_SPEC_START_EP;
			bool bDone = false;
			FString Error;
			Executor->ExecuteActionAsync(Hero, Cast, FOnActionComplete::CreateLambda([&bDone, &Error](const FActionResult &Result)
			{
				bDone = true;
				Error = Result.ErrorMessage;
			}));
			for (int32 Frame = 0; Frame < NOTIFY_SPEC_SETTLE_FRAMES && !bDone; ++Frame)
			{
				TestWorld->Tick();
			}
			TestTrue(FString::Printf(TEXT("cast %d finished (error: %s)"), Round + 1, *Error), bDone && Error.IsEmpty());
			TestEqual(FString::Printf(TEXT("cast %d: the notify is bound once"), Round + 1), Anim->OnActionNotify.GetAllObjects().Num(), 1);
		}
		Executor->ResetForCombat();
		TestEqual(TEXT("reset releases it"), Anim->OnActionNotify.GetAllObjects().Num(), 0);
		Orchestrator->ForceEndCombat();
	});
}

#endif
