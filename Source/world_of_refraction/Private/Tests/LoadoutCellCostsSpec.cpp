// LoadoutCellCostsSpec.cpp
// B-665 (D-287): a saved loadout over its class's cells (an old save under D-206's costs) loses its extra pieces on load,
// each named in a notice.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "PartsDroppedRecorder.h"
#include "Character/CharacterData.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"

namespace
{
	/** A Resonator's weapon (2) leaves room for this many adapters (1 each) in its 5 cells. */
	const int32 CELL_COSTS_ADAPTERS_IN_CELLS =
		(LoadoutConstants::LOADOUT_TOTAL_BUDGET - LoadoutClassTable::RESONATOR.WeaponCost) / LoadoutClassTable::RESONATOR.AdapterCost;

	template <class TComponent>
	TComponent *CellCostsAddComponent(AActor *Actor)
	{
		TComponent *Component = NewObject<TComponent>(Actor);
		Actor->AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}
}

BEGIN_DEFINE_SPEC(FLoadoutCellCostsSpec, "WoR.Loadout.CellCosts", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FLoadoutCellCostsSpec)

void FLoadoutCellCostsSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
	});

	AfterEach([this]() { TestWorld.Reset(); });

	It("drops a saved Resonator loadout's adapter over the cells on load, with a notice (D-287)", [this]()
	{
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->CharacterClass = ECharacterClass::Resonator;
		Data->Name = TEXT("Tester");
		AActor *Owner = TestWorld->SpawnCombatant(Data);
		if (!TestNotNull(TEXT("owner"), Owner)) return;
		CellCostsAddComponent<UCurrencyComponent>(Owner);
		UInventoryComponent *Inventory = CellCostsAddComponent<UInventoryComponent>(Owner);
		ULoadoutComponent *Loadouts = CellCostsAddComponent<ULoadoutComponent>(Owner);
		Loadouts->InitializeFromCharacterData(Data, Inventory);

		bool bOwned = Inventory->AddWeapon(NewObject<UWeaponData>(GetTransientPackage()));
		for (int32 Index = 0; Index <= CELL_COSTS_ADAPTERS_IN_CELLS; ++Index)
		{
			bOwned &= Inventory->AddRing(NewObject<URingData>(GetTransientPackage()));
		}
		if (!TestTrue(TEXT("a weapon and one adapter too many owned"), bOwned) || !TestTrue(TEXT("a saved loadout"), Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex)))
		{
			return;
		}
		FCombatLoadout &Saved = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		Saved.PrimarySlotType = EPrimarySlotType::Weapon;
		Saved.PrimaryWeapon.WeaponEntry = Inventory->Weapons[0];
		Saved.RingLoadout.Reset();
		for (const FRingInventoryEntry &Ring : Inventory->Rings)
		{
			FRingLoadoutEntry Entry;
			Entry.RingEntry = Ring;
			Saved.RingLoadout.Add(Entry);
		}
		Saved.BuildSlotsFromOldFields(ECharacterClass::Resonator);
		TestTrue(TEXT("saved under the old costs: over the cells now (2 + 4 = 6)"),
				 FLoadoutRules::CollectClassLimitFindings(Saved, ECharacterClass::Resonator).ContainsByPredicate([](const FInvalidSlotFinding &F)
																												 { return F.SlotType == ELoadoutSlotType::RingOverflow; }));

		UPartsDroppedRecorder *Recorder = NewObject<UPartsDroppedRecorder>();
		Loadouts->OnPartsDropped.AddDynamic(Recorder, &UPartsDroppedRecorder::Record);
		Loadouts->DropInvalidPartsFromAllLoadouts(); // what the load does (CharacterDataComponent)

		const FCombatLoadout &Loaded = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		const int32 Worn = Loaded.RingLoadout.FilterByPredicate([](const FRingLoadoutEntry &Ring) { return Ring.IsValid(); }).Num();
		TestEqual(TEXT("the adapters that fit stay"), Worn, CELL_COSTS_ADAPTERS_IN_CELLS);
		TestTrue(TEXT("the weapon stays"), Loaded.PrimaryWeapon.IsValid());
		TestEqual(TEXT("the loadout is within its cells"), FLoadoutRules::CollectClassLimitFindings(Loaded, ECharacterClass::Resonator).Num(), 0);
		TestTrue(TEXT("a notice says what was removed"), Recorder->Messages.ContainsByPredicate([](const FText &Message) { return Message.ToString().StartsWith(TEXT("Removed: ")); }));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
