#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "AI/AIDecisionManager.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/CombatOrchestrator.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/SpellData.h"
#include "Skills/Effects/EffectDefinition.h"

namespace
{
	constexpr float BOSS_HEAL_AMOUNT = 25.0f;
	constexpr int32 BOSS_LOW_HP = 1;
}

BEGIN_DEFINE_SPEC(FAIBossSelfHealSpec, "WoR.AI.BossSelfHeal", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	ACombatOrchestrator *Orchestrator = nullptr;
END_DEFINE_SPEC(FAIBossSelfHealSpec)

void FAIBossSelfHealSpec::Define()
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

	It("S-60 (Q-S60): a boss heals itself once per fight, then fights on; other ranks heal as before", [this]()
	{
		UAIDecisionManager *AI = TestWorld->GetSubsystem<UAIDecisionManager>();
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data, nullptr, /*bAIControlled=*/true);
		AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("orchestrator, AI, boss and hero"), Orchestrator && AI && Loadout && Hero))
		{
			return;
		}
		AActor *Boss = Loadout->GetOwner();
		UInventoryComponent *Inventory = Boss->FindComponentByClass<UInventoryComponent>();
		UCharacterDataComponent *BossData = Boss->FindComponentByClass<UCharacterDataComponent>();
		if (!TestTrue(TEXT("a saved loadout and a data component"), Inventory && BossData && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		USpellData *Mend = NewObject<USpellData>(GetTransientPackage());
		Mend->Element = ESpellElement::Generic;
		Mend->TargetType = ETargetType::Ally;
		UEffectDefinition *HealDef = NewObject<UEffectDefinition>(GetTransientPackage());
		FSkillEffectPayload Heal;
		Heal.EffectType = ESkillEffectType::HealthRestore;
		Heal.Magnitude = BOSS_HEAL_AMOUNT;
		FSkillEffect Effect;
		Effect.Payloads.Add(Heal);
		HealDef->Effects.Add(Effect);
		Mend->ReferencedEffects.Add(HealDef);
		Orchestrator->StartCombat({Hero}, {Boss});
		Orchestrator->SetEnemyRank(Boss, EEncounterRank::Boss);
		if (!TestTrue(TEXT("a saved loadout in the fight"), Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].InnateSpells = {Mend};  // after the start, which may build the enemy's kit
		if (!TestTrue(TEXT("the boss has the heal"), AI->FindHealingSpell(Loadout) == Mend))
		{
			return;
		}
		BossData->CurrentHP = BOSS_LOW_HP;

		FAction First;
		TestTrue(TEXT("a boss near death heals itself"), AI->TrySurvivalBranch(Boss, Loadout, First) && First.SpellData == Mend);
		TestTrue(TEXT("choosing the heal does not use it up"), Orchestrator->CanSelfHeal(Boss));
		AI->NoteIfSelfHeal(Boss, First);  // what ExecuteDecision does when it submits the heal
		TestFalse(TEXT("submitting it does"), Orchestrator->CanSelfHeal(Boss));
		FAction Second;
		TestFalse(TEXT("the second time the survival path neither heals nor defends (no ward or energy item): it fights on"),
				  AI->TrySurvivalBranch(Boss, Loadout, Second));
		constexpr float NoHealThreshold = -1.0f;  // the Easy pick's threshold once the heal is used
		TestEqual(TEXT("its Easy random pick has no heal either"),
				  UAIDecisionManager::GetEasySpellPicks({Mend}, static_cast<float>(BOSS_LOW_HP) / BossData->MaxHP, NoHealThreshold).Num(), 0);

		Orchestrator->SetEnemyRank(Boss, EEncounterRank::MiniBoss);
		FAction NotABoss;
		TestTrue(TEXT("below Boss rank it heals as before"), AI->TrySurvivalBranch(Boss, Loadout, NotABoss) && NotABoss.SpellData == Mend);
		Orchestrator->SetEncounterRank(EEncounterRank::Boss);
		TestTrue(TEXT("an ally in a boss fight is never limited"), Orchestrator->CanSelfHeal(Hero) && !Orchestrator->IsBossEnemy(Hero));
	});
}

#endif
