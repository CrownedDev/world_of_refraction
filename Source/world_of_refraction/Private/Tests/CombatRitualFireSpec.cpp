
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "ActionExecutedRecorder.h"
#include "Combat/CombatOrchestrator.h"
#include "Combat/TurnManager.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Skills/Definitions/AbilityData.h"
#include "Character/CharacterDataComponent.h"
#include "Skills/Effects/ActiveSkillEffect.h"
#include "Skills/Effects/SkillEffectManager.h"
#include "Combat/Camera/CombatCameraDirector.h"
#include "Combat/Camera/CombatCameraTypes.h"

namespace
{
	constexpr int32 RITUAL_DELAY_TURNS = 1;
	constexpr int32 RITUAL_MAX_TURNS_TO_PLAY = 6;
	constexpr int32 RITUAL_SETTLE_FRAMES = 1100;
	constexpr int32 RITUAL_BURN_ID = 22501;
	constexpr int32 RITUAL_BURN_TURNS = 1;
}

BEGIN_DEFINE_SPEC(FCombatRitualFireSpec, "WoR.Combat.RitualFire",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	UActionExecutor *Executor = nullptr;
	UTurnManager *TurnManager = nullptr;
	UActionExecutedRecorder *Recorder = nullptr;
	AActor *Hero = nullptr;
	AActor *Foe = nullptr;

	bool StartDuelWithRitual(TFunctionRef<FAction()> MakeRitual)
	{
		if (!Orchestrator || !Executor || !TurnManager)
		{
			return false;
		}
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("Combatants spawned"), Hero && Foe))
		{
			return false;
		}
		Orchestrator->StartCombat({Hero}, {Foe});
		Recorder = NewObject<UActionExecutedRecorder>();
		Recorder->AddToRoot();
		Recorder->Listen(Orchestrator);
		Executor->OnActionDeferredArmed.Broadcast(Hero, MakeRitual(), RITUAL_DELAY_TURNS);
		return true;
	}

	void PlayTurns()
	{
		for (int32 Turn = 0; Turn < RITUAL_MAX_TURNS_TO_PLAY && Orchestrator->GetCombatState() == ECombatState::InProgress; ++Turn)
		{
			if (!TestTrue(TEXT("Never left on an Execution turn"), TurnManager->GetCurrentTurnType() != ETurnType::Execution))
			{
				return;
			}
			const int32 TurnBefore = Orchestrator->GetCurrentTurnNumber();
			Orchestrator->OnActionCompleted();
			TestWorld->Tick(RITUAL_SETTLE_FRAMES);
			if (Orchestrator->GetCurrentTurnNumber() > TurnBefore + 1)
			{
				return;
			}
		}
		AddError(TEXT("The ritual's Execution turn never came up"));
	}

	FAction MakeAbilityOn(AActor *Target, UAbilityData *Ability) const
	{
		FAction Action;
		Action.ActionType = EActionType::Ability;
		Action.SkillData = Ability;
		Action.Targets.Add(Target);
		return Action;
	}
END_DEFINE_SPEC(FCombatRitualFireSpec)

void FCombatRitualFireSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Orchestrator = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>() : nullptr;
		Executor = TestWorld->GetSubsystem<UActionExecutor>();
		TurnManager = TestWorld->GetSubsystem<UTurnManager>();
		TestNotNull(TEXT("Orchestrator"), Orchestrator);
		TestNotNull(TEXT("ActionExecutor"), Executor);
		TestNotNull(TEXT("TurnManager"), TurnManager);
	});

	AfterEach([this]()
	{
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		if (Recorder)
		{
			Recorder->RemoveFromRoot();
			Recorder = nullptr;
		}
		Orchestrator = nullptr;
		Executor = nullptr;
		TurnManager = nullptr;
		Hero = Foe = nullptr;
		TestWorld.Reset();
	});

	It("fires an armed ritual on its Execution turn and moves on", [this]()
	{
		const auto MakeDefend = []()
		{
			FAction Defend;
			Defend.ActionType = EActionType::Defend;
			return Defend;
		};
		if (!StartDuelWithRitual(MakeDefend))
		{
			return;
		}

		PlayTurns();

		TestTrue(TEXT("The ritual fired and worked"), Recorder->Saw(Hero, EActionType::Defend, true));
		TestEqual(TEXT("Fired once"), Recorder->Entries.Num(), 1);
		TestTrue(TEXT("Combat still running"), Orchestrator->GetCombatState() == ECombatState::InProgress);
		TestTrue(TEXT("Back on a normal turn"), TurnManager->GetCurrentTurnType() == ETurnType::Normal);
	});

	It("B-624c: starts the fire a tick after its Execution turn starts, not in the frame the caster's last action ended", [this]()
	{
		const auto MakeDefend = []()
		{
			FAction Defend;
			Defend.ActionType = EActionType::Defend;
			return Defend;
		};
		if (!StartDuelWithRitual(MakeDefend))
		{
			return;
		}
		for (int32 Turn = 0; Turn < RITUAL_MAX_TURNS_TO_PLAY; ++Turn)
		{
			const TArray<FPreviewTurnEntry> Next = TurnManager->PreviewTurnOrder(1);
			if (Next.Num() > 0 && Next[0].Type == ETurnType::Execution)
			{
				break;
			}
			Orchestrator->OnActionCompleted();
			TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		}
		TestTrue(TEXT("the caster's own turn comes right before its ritual"), Orchestrator->GetCurrentActor() == Hero);
		Orchestrator->OnActionCompleted();
		TestTrue(TEXT("on the Execution turn"), TurnManager->GetCurrentTurnType() == ETurnType::Execution);
		TestEqual(TEXT("nothing fired in that frame"), Recorder->Entries.Num(), 0);
		Orchestrator->SubmitActionAsync(MakeDefend());
		TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		TestTrue(TEXT("it fired on the next tick"), Recorder->Saw(Hero, EActionType::Defend, true));
		TestEqual(TEXT("only the ritual acted on its turn"), Recorder->Entries.Num(), 1);
		TestTrue(TEXT("and the turn moved on"), TurnManager->GetCurrentTurnType() == ETurnType::Normal);
	});

	It("fires a montage-less ritual ability (the case the old sync router dropped)", [this]()
	{
		UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
		Ability->Name = TEXT("Montage-less Ritual");
		Ability->AddToRoot();
		if (!StartDuelWithRitual([this, Ability]() { return MakeAbilityOn(Foe, Ability); }))
		{
			Ability->RemoveFromRoot();
			return;
		}
		PlayTurns();
		Ability->RemoveFromRoot();

		TestTrue(TEXT("The ritual ability fired"), Recorder->Saw(Hero, EActionType::Ability, true));
		TestTrue(TEXT("Combat still running"), Orchestrator->GetCombatState() == ECombatState::InProgress);
		TestTrue(TEXT("Back on a normal turn"), TurnManager->GetCurrentTurnType() == ETurnType::Normal);
	});

	It("advances past a ritual ability whose target is gone when it fires", [this]()
	{
		AActor *DeadTarget = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		UCharacterDataComponent *DeadData = DeadTarget ? DeadTarget->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestNotNull(TEXT("Dead target data"), DeadData))
		{
			return;
		}
		DeadData->bIsAlive = false;
		UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
		Ability->Name = TEXT("Targetless Ritual");
		Ability->AddToRoot();
		if (!StartDuelWithRitual([this, DeadTarget, Ability]() { return MakeAbilityOn(DeadTarget, Ability); }))
		{
			Ability->RemoveFromRoot();
			return;
		}
		PlayTurns();
		Ability->RemoveFromRoot();

		TestTrue(TEXT("The ritual fired and fizzled"), Recorder->Saw(Hero, EActionType::Ability, false));
		TestTrue(TEXT("Combat still running"), Orchestrator->GetCombatState() == ECombatState::InProgress);
		TestTrue(TEXT("Back on a normal turn"), TurnManager->GetCurrentTurnType() == ETurnType::Normal);
	});

	It("runs the caster's turn-start step on its Execution turn (Q-044d)", [this]()
	{
		const auto MakeDefend = []()
		{
			FAction Defend;
			Defend.ActionType = EActionType::Defend;
			return Defend;
		};
		USkillEffectManager *EffectManager = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!TestNotNull(TEXT("EffectManager"), EffectManager) || !StartDuelWithRitual(MakeDefend))
		{
			return;
		}
		UCharacterDataComponent *HeroData = Hero->FindComponentByClass<UCharacterDataComponent>();
		if (!TestNotNull(TEXT("Hero data"), HeroData))
		{
			return;
		}
		for (int32 Turn = 0; Turn < RITUAL_MAX_TURNS_TO_PLAY; ++Turn)
		{
			const TArray<FPreviewTurnEntry> Next = TurnManager->PreviewTurnOrder(1);
			if (Next.Num() > 0 && Next[0].Type == ETurnType::Execution)
			{
				break;
			}
			Orchestrator->OnActionCompleted();
			TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		}
		TurnManager->GrantBonusTurn(Foe, 1);
		Orchestrator->OnActionCompleted();
		TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		const TArray<FPreviewTurnEntry> Next = TurnManager->PreviewTurnOrder(1);
		if (!TestTrue(TEXT("The Execution turn is next"), Next.Num() > 0 && Next[0].Type == ETurnType::Execution))
		{
			return;
		}
		// Q-063
		if (!TestTrue(TEXT("Foe's turn before the Execution turn"), Orchestrator->GetCurrentActor() == Foe))
		{
			return;
		}
		FActiveSkillEffect Burn = FActiveSkillEffect::CreateDOT(TEXT("Lethal burn"), RITUAL_BURN_ID, HeroData->CurrentHP,
																 RITUAL_BURN_TURNS, ESpellElement::None);
		Burn.ProcessTiming = ESkillEffectTiming::StartOfOwnTurn;
		EffectManager->ApplyEffect(Hero, Burn, Foe);
		TestTrue(TEXT("Alive until the turn starts"), HeroData->bIsAlive);

		Orchestrator->OnActionCompleted();
		TestWorld->Tick(RITUAL_SETTLE_FRAMES);

		TestFalse(TEXT("The burn paid at the Execution turn start"), HeroData->bIsAlive);
		TestEqual(TEXT("The dead caster's ritual never fired"), Recorder->Entries.Num(), 0);
		TestTrue(TEXT("The fight is over"), Orchestrator->GetCombatState() != ECombatState::InProgress);
	});

	It("holds a ritual fire under a boss phase cinematic, then fires it (B-406b)", [this]()
	{
		const auto MakeDefend = []()
		{
			FAction Defend;
			Defend.ActionType = EActionType::Defend;
			return Defend;
		};
		UCombatCameraDirector *Director = Orchestrator ? Orchestrator->GetCameraDirector() : nullptr;
		if (!TestNotNull(TEXT("Camera director"), Director) || !StartDuelWithRitual(MakeDefend))
		{
			return;
		}
		for (int32 Turn = 0; Turn < RITUAL_MAX_TURNS_TO_PLAY; ++Turn)
		{
			const TArray<FPreviewTurnEntry> Next = TurnManager->PreviewTurnOrder(1);
			if (Next.Num() > 0 && Next[0].Type == ETurnType::Execution)
			{
				break;
			}
			Orchestrator->OnActionCompleted();
			TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		}
		const TArray<FPreviewTurnEntry> Next = TurnManager->PreviewTurnOrder(1);
		if (!TestTrue(TEXT("The Execution turn is next"), Next.Num() > 0 && Next[0].Type == ETurnType::Execution))
		{
			return;
		}

		Director->HoldForBossCinematic(EBossCinematicKind::Phase, Foe, FCombatCameraRules::BossCinematicMaxSeconds);
		Orchestrator->OnActionCompleted();
		TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		TestTrue(TEXT("Still the Execution turn"), TurnManager->GetCurrentTurnType() == ETurnType::Execution);
		TestTrue(TEXT("The cinematic still plays"), Director->IsBossCinematicPlaying());
		TestEqual(TEXT("The ritual waits"), Recorder->Entries.Num(), 0);
		TestTrue(TEXT("The fight is held"), Orchestrator->IsWaitingForAsyncAction());

		Director->FinishBossCinematic();
		TestWorld->Tick(RITUAL_SETTLE_FRAMES);
		TestTrue(TEXT("Then the ritual fired"), Recorder->Saw(Hero, EActionType::Defend, true));
		TestEqual(TEXT("Fired once"), Recorder->Entries.Num(), 1);
		TestTrue(TEXT("Combat still running"), Orchestrator->GetCombatState() == ECombatState::InProgress);
		TestTrue(TEXT("Back on a normal turn"), TurnManager->GetCurrentTurnType() == ETurnType::Normal);
	});

	It("advances past a ritual that can't fire", [this]()
	{
		if (!StartDuelWithRitual([this]() { return MakeAbilityOn(Foe, nullptr); }))
		{
			return;
		}
		PlayTurns();

		TestEqual(TEXT("Nothing fired"), Recorder->Entries.Num(), 0);
		TestTrue(TEXT("Combat still running"), Orchestrator->GetCombatState() == ECombatState::InProgress);
		TestTrue(TEXT("Back on a normal turn"), TurnManager->GetCurrentTurnType() == ETurnType::Normal);
	});
}

#endif
