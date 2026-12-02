// D-219, D-221

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 TIER_DROP_TEST_SEED = 510;
	const FName TIER_DROP_KEY(TEXT("TierDropTester"));
	constexpr EItemTier TIER_DROP_START = EItemTier::S_Tier;
	constexpr EItemTier TIER_DROP_AFTER = EItemTier::C_Tier;
	constexpr EItemTier TIER_DROP_LOW_START = EItemTier::D_Tier;
	constexpr EItemTier TIER_DROP_APPAREL_START = EItemTier::A_Tier;
	constexpr EItemTier TIER_DROP_APPAREL_AFTER = EItemTier::D_Tier;
}

BEGIN_DEFINE_SPEC(FRunTierDropSpec, "WoR.Run.TierDrop", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UWeaponData *Sword = nullptr;
	FGuid WornID;
	FGuid SpareID;
	FGuid ApparelID;

	FGuid AddWeapon(EItemTier Tier)
	{
		FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		Entry.PersistentID = FGuid::NewGuid();
		Entry.Tier = Tier;
		Pool->UpdateWeapon(Entry);
		Pool->SetGearOwner(Entry.PersistentID, TIER_DROP_KEY);
		return Entry.PersistentID;
	}

	void Wear(const FGuid &Weapon)
	{
		FWornGear Worn;
		Worn.Equipment.AddDefaulted_GetRef().GearID = Weapon;
		Worn.ActiveGearID = Weapon;
		Worn.Apparel.Add(ApparelID);
		Pool->SetWornGear(TIER_DROP_KEY, Worn);
	}

	void StartRun(EItemTier WornTier = TIER_DROP_START)
	{
		WornID = AddWeapon(WornTier);
		SpareID = AddWeapon(TIER_DROP_START);
		FApparelEntry Apparel;
		Apparel.Tier = TIER_DROP_APPAREL_START;
		ApparelID = Pool->AddApparelToPool(Apparel, TIER_DROP_KEY);
		Wear(WornID);
		if (!Pool->IsRunLayerActive())
		{
			Pool->BeginRunLayer();
		}
		Pool->SnapshotRunStartGear({TIER_DROP_KEY});
		Pool->TakeOnRun(WornID);
	}

	EItemTier TierOf(const FGuid &ID) const
	{
		const FWeaponInventoryEntry *Weapon = Pool->FindWeaponInPool(ID);
		const FApparelEntry *Apparel = Weapon ? nullptr : Pool->FindApparelInPool(ID);
		return Weapon ? Weapon->Tier : Apparel ? Apparel->Tier : EItemTier::F_Tier;
	}
END_DEFINE_SPEC(FRunTierDropSpec)

void FRunTierDropSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		Sword = NewObject<UWeaponData>(GetTransientPackage());
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		Sword = nullptr;
		TestWorld.Reset();
	});

	It("drops each worn piece 3 tiers when the party runs out of wipes, and leaves unworn pieces as they are", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		StartRun();
		Pool->CloseRun(EPoolRunEnding::Lost);
		TestEqual(TEXT("the worn sword: S to C"), TierOf(WornID), TIER_DROP_AFTER);
		TestEqual(TEXT("the apparel: A to D"), TierOf(ApparelID), TIER_DROP_APPAREL_AFTER);
		TestEqual(TEXT("the spare at home keeps S"), TierOf(SpareID), TIER_DROP_START);
	});

	It("never drops a piece below F", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		StartRun(TIER_DROP_LOW_START);
		Pool->CloseRun(EPoolRunEnding::Lost);
		TestEqual(TEXT("D stops at F"), TierOf(WornID), EItemTier::F_Tier);
	});

	It("costs nothing on an extract or a boss win", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		StartRun();
		Pool->CloseRun(EPoolRunEnding::Kept);
		TestEqual(TEXT("the worn sword keeps S"), TierOf(WornID), TIER_DROP_START);
		TestEqual(TEXT("the apparel keeps A"), TierOf(ApparelID), TIER_DROP_APPAREL_START);
	});

	It("S-54 (D-300): drops nothing on a quit and puts the hub gear back", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		StartRun();
		Pool->TakeOnRun(SpareID);
		Wear(SpareID);
		Pool->CloseRun(EPoolRunEnding::Quit);
		TestEqual(TEXT("the sword worn at the quit keeps S"), TierOf(SpareID), TIER_DROP_START);
		TestEqual(TEXT("the sword worn at the run start keeps S"), TierOf(WornID), TIER_DROP_START);
		TestEqual(TEXT("the apparel keeps A"), TierOf(ApparelID), TIER_DROP_APPAREL_START);
		const FWornGear *After = Pool->GetWornGear(TIER_DROP_KEY);
		TestTrue(TEXT("the hub record is back"), After && After->ActiveGearID == WornID);
	});

	It("S-54 (D-300): drops nothing when a game closed mid-run is settled", [this]()
	{
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool) || !TestNotNull(TEXT("Run"), Run)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), TIER_DROP_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		StartRun();
		Run->SettleRunAsQuit(/*bTravelIfAway=*/false);
		TestEqual(TEXT("keeps S"), TierOf(WornID), TIER_DROP_START);
		Run->SettleRunAsQuit(/*bTravelIfAway=*/false);
		TestEqual(TEXT("still S after a second settle"), TierOf(WornID), TIER_DROP_START);
	});
}

#endif
