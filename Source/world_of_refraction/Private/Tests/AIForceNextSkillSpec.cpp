#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "AI/AIDecisionManager.h"
#include "Character/CharacterData.h"
#include "Combat/CombatOrchestrator.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/SpellData.h"

BEGIN_DEFINE_SPEC(FAIForceNextSkillSpec, "WoR.AI.ForceNextSkill", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
END_DEFINE_SPEC(FAIForceNextSkillSpec)

void FAIForceNextSkillSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Orchestrator = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<ACombatOrchestrator>() : nullptr;
	});

	AfterEach([this]()
	{
		if (Orchestrator && Orchestrator->GetCombatState() != ECombatState::Idle)
		{
			Orchestrator->ForceEndCombat();
		}
		Orchestrator = nullptr;
		TestWorld.Reset();
	});

	It("S-124: wor.AI.ForceNextSkill makes an enemy's next pick that skill, once; a Self skill goes on the caster", [this]()
	{
		UAIDecisionManager *AI = TestWorld->GetSubsystem<UAIDecisionManager>();
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, nullptr, /*bAIControlled=*/true);
		AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("orchestrator, AI, enemy and hero"), Orchestrator && AI && Loadout && Hero))
		{
			return;
		}
		AActor *Enemy = Loadout->GetOwner();
		UInventoryComponent *Inventory = Enemy->FindComponentByClass<UInventoryComponent>();
		const auto NewSpell = [](ETargetType TargetType)
		{
			USpellData *Spell = NewObject<USpellData>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), USpellData::StaticClass(), TEXT("S124_Spell")));
			Spell->Element = ESpellElement::Fire;
			Spell->TargetType = TargetType;
			return Spell;
		};
		USpellData *Bolt = NewSpell(ETargetType::Enemy);
		USpellData *Buff = NewSpell(ETargetType::Self);
		Orchestrator->StartCombat({Hero}, {Enemy});
		AI->SetCombatOrchestrator(Orchestrator);
		if (!TestTrue(TEXT("a saved loadout in the fight"), Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].InnateSpells = {Bolt, Buff};
		const auto RunCommand = [this](const FString &Args)
		{
			IConsoleManager::Get().ProcessUserConsoleInput(*(TEXT("wor.AI.ForceNextSkill ") + Args), *GLog, TestWorld->GetWorld());
		};

		TestTrue(TEXT("enemy 0 by index"), UAIDecisionManager::FindFighterForDebug(Orchestrator, TEXT("0")) == Enemy);
		TestTrue(TEXT("a kit skill by its asset name, any case"), UAIDecisionManager::FindSkillForDebug(Enemy, Buff->GetName().ToUpper()) == Buff);

		RunCommand(FString::Printf(TEXT("0 %s"), *Buff->GetName()));
		FAction Pick;
		Pick.Targets = {Hero};
		TestTrue(TEXT("the forced pick replaces the AI's"), AI->TryForcedSkill(Enemy, Pick));
		TestTrue(TEXT("as that spell"), Pick.ActionType == EActionType::Spell && Pick.SpellData == Buff);
		TestTrue(TEXT("a Self spell goes on the caster, not the hero"), Pick.Targets.Num() == 1 && Pick.Targets[0] == Enemy);
		FAction Next;
		TestFalse(TEXT("then it clears"), AI->TryForcedSkill(Enemy, Next));

		RunCommand(FString::Printf(TEXT("%s %s"), *Enemy->GetName(), *Bolt->GetName()));
		FAction Strike;
		TestTrue(TEXT("by the fighter's name"), AI->TryForcedSkill(Enemy, Strike));
		TestTrue(TEXT("an Enemy spell goes at a living enemy"), Strike.SpellData == Bolt && Strike.Targets.Num() == 1 && Strike.Targets[0] == Hero);

		RunCommand(TEXT("0 NoSuchSkill_S124"));
		FAction Unforced;
		TestFalse(TEXT("an unknown skill forces nothing"), AI->TryForcedSkill(Enemy, Unforced));

		AI->ForceNextSkill(Enemy, Bolt);
		AI->ClearCombatOrchestrator();
		AI->SetCombatOrchestrator(Orchestrator);
		FAction NextFight;
		TestFalse(TEXT("a force left unused when the fight ends does not carry over"), AI->TryForcedSkill(Enemy, NextFight));
	});
}

#endif
