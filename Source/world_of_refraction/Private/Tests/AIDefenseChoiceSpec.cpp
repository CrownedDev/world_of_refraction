#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "AI/AIDecisionManager.h"
#include "Character/CharacterDataComponent.h"

namespace
{
	constexpr int32 DEFENDER_LOW_HP = 10;
	constexpr int32 LETHAL_HIT = 90;
	constexpr float NORMAL_ATTACK_SIZE = 1.0f;
}

BEGIN_DEFINE_SPEC(FAIDefenseChoiceSpec, "WoR.AI.DefenseChoice", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FAIDefenseChoiceSpec)

void FAIDefenseChoiceSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
	});

	AfterEach([this]()
	{
		TestWorld.Reset();
	});

	It("S-132 (Q-132): a lethal hit gets the same pick as any hit, so an Easy AI guards it instead of dodging", [this]()
	{
		UAIDecisionManager *AI = TestWorld->GetSubsystem<UAIDecisionManager>();
		AActor *Defender = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData(), /*bAIControlled=*/true);
		UCharacterDataComponent *Data = Defender ? Defender->FindComponentByClass<UCharacterDataComponent>() : nullptr;
		if (!TestTrue(TEXT("AI and a defender with data"), AI && Data))
		{
			return;
		}
		Data->CurrentHP = DEFENDER_LOW_HP;

		TestEqual(TEXT("Easy guards a lethal hit (was a forced Dodge)"),
				  AI->ChooseDefenseType(Defender, NORMAL_ATTACK_SIZE, LETHAL_HIT, EAIDifficulty::Easy), EDefenseType::Block);
		TestEqual(TEXT("Easy guards a normal hit"),
				  AI->ChooseDefenseType(Defender, NORMAL_ATTACK_SIZE, DEFENDER_LOW_HP - 1, EAIDifficulty::Easy), EDefenseType::Block);
	});
}

#endif
