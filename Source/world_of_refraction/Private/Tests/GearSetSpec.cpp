// GearSetSpec.cpp
// B-655 (Q-655): a pair or a sword and shield that leaves a loadout together stays one piece in the inventory
// (UPoolSubsystem::RecordLeftSets / LinkGearSet). A hand worn again, sold, dismantled or given leaves its set; the sets
// are saved (FSavedPool::GearSets).

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/FCombatLoadout.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"

namespace
{
	const FName GEAR_SET_TEST_RECEIVER(TEXT("GearSetTest_Receiver"));
}

BEGIN_DEFINE_SPEC(FGearSetSpec, "WoR.Loadout.GearSet", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	FGuid Sword;
	FGuid Shield;

	FGuid AddWeapon(UPoolSubsystem &Into)
	{
		FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(NewObject<UWeaponData>(GetTransientPackage()));
		Entry.PersistentID = FGuid::NewGuid();
		Into.AddWeaponToPool(Entry);
		return Entry.PersistentID;
	}

	/** A loadout whose primary holds MainHand with OffHand (invalid: alone). */
	static FCombatLoadout Wearing(const FGuid &MainHand, const FGuid &OffHand = FGuid())
	{
		FCombatLoadout Loadout;
		FLoadoutSlot &Slot = Loadout.Slots.AddDefaulted_GetRef();
		Slot.GearID = MainHand;
		Slot.OffHandID = OffHand;
		return Loadout;
	}
END_DEFINE_SPEC(FGearSetSpec)

void FGearSetSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		if (Pool)
		{
			Sword = AddWeapon(*Pool);
			Shield = AddWeapon(*Pool);
		}
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		TestWorld.Reset();
	});

	It("keeps a set taken off as one piece, each hand naming the other", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		Pool->RecordLeftSets(Wearing(Sword, Shield), FCombatLoadout());
		TestTrue(TEXT("the sword leads the set"), Pool->IsSetMainHand(Sword) && !Pool->IsSetMainHand(Shield));
		TestTrue(TEXT("each hand names the other"), Pool->GetSetPartner(Sword) == Shield && Pool->GetSetPartner(Shield) == Sword);
		TestTrue(TEXT("both items stay as they are"), Pool->FindWeaponInPool(Sword) && Pool->FindWeaponInPool(Shield));
	});

	It("makes no set from a piece alone, or when one hand stays worn", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		Pool->RecordLeftSets(Wearing(Sword), FCombatLoadout());
		TestTrue(TEXT("a piece alone: no set"), Pool->GetGearSets().IsEmpty());
		Pool->RecordLeftSets(Wearing(Sword, Shield), Wearing(Sword));
		TestTrue(TEXT("the shield left, the sword stayed: no set"), Pool->GetGearSets().IsEmpty());
	});

	It("ends the set when a hand is worn again, sold or dismantled, or given", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		Pool->RecordLeftSets(Wearing(Sword, Shield), FCombatLoadout());
		Pool->RecordLeftSets(FCombatLoadout(), Wearing(Shield));
		TestFalse(TEXT("the shield worn on its own: no set"), Pool->GetSetPartner(Sword).IsValid());

		Pool->LinkGearSet(Sword, Shield);
		TestTrue(TEXT("Break down's split ends it"), Pool->BreakGearSet(Shield) && Pool->GetGearSets().IsEmpty());

		Pool->LinkGearSet(Sword, Shield);
		Pool->RemoveGear(Shield);
		TestFalse(TEXT("a dismantled or sold hand ends it first"), Pool->IsSetMainHand(Sword));

		const FGuid Other = AddWeapon(*Pool);
		Pool->LinkGearSet(Sword, Other);
		Pool->GiveGear(Other, GEAR_SET_TEST_RECEIVER);
		TestTrue(TEXT("a hand given away ends it"), Pool->GetGearSets().IsEmpty());
	});

	It("saves the sets and restores them (D-059)", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		Pool->LinkGearSet(Sword, Shield);
		const FSavedPool Saved = USaveSubsystem::CapturePool(*Pool);
		TestEqual(TEXT("one set saved"), Saved.GearSets.Num(), 1);

		FWoRTestWorld After;
		if (!TestTrue(TEXT("second world"), After.Create())) return;
		UPoolSubsystem *Loaded = After.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("second pool"), Loaded)) return;
		USaveSubsystem::RestorePool(Saved, *Loaded);
		TestTrue(TEXT("the set is back"), Loaded->GetSetPartner(Sword) == Shield);

		FSavedPool Broken = Saved;
		Broken.GearSets[0].OffHand = FGuid::NewGuid(); // a hand that is gone
		FWoRTestWorld Third;
		if (!TestTrue(TEXT("third world"), Third.Create())) return;
		UPoolSubsystem *Pruned = Third.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("third pool"), Pruned)) return;
		USaveSubsystem::RestorePool(Broken, *Pruned);
		TestTrue(TEXT("a set whose hand is gone is left out"), Pruned->GetGearSets().IsEmpty());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
