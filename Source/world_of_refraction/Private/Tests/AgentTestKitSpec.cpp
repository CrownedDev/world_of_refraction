// D-250

#if WITH_DEV_AUTOMATION_TESTS

#include "Debug/Inventory/AgentTestKitDebug.h"
#include "Equipment/Rings/RingData.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Misc/AutomationTest.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/SpellData.h"
#include "WoRTestWorld.h"

BEGIN_DEFINE_SPEC(FAgentTestKitSpec, "WoR.Debug.GiveTestKit", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAgentTestKitSpec)

void FAgentTestKitSpec::Define()
{
	It("gives the adapters in turn up to the kit's count, and a second give adds none", [this]()
	{
		FWoRTestWorld TestWorld;
		TestTrue(TEXT("test world created"), TestWorld.Create());
		AActor *Owner = TestWorld.SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestNotNull(TEXT("owner"), Owner)) return;
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Owner);

		TestEqual(TEXT("no adapter to give"), WoRAgentTestKit::GiveRings(*Inventory, {}), 0);

		const TArray<URingData *> Rings = {NewObject<URingData>(GetTransientPackage()), NewObject<URingData>(GetTransientPackage())};
		const int32 Given = WoRAgentTestKit::GiveRings(*Inventory, Rings);
		TestTrue(TEXT("some given"), Given > 0);
		TestTrue(TEXT("within the kit's count"), Given <= WoRAgentTestKit::ADAPTERS);
		TestEqual(TEXT("all owned"), Inventory->Rings.Num(), Given);
		TestTrue(TEXT("both kinds given"), Inventory->OwnsRingAsset(Rings[0]) && Inventory->OwnsRingAsset(Rings[1]));
		TestEqual(TEXT("a second give adds none"), WoRAgentTestKit::GiveRings(*Inventory, Rings), 0);
	});

	It("says so when there is no played character", [this]()
	{
		FWoRTestWorld TestWorld;
		TestTrue(TEXT("test world created"), TestWorld.Create());
		TestTrue(TEXT("refused with the reason"), WoRAgentTestKit::GiveTestKit(TestWorld.GetWorld(), {}).StartsWith(TEXT("no played character")));
		TestTrue(TEXT("no world"), WoRAgentTestKit::GiveTestKit(nullptr, {}).StartsWith(TEXT("no played character")));
	});

	It("S-85b: wor.Debug.LearnSkill teaches a named party member a skill by its path, once", [this]()
	{
		FWoRTestWorld TestWorld;
		TestTrue(TEXT("test world created"), TestWorld.Create());
		UPartySessionSubsystem *Session = TestWorld.GetSubsystem<UPartySessionSubsystem>();
		UPoolSubsystem *Pool = TestWorld.GetSubsystem<UPoolSubsystem>();
		UParty *Party = Session ? Session->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("party"), Party) || !TestNotNull(TEXT("pool"), Pool)) return;
		UCharacterData *Learner = FWoRTestWorld::NewCharacterData();
		Learner->Name = TEXT("Learner");
		Party->Members.Empty();
		Party->Members.AddDefaulted_GetRef().CharacterData = Learner;
		const FName Key = UPoolSubsystem::GetCharacterKey(Learner);
		Pool->BankSkills(Key, {}, {});
		const USpellData *Spell = NewObject<USpellData>(GetTransientPackage());

		TestTrue(TEXT("usage without both arguments"), WoRAgentTestKit::LearnSkill(TestWorld.GetWorld(), {TEXT("Learner")}).StartsWith(TEXT("usage")));
		TestTrue(TEXT("an unknown member is named"), WoRAgentTestKit::LearnSkill(TestWorld.GetWorld(), {TEXT("Nobody"), Spell->GetPathName()}).StartsWith(TEXT("no party member")));
		WoRAgentTestKit::LearnSkill(TestWorld.GetWorld(), {TEXT("learner"), Spell->GetPathName()});
		TestTrue(TEXT("the member knows it"), Pool->KnowsSpell(Key, Spell));
		TestTrue(TEXT("a second teach is refused"), WoRAgentTestKit::LearnSkill(TestWorld.GetWorld(), {TEXT("0"), Spell->GetPathName()}).Contains(TEXT("can't learn")));
	});
}

#endif
