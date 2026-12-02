
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Combat/Actions/ActionExecutor.h"
#include "Combat/Mechanics/BrokenDarknessManager.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/EconomyService.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Skills/Definitions/SpellData.h"

namespace
{
	constexpr float BD_COPIES_ABSORBED_EP = 10.f;
}

BEGIN_DEFINE_SPEC(FBDGenericCopiesSpec, "WoR.BrokenDarkness.GenericCopies", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FBDGenericCopiesSpec)

void FBDGenericCopiesSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
	});

	AfterEach([this]() { TestWorld.Reset(); });

	It("D-301 (S-56): a Generic starting spell casts as the absorbed element, and its copy is never an owned item", [this]()
	{
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Caster;
		Data->InnateElement = ESpellElement::Darkness;
		Data->bBrokenDarknessInnate = true;
		ULoadoutComponent *Loadout = TestWorld->SpawnCombatantWithLoadout(Data);
		if (!TestNotNull(TEXT("BD spawned"), Loadout))
		{
			return;
		}
		AActor *Hero = Loadout->GetOwner();
		UBrokenDarknessManager *BD = Hero->FindComponentByClass<UBrokenDarknessManager>();
		BD = BD ? BD : FWoRTestWorld::AddComponent<UBrokenDarknessManager>(Hero);
		BD->InitializeBornBrokenDarkness();
		if (!Hero->FindComponentByClass<UCurrencyComponent>())
		{
			FWoRTestWorld::AddComponent<UCurrencyComponent>(Hero);
		}
		UInventoryComponent *Inventory = Hero->FindComponentByClass<UInventoryComponent>();
		UActionExecutor *Executor = TestWorld->GetSubsystem<UActionExecutor>();
		UEconomyService *Economy = TestWorld->GetSubsystem<UEconomyService>();
		if (!TestTrue(TEXT("inventory, saved loadout, executor and economy"),
					  Inventory && Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex) && Executor && Economy))
		{
			return;
		}
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		USpellData *Bolt = NewObject<USpellData>(GetTransientPackage());
		Bolt->Element = ESpellElement::Generic;
		TestTrue(TEXT("Bolt is learned"), Inventory->LearnSpell(Bolt));
		Active.InnateSpells.Add(Bolt);

		TestEqual(TEXT("in the Darkness pool it casts as Darkness"), Executor->ResolveSpellCastElement(Hero, Bolt), ESpellElement::Darkness);

		BD->GrantAbsorptionEnergy(BD_COPIES_ABSORBED_EP, ESpellElement::Fire);
		if (!TestEqual(TEXT("Fire is the active pool"), BD->GetActivePool(), ESpellElement::Fire))
		{
			return;
		}
		TestTrue(TEXT("its copy is in the Fire pool it casts from"), Loadout->GetAvailableSpells().Contains(Bolt));
		TestEqual(TEXT("the copy casts as Fire"), Executor->ResolveSpellCastElement(Hero, Bolt), ESpellElement::Fire);
		TestTrue(TEXT("a Fire cast is allowed"),
				 UBrokenDarknessManager::IsElementCastable(Hero, Hero->FindComponentByClass<UCharacterDataComponent>(), BD, ESpellElement::Fire));

		// The guard: the copy is never stored, so the inventory, the saved loadout and the save hold only the original.
		TestEqual(TEXT("one Bolt owned"), Inventory->Spells.CountSpell(Bolt), 1);
		TestEqual(TEXT("the Darkness pool holds it once"), Active.InnateSpells.Num(), 1);
		TestFalse(TEXT("no element pool stores a copy"),
				  Active.BDSpellPools.ContainsByPredicate([Bolt](const FBDElementSpellPool &Pool) { return Pool.Spells.Contains(Bolt); }));

		// Dismantle and give act on the owned list (a spell has no sell): one Bolt can go once, the copy can't go on its own.
		TestTrue(TEXT("the original dismantles"), Economy->DismantleSpell(Hero, Bolt));
		TestFalse(TEXT("there is no copy left to dismantle"), Economy->DismantleSpell(Hero, Bolt));

		// Removing the original removes every copy.
		Active.InnateSpells.Remove(Bolt);
		TestFalse(TEXT("the Fire copy is gone with it"), Loadout->GetAvailableSpells().Contains(Bolt));
	});
}

#endif
