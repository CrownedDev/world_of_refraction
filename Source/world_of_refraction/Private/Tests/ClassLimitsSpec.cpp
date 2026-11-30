// ClassLimitsSpec.cpp
// B-303 (D-110 unified loadout): one class table. B-665 (D-287, Crown 2026-11-30, "lore accurate"; replaces D-206's
// costs): every class has 5 cells; the gear costs by class (Generic weapon 1 / adapter 2, Resonator weapon 2 / adapter
// 1, Refractor 2 / 2), an evolution 2 (in a socket or alone), a crystal, fusion or stone 0. The counts stay: Refractor
// one item, Generic two weapons + one adapter, Resonator one weapon + at most 5 adapters. Each class at its exact limit
// fits and one over is refused (and cleared); a Generic's full set can't also carry an evolution.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryConstants.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"

namespace
{
	const FCrystalId CLASS_LIMITS_TEST_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	constexpr int32 CLASS_LIMITS_TEST_DURABILITY = 5;

	FRuntimeAttachedItem ClassLimitsTestGem()
	{
		FRuntimeAttachedItem Attached;
		Attached.Kind = EAttachedItemKind::Crystal;
		Attached.Crystal = FCrystalAttachment(CLASS_LIMITS_TEST_GEM, CLASS_LIMITS_TEST_DURABILITY);
		return Attached;
	}

	FRuntimeAttachedItem ClassLimitsTestStone()
	{
		FRuntimeAttachedItem Attached;
		Attached.Kind = EAttachedItemKind::AugmentStone;
		Attached.Crystal = FCrystalAttachment(FCrystalId(ECrystalType::DamageStone, EItemTier::F_Tier), 0);
		return Attached;
	}

	FRuntimeAttachedItem ClassLimitsTestEvolution()
	{
		FRuntimeAttachedItem Attached;
		Attached.Kind = EAttachedItemKind::Evolution;
		Attached.Evolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
		return Attached;
	}

	FWeaponLoadoutEntry ClassLimitsTestWeapon(const FRuntimeAttachedItem &Attached = FRuntimeAttachedItem(),
											  const FRuntimeAttachedItem &Stone = FRuntimeAttachedItem())
	{
		FWeaponLoadoutEntry Entry;
		Entry.WeaponEntry.Weapon = NewObject<UWeaponData>(GetTransientPackage());
		Entry.WeaponEntry.AttachedItem = Attached;
		Entry.WeaponEntry.StoneSocket = Stone;
		return Entry;
	}

	FRingLoadoutEntry ClassLimitsTestAdapter(const FRuntimeAttachedItem &Attached = FRuntimeAttachedItem(),
											 const FRuntimeAttachedItem &Stone = FRuntimeAttachedItem())
	{
		FRingLoadoutEntry Entry;
		Entry.RingEntry.Ring = NewObject<URingData>(GetTransientPackage());
		Entry.RingEntry.AttachedItem = Attached;
		Entry.RingEntry.StoneSocket = Stone;
		return Entry;
	}

	FCombatLoadout ClassLimitsRefractorWeapon(const FRuntimeAttachedItem &Attached, const FRuntimeAttachedItem &Stone = FRuntimeAttachedItem())
	{
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon = ClassLimitsTestWeapon(Attached, Stone);
		return Loadout;
	}

	/** A Generic's full set: two weapons and its adapter entry (D-210). */
	FCombatLoadout ClassLimitsGenericFullSet(const FRuntimeAttachedItem &FirstWeaponSocket = FRuntimeAttachedItem())
	{
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon = ClassLimitsTestWeapon(FirstWeaponSocket);
		Loadout.SecondarySlotType = ESecondarySlotType::Weapon;
		Loadout.SecondaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestGem());
		Loadout.RingLoadout.Add(ClassLimitsTestAdapter(ClassLimitsTestGem()));
		return Loadout;
	}

	bool ClassLimitsHasBudgetFinding(const TArray<FInvalidSlotFinding> &Findings)
	{
		return Findings.ContainsByPredicate([](const FInvalidSlotFinding &F) { return F.Reason.Contains(TEXT("exceeds budget")); });
	}

	bool ClassLimitsClearsBy(const TArray<FInvalidSlotFinding> &Findings, ELoadoutSlotType Type)
	{
		return Findings.ContainsByPredicate([Type](const FInvalidSlotFinding &F) { return F.bClearable && F.SlotType == Type; });
	}
}

BEGIN_DEFINE_SPEC(FClassLimitsSpec, "WoR.Loadout.ClassLimits", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FClassLimitsSpec)

