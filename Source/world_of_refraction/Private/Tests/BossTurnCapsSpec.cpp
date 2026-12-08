// S-79 (Q-S79a, Q-S79c, Q-S79d)

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "AI/AIDecisionManager.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Boss/BossData.h"
#include "Combat/Boss/BossPhaseComponent.h"
#include "Combat/CombatConstants.h"
#include "Combat/CombatOrchestrator.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/SkillEffectManager.h"

namespace
{
	constexpr float CAPS_TEST_PHASE_LINE = 50.0f;
	constexpr float CAPS_TEST_UNDER_LINE = 40.0f;
	constexpr int32 CAPS_TEST_OVERKILL = 2;
	constexpr int32 CAPS_TEST_SMALL_HIT = 10;
}

BEGIN_DEFINE_SPEC(FBossTurnCapsSpec, "WoR.Boss.TurnCaps", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
	AActor *Boss = nullptr;
	AActor *Hero = nullptr;
	UCharacterDataComponent *BossHP = nullptr;
	UCharacterDataComponent *HeroHP = nullptr;
	UBossPhaseComponent *Phases = nullptr;
END_DEFINE_SPEC(FBossTurnCapsSpec)

void FBossTurnCapsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Orchestrator = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>() : nullptr;
		UBossData *Data = NewObject<UBossData>(GetTransientPackage());
		Data->Boss = FWoRTestWorld::NewCharacterData();
		FBossPhase Two;
		Two.PhaseId = TEXT("Two");
		Two.Conditions.Add({EBossPhaseConditionKind::HPBelowPercent, CAPS_TEST_PHASE_LINE});
		Data->Phases = {Two};
		Boss = TestWorld->SpawnCombatant(Data->Boss, /*bAIControlled=*/true);
		Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		BossHP = Boss ? Boss->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		HeroHP = Hero ? Hero->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		Phases = Boss ? NewObject<UBossPhaseComponent>(Boss) : nullptr;
		if (Phases)
		{
			Boss->AddInstanceComponent(Phases);
			Phases->RegisterComponent();
			Phases->Setup(Data);
		}
		if (Orchestrator && Boss && Hero)
		{
			Orchestrator->StartCombat({Hero}, {Boss});
			Orchestrator->SetEnemyRank(Boss, EEncounterRank::Boss);
		}
	});

	AfterEach([this]()
	{
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		Orchestrator = nullptr;
		Boss = Hero = nullptr;
		BossHP = HeroHP = nullptr;
		Phases = nullptr;
		TestWorld.Reset();
	});

	It("Q-S79c: a boss's hits on one target add up to at most 60% of its max HP a turn; a new turn resets it; others are not capped", [this]()
	{
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		if (!TestTrue(TEXT("orchestrator, executor, boss and hero"), Orchestrator && Executor && BossHP && HeroHP && HeroHP->MaxHP > 0))
		{
			return;
		}
		const int32 Cap = FMath::FloorToInt(HeroHP->MaxHP * CombatConstants::BOSS_TURN_DAMAGE_CAP_SHARE);
		Orchestrator->NoteBossTurnStart(Boss);
		HeroHP->ServerSetHP(HeroHP->MaxHP);

		FActionHitInput Hit;
		Hit.Attacker = Boss;
		Hit.Target = Hero;
		Hit.ActionType = EActionType::None;
		Hit.BaseDamage = HeroHP->MaxHP * CAPS_TEST_OVERKILL;
		Hit.bCanCrit = false;
		Executor->ApplyHit(Hit);
		TestEqual(TEXT("the first overkill hit stops at the cap"), HeroHP->MaxHP - HeroHP->CurrentHP, Cap);
		Executor->ApplyHit(Hit);
		TestEqual(TEXT("a second hit the same turn adds nothing"), HeroHP->MaxHP - HeroHP->CurrentHP, Cap);
		TestTrue(TEXT("so the hero lives through a boss turn"), HeroHP->bIsAlive);

		Orchestrator->NoteBossTurnStart(Hero);
		TestEqual(TEXT("a new turn opens the cap again"),
				  Orchestrator->CapBossTurnDamage(Boss, Hero, CAPS_TEST_SMALL_HIT, HeroHP->MaxHP), CAPS_TEST_SMALL_HIT);
		TestEqual(TEXT("nor the boss's hits on its own side"),
				  Orchestrator->CapBossTurnDamage(Boss, Boss, BossHP->MaxHP * CAPS_TEST_OVERKILL, BossHP->MaxHP), BossHP->MaxHP * CAPS_TEST_OVERKILL);
		TestEqual(TEXT("the hero's own hits on the boss are never capped"),
				  Orchestrator->CapBossTurnDamage(Hero, Boss, BossHP->MaxHP * CAPS_TEST_OVERKILL, BossHP->MaxHP), BossHP->MaxHP * CAPS_TEST_OVERKILL);
		Orchestrator->SetEnemyRank(Boss, EEncounterRank::MiniBoss);
		TestEqual(TEXT("below Boss rank nothing is capped"),
				  Orchestrator->CapBossTurnDamage(Boss, Hero, HeroHP->MaxHP * CAPS_TEST_OVERKILL, HeroHP->MaxHP), HeroHP->MaxHP * CAPS_TEST_OVERKILL);
	});

	It("S-90: the cap is read from the fight in progress, not an ended fight's orchestrator first in the world", [this]()
	{
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		if (!TestTrue(TEXT("orchestrator, executor and hero"), Orchestrator && Executor && HeroHP && HeroHP->MaxHP > 0))
		{
			return;
		}
		Orchestrator->ForceEndCombat();
		ACombatOrchestrator *Second = TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>();
		if (!TestNotNull(TEXT("a second orchestrator"), Second))
		{
			return;
		}
		TestTrue(TEXT("no fight in progress: the first orchestrator (S-91)"), ACombatOrchestrator::FindCurrent(TestWorld->GetWorld()) == Orchestrator);
		Second->StartCombat({Hero}, {Boss});
		TestTrue(TEXT("the fight in progress, not the first in the world (S-91)"), ACombatOrchestrator::FindCurrent(TestWorld->GetWorld()) == Second);
		Second->SetEnemyRank(Boss, EEncounterRank::Boss);
		Second->NoteBossTurnStart(Boss);
		HeroHP->ServerSetHP(HeroHP->MaxHP);

		FActionHitInput Hit;
		Hit.Attacker = Boss;
		Hit.Target = Hero;
		Hit.ActionType = EActionType::None;
		Hit.BaseDamage = HeroHP->MaxHP * CAPS_TEST_OVERKILL;
		Hit.bCanCrit = false;
		Executor->ApplyHit(Hit);
		TestEqual(TEXT("the overkill hit stops at the cap"), HeroHP->MaxHP - HeroHP->CurrentHP,
				  FMath::FloorToInt(HeroHP->MaxHP * CombatConstants::BOSS_TURN_DAMAGE_CAP_SHARE));
		Second->ForceEndCombat();
	});

	It("S-91: an owner with no weapon or ring passes the loadout check (a hub Spirit's no-primary warning was noise)", [this]()
	{
		AActor *Spirit = TestWorld->GetWorld()->SpawnActor<AActor>();
		UInventoryComponent *Inv = Spirit ? NewObject<UInventoryComponent>(Spirit) : nullptr;
		ULoadoutComponent *Loadout = Spirit ? NewObject<ULoadoutComponent>(Spirit) : nullptr;
		if (!TestTrue(TEXT("a loadout and an inventory"), Loadout && Inv))
		{
			return;
		}
		Spirit->AddInstanceComponent(Inv);
		Inv->RegisterComponent();
		Spirit->AddInstanceComponent(Loadout);
		Loadout->RegisterComponent();
		Inv->SavedLoadouts.SetNum(1);
		TestTrue(TEXT("nothing to check, so it passes"), Loadout->ValidateLoadout(0, Inv));
	});

	It("Q-S79d: no self-heal on the boss's first turn of a phase, then one heal of at most 15% of max HP, still once per fight", [this]()
	{
		if (!TestTrue(TEXT("orchestrator, boss with phases, hero"), Orchestrator && BossHP && HeroHP && Phases && BossHP->MaxHP > 0))
		{
			return;
		}
		Orchestrator->NoteBossTurnStart(Boss);
		TestTrue(TEXT("before any phase the boss may heal"), Orchestrator->CanSelfHeal(Boss));

		BossHP->ServerSetHP(FMath::FloorToInt(BossHP->MaxHP * CAPS_TEST_UNDER_LINE / 100.0f));
		TestEqual(TEXT("dropping under the line reaches phase 2"), Phases->GetReachedPhaseCount(), 1);
		TestFalse(TEXT("held as soon as the phase is reached, under the 0.40 heal line"), Orchestrator->CanSelfHeal(Boss));
		Orchestrator->NoteBossTurnStart(Boss);
		TestFalse(TEXT("held on the boss's first turn of the phase"), Orchestrator->CanSelfHeal(Boss));
		Orchestrator->NoteBossTurnStart(Hero);
		TestFalse(TEXT("still held through the others' turns"), Orchestrator->CanSelfHeal(Boss));
		Orchestrator->NoteBossTurnStart(Boss);
		TestTrue(TEXT("free on its next turn"), Orchestrator->CanSelfHeal(Boss));

		const int32 Before = BossHP->CurrentHP;
		BossHP->ServerHeal(BossHP->MaxHP);
		TestEqual(TEXT("a full heal gives the boss 15% of max HP"), BossHP->CurrentHP - Before,
				  FMath::FloorToInt(BossHP->MaxHP * CombatConstants::BOSS_HEAL_CAP_SHARE));
		Orchestrator->NoteSelfHeal(Boss);
		Orchestrator->NoteBossTurnStart(Boss);
		TestFalse(TEXT("still once per fight"), Orchestrator->CanSelfHeal(Boss));

		HeroHP->ServerSetHP(1);
		HeroHP->ServerHeal(HeroHP->MaxHP);
		TestEqual(TEXT("the hero's heals are not capped"), HeroHP->CurrentHP, HeroHP->MaxHP);
	});

	It("S-135: a capped heal reports what landed, so its popup shows the capped number", [this]()
	{
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!TestTrue(TEXT("orchestrator, effects, boss"), Orchestrator && Effects && BossHP && BossHP->MaxHP > 0))
		{
			return;
		}
		Orchestrator->NoteBossTurnStart(Boss);
		BossHP->ServerSetHP(1);
		const int32 Cap = FMath::FloorToInt(BossHP->MaxHP * CombatConstants::BOSS_HEAL_CAP_SHARE);
		TestEqual(TEXT("ServerHeal returns the capped heal"), BossHP->ServerHeal(BossHP->MaxHP), Cap);
		BossHP->ServerSetHP(1);
		TestEqual(TEXT("HealActor (the popup and OnHealingDone) gets the capped heal, not the asked one"),
				  Effects->HealActor(Boss, BossHP->MaxHP, Boss), Cap);
		TestEqual(TEXT("and that is what the HP shows"), BossHP->CurrentHP, 1 + Cap);
	});

	It("S-137: an overheal reports only the HP really gained, so its popup never shows more than was missing", [this]()
	{
		USkillEffectManager *Effects = TestWorld->GetSubsystem<USkillEffectManager>();
		if (!TestTrue(TEXT("orchestrator, effects, boss"), Orchestrator && Effects && BossHP && BossHP->MaxHP > 0))
		{
			return;
		}
		Orchestrator->NoteBossTurnStart(Boss);
		const int32 Cap = FMath::FloorToInt(BossHP->MaxHP * CombatConstants::BOSS_HEAL_CAP_SHARE);
		const int32 Missing = Cap / 2;  // less than the cap, as in the brain's PIE (24 HP down, Cauterize's capped 54 read +54)
		if (!TestTrue(TEXT("a cap with room below it"), Missing > 0)) return;
		BossHP->ServerSetHP(BossHP->MaxHP - Missing);
		TestEqual(TEXT("HealActor (the popup and OnHealingDone) gets the HP gained, not the capped heal"),
				  Effects->HealActor(Boss, BossHP->MaxHP, Boss), Missing);
		TestEqual(TEXT("at full HP"), BossHP->CurrentHP, BossHP->MaxHP);
		TestEqual(TEXT("a heal at full HP gains nothing (no popup)"), BossHP->ServerHeal(BossHP->MaxHP), 0);
		HeroHP->ServerSetHP(HeroHP->MaxHP - 1);
		TestEqual(TEXT("the hero (no cap) too: only the 1 HP missing"), HeroHP->ServerHeal(HeroHP->MaxHP), 1);
	});

	It("Q-S79a: an enemy's All-count skill aimed at a foe hits every living foe, the chosen one first", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		AActor *First = World->SpawnActor<AActor>();
		AActor *Chosen = World->SpawnActor<AActor>();
		AActor *Third = World->SpawnActor<AActor>();
		const TArray<AActor *> Living = {First, Chosen, Third};
		USpellData *Wave = NewObject<USpellData>(GetTransientPackage());
		Wave->TargetType = ETargetType::Enemy;
		Wave->TargetCount = ETargetCount::All;

		FAction Action;
		Action.ActionType = EActionType::Spell;
		Action.SpellData = Wave;
		Action.Targets = {Chosen};
		TestTrue(TEXT("the targets grow"), UAIDecisionManager::ExpandGroupTargets(Action, Living));
		TestEqual(TEXT("every living foe"), Action.Targets.Num(), Living.Num());
		TestTrue(TEXT("the chosen one first, no repeats"), Action.Targets[0] == Chosen && Action.Targets.Contains(First) && Action.Targets.Contains(Third));

		Wave->TargetCount = ETargetCount::Single;
		FAction Single = Action;
		Single.Targets = {Chosen};
		TestFalse(TEXT("a Single skill is unchanged"), UAIDecisionManager::ExpandGroupTargets(Single, Living));
		TestEqual(TEXT("one target"), Single.Targets.Num(), 1);

		Wave->TargetCount = ETargetCount::All;
		Wave->TargetType = ETargetType::Ally;
		FAction AllyGroup = Action;
		AllyGroup.Targets = {Chosen};
		TestFalse(TEXT("an Ally skill is unchanged"), UAIDecisionManager::ExpandGroupTargets(AllyGroup, Living));

		Wave->TargetType = ETargetType::Enemy;
		FAction NotAFoe = Action;
		NotAFoe.Targets = {World->SpawnActor<AActor>()};
		TestFalse(TEXT("aimed at someone not among the foes: unchanged"), UAIDecisionManager::ExpandGroupTargets(NotAFoe, Living));
	});
}

#endif