void FClassLimitsSpec::Define()
{
	It("holds Crown's table (D-287): 5 cells each, the gear's cost by class, the counts as before", [this]()
	{
		const FLoadoutClassLimits Refractor = LoadoutClassTable::Get(ECharacterClass::Caster);
		const FLoadoutClassLimits Generic = LoadoutClassTable::Get(ECharacterClass::Generic);
		const FLoadoutClassLimits Resonator = LoadoutClassTable::Get(ECharacterClass::Resonator);
		TestTrue(TEXT("Refractor 5 / one item / weapon 2 / adapter 2"),
				 Refractor.Budget == 5 && Refractor.MaxItems == 1 && Refractor.WeaponCost == 2 && Refractor.AdapterCost == 2);
		TestTrue(TEXT("Generic 5 / three items / two weapons / one adapter / weapon 1 / adapter 2"),
				 Generic.Budget == 5 && Generic.MaxItems == 3 && Generic.MaxWeapons == 2 && Generic.MaxAdapters == 1 &&
					 Generic.WeaponCost == 1 && Generic.AdapterCost == 2);
		TestTrue(TEXT("Resonator 5 / one weapon / at most 5 adapters / weapon 2 / adapter 1"),
				 Resonator.Budget == LoadoutConstants::LOADOUT_TOTAL_BUDGET && Resonator.MaxWeapons == 1 && Resonator.MaxAdapters == 5 &&
					 Resonator.WeaponCost == 2 && Resonator.AdapterCost == 1);
	});

	It("costs the gear by class, an evolution 2 and gems nothing (D-287)", [this]()
	{
		TestEqual(TEXT("a crystal"), LoadoutConstants::LOADOUT_CRYSTAL_COST, 0);
		TestEqual(TEXT("a stone"), LoadoutConstants::LOADOUT_STONE_COST, 0);
		TestEqual(TEXT("an evolution on gear"), LoadoutConstants::LOADOUT_EVOLUTION_COST, 2);
		TestEqual(TEXT("an evolution alone"), LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST, 2);

		const auto CostOfWeapon = [](ECharacterClass Class, const FRuntimeAttachedItem &Attached, const FRuntimeAttachedItem &Stone)
		{ return FLoadoutRules::SlotCost(FLoadoutSlot::FromWeaponLoadoutEntry(ClassLimitsTestWeapon(Attached, Stone)), Class); };
		const auto CostOfAdapter = [](ECharacterClass Class, const FRuntimeAttachedItem &Attached, const FRuntimeAttachedItem &Stone)
		{ return FLoadoutRules::SlotCost(FLoadoutSlot::FromRingLoadoutEntry(ClassLimitsTestAdapter(Attached, Stone)), Class); };
		const FRuntimeAttachedItem None;
		TestEqual(TEXT("Generic weapon"), CostOfWeapon(ECharacterClass::Generic, None, None), 1);
		TestEqual(TEXT("Generic weapon with a crystal and a stone: still 1"), CostOfWeapon(ECharacterClass::Generic, ClassLimitsTestGem(), ClassLimitsTestStone()), 1);
		TestEqual(TEXT("Generic evolved weapon"), CostOfWeapon(ECharacterClass::Generic, ClassLimitsTestEvolution(), None), 3);
		TestEqual(TEXT("Generic adapter"), CostOfAdapter(ECharacterClass::Generic, ClassLimitsTestGem(), None), 2);
		TestEqual(TEXT("Resonator weapon"), CostOfWeapon(ECharacterClass::Resonator, ClassLimitsTestGem(), None), 2);
		TestEqual(TEXT("Resonator adapter"), CostOfAdapter(ECharacterClass::Resonator, ClassLimitsTestGem(), ClassLimitsTestStone()), 1);
		TestEqual(TEXT("Resonator evolved adapter"), CostOfAdapter(ECharacterClass::Resonator, ClassLimitsTestEvolution(), None), 3);
		TestEqual(TEXT("Refractor weapon"), CostOfWeapon(ECharacterClass::Caster, None, None), 2);
		TestEqual(TEXT("Refractor evolved adapter"), CostOfAdapter(ECharacterClass::Caster, ClassLimitsTestEvolution(), ClassLimitsTestStone()), 4);
		TestEqual(TEXT("empty slot"), FLoadoutRules::SlotCost(FLoadoutSlot(), ECharacterClass::Generic), 0);
	});

	It("keeps the pouch capacity costs as they were", [this]()
	{
		TestEqual(TEXT("bare weapon"), InventoryConstants::WEAPON_BASE_SLOT_COST, 1);
		TestEqual(TEXT("weapon + crystal"), InventoryConstants::WEAPON_CRYSTAL_SLOT_COST, 2);
		TestEqual(TEXT("weapon + evolution"), InventoryConstants::WEAPON_EVOLUTION_SLOT_COST, 3);
		TestEqual(TEXT("adapter"), InventoryConstants::RING_BASE_SLOT_COST, 1);
		TestEqual(TEXT("evolved adapter"), InventoryConstants::RING_EVOLUTION_SLOT_COST, 2);
	});

	It("fits a Refractor's one piece whatever is in it (4 at most of 5), and counts a second piece as too many", [this]()
	{
		const auto Findings = [](const FCombatLoadout &Loadout) { return FLoadoutRules::CollectClassLimitFindings(Loadout, ECharacterClass::Caster); };
		TestEqual(TEXT("an evolved weapon with a stone fits (4)"), Findings(ClassLimitsRefractorWeapon(ClassLimitsTestEvolution(), ClassLimitsTestStone())).Num(), 0);
		TestEqual(TEXT("a weapon with a crystal and a stone fits (2)"), Findings(ClassLimitsRefractorWeapon(ClassLimitsTestGem(), ClassLimitsTestStone())).Num(), 0);

		FCombatLoadout EvolvedAdapter;
		EvolvedAdapter.PrimarySlotType = EPrimarySlotType::Ring;
		EvolvedAdapter.PrimaryRing = ClassLimitsTestAdapter(ClassLimitsTestEvolution(), ClassLimitsTestStone());
		TestEqual(TEXT("an evolved adapter with a stone fits (4)"), Findings(EvolvedAdapter).Num(), 0);

		FCombatLoadout EvolutionAlone;
		EvolutionAlone.PrimarySlotType = EPrimarySlotType::Evolution;
		TestEqual(TEXT("an evolution alone fits (2)"), Findings(EvolutionAlone).Num(), 0);
		TestFalse(TEXT("no budget finding for one piece"), ClassLimitsHasBudgetFinding(Findings(EvolvedAdapter)));
	});

	It("fits a Generic's full set (4) and an evolved weapon with an adapter (5); the full set plus an evolution (6) is refused", [this]()
	{
		const auto Findings = [](const FCombatLoadout &Loadout) { return FLoadoutRules::CollectClassLimitFindings(Loadout, ECharacterClass::Generic); };
		TestEqual(TEXT("two weapons and an adapter: 1 + 1 + 2"), FLoadoutRules::NonAdapterCost(ClassLimitsGenericFullSet(), ECharacterClass::Generic), 2);
		TestFalse(TEXT("the full set fits"), ClassLimitsHasBudgetFinding(Findings(ClassLimitsGenericFullSet())));

		FCombatLoadout ExactFive;
		ExactFive.PrimarySlotType = EPrimarySlotType::Weapon;
		ExactFive.PrimaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestEvolution()); // 3
		ExactFive.RingLoadout.Add(ClassLimitsTestAdapter(ClassLimitsTestGem())); // 2: 5
		TestFalse(TEXT("an evolved weapon and an adapter: exactly 5 fits"), ClassLimitsHasBudgetFinding(Findings(ExactFive)));

		const TArray<FInvalidSlotFinding> Over = Findings(ClassLimitsGenericFullSet(ClassLimitsTestEvolution())); // 3 + 1 + 2
		TestTrue(TEXT("the full set with an evolved weapon (6) is over 5"), ClassLimitsHasBudgetFinding(Over));
		TestTrue(TEXT("... cleared by dropping the adapter entry first"), ClassLimitsClearsBy(Over, ELoadoutSlotType::RingOverflow));

		FCombatLoadout TwoEvolved;
		TwoEvolved.PrimarySlotType = EPrimarySlotType::Weapon;
		TwoEvolved.PrimaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestEvolution());
		TwoEvolved.SecondarySlotType = ESecondarySlotType::Weapon;
		TwoEvolved.SecondaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestEvolution()); // 3 + 3
		TestTrue(TEXT("two evolved weapons (6) are cleared by the secondary weapon"), ClassLimitsClearsBy(Findings(TwoEvolved), ELoadoutSlotType::SecondaryWeapon));
	});

	It("fits a Resonator's weapon and three adapters (5); a fourth (6) is refused and dropped", [this]()
	{
		FCombatLoadout Resonator;
		Resonator.PrimarySlotType = EPrimarySlotType::Weapon;
		Resonator.PrimaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestGem(), ClassLimitsTestStone()); // 2
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Resonator.RingLoadout.Add(ClassLimitsTestAdapter(ClassLimitsTestGem())); // 1 each: 5
		}
		TestFalse(TEXT("5 fits"), ClassLimitsHasBudgetFinding(FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator)));
		Resonator.RingLoadout.Add(ClassLimitsTestAdapter()); // 6
		const TArray<FInvalidSlotFinding> Findings = FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator);
		TestTrue(TEXT("6 is refused"), ClassLimitsHasBudgetFinding(Findings));
		TestTrue(TEXT("as RingOverflow, clearable"), ClassLimitsClearsBy(Findings, ELoadoutSlotType::RingOverflow));

		FCombatLoadout Evolved;
		Evolved.PrimarySlotType = EPrimarySlotType::Weapon;
		Evolved.PrimaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestEvolution()); // 4
		Evolved.RingLoadout.Add(ClassLimitsTestAdapter()); // 1: 5
		TestFalse(TEXT("an evolved weapon and one adapter: 5 fits"), ClassLimitsHasBudgetFinding(FLoadoutRules::CollectClassLimitFindings(Evolved, ECharacterClass::Resonator)));
	});

	It("caps a Resonator at 5 adapters: a sixth is over the cells and too many, one clear drops it", [this]()
	{
		FCombatLoadout Resonator;
		for (int32 Index = 0; Index < LoadoutConstants::MAX_RESONATOR_ADAPTERS; ++Index)
		{
			Resonator.RingLoadout.Add(ClassLimitsTestAdapter());
		}
		TestEqual(TEXT("5 adapters (5): no finding"), FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator).Num(), 0);
		Resonator.RingLoadout.Add(ClassLimitsTestAdapter());
		const TArray<FInvalidSlotFinding> Findings = FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator);
		TestTrue(TEXT("a 6th is over the cells"), ClassLimitsHasBudgetFinding(Findings));
		TestTrue(TEXT("... and too many"), Findings.ContainsByPredicate([](const FInvalidSlotFinding &F) { return F.Reason.Contains(TEXT("Too many adapters")); }));
		TestTrue(TEXT("... cleared as RingOverflow"), ClassLimitsClearsBy(Findings, ELoadoutSlotType::RingOverflow));
	});

	It("charges a primary weapon left with a None slot type, as the fight reads it (Q-303b)", [this]()
	{
		FCombatLoadout Resonator;
		Resonator.PrimarySlotType = EPrimarySlotType::None; // as AutoPopulateLoadout leaves it
		Resonator.PrimaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestGem());
		TestEqual(TEXT("the weapon is charged"), FLoadoutRules::NonAdapterCost(Resonator, ECharacterClass::Resonator),
				  LoadoutClassTable::Get(ECharacterClass::Resonator).WeaponCost);
		Resonator.RingLoadout.Add(ClassLimitsTestAdapter(ClassLimitsTestEvolution())); // 3: 5
		TestFalse(TEXT("5 fits"), ClassLimitsHasBudgetFinding(FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator)));
		Resonator.RingLoadout.Add(ClassLimitsTestAdapter()); // 1: 6
		TestTrue(TEXT("6 is refused"), ClassLimitsHasBudgetFinding(FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator)));
	});

	It("counts only the gear the fight reads for the class", [this]()
	{
		// A loadout authored for a Generic, worn by a Resonator: its secondary weapon isn't read, so it costs nothing.
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestEvolution(), ClassLimitsTestStone()); // 2 + 2
		Loadout.SecondarySlotType = ESecondarySlotType::Weapon;
		Loadout.SecondaryWeapon = ClassLimitsTestWeapon(ClassLimitsTestEvolution()); // ignored for a Resonator
		Loadout.RingLoadout.Add(ClassLimitsTestAdapter()); // 1: 5
		TestEqual(TEXT("the weapon only"), FLoadoutRules::NonAdapterCost(Loadout, ECharacterClass::Resonator),
				  LoadoutClassTable::Get(ECharacterClass::Resonator).WeaponCost + LoadoutConstants::LOADOUT_EVOLUTION_COST);
		TestFalse(TEXT("no budget finding"), ClassLimitsHasBudgetFinding(FLoadoutRules::CollectClassLimitFindings(Loadout, ECharacterClass::Resonator)));
	});

	It("words a Resonator's budget finding as the old check did", [this]()
	{
		FCombatLoadout Resonator;
		Resonator.PrimarySlotType = EPrimarySlotType::Evolution; // seat 2
		Resonator.RingLoadout.Add(ClassLimitsTestAdapter(ClassLimitsTestEvolution())); // 3
		Resonator.RingLoadout.Add(ClassLimitsTestAdapter(ClassLimitsTestEvolution())); // 3: 8
		const int32 AdapterCost = 2 * (LoadoutClassTable::Get(ECharacterClass::Resonator).AdapterCost + LoadoutConstants::LOADOUT_EVOLUTION_COST);
		const FString Expected = FString::Printf(TEXT("Loadout exceeds budget: primary (cost %d) + adapters (cost %d) = %d, max is %d"),
												 LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST, AdapterCost,
												 LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST + AdapterCost, LoadoutConstants::LOADOUT_TOTAL_BUDGET);
		const TArray<FInvalidSlotFinding> Findings = FLoadoutRules::CollectClassLimitFindings(Resonator, ECharacterClass::Resonator);
		TestTrue(TEXT("same words: ") + Expected, Findings.ContainsByPredicate([&Expected](const FInvalidSlotFinding &F) { return F.Reason == Expected; }));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
