// D-219, D-221

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 RUN_END_LOADOUT_TEST_SEED = 508;
	constexpr int32 RUN_END_LOADOUT_PICKED_INDEX = 2;
	const FName RUN_END_LOADOUT_KEY(TEXT("RunEndLoadoutTester"));

	FWornGear MakeRunEndWorn(const FGuid &Weapon)
	{
		FWornGear Worn;
		Worn.Equipment.AddDefaulted_GetRef().GearID = Weapon;
		Worn.ActiveGearID = Weapon;
		return Worn;
	}
}

BEGIN_DEFINE_SPEC(FRunEndLoadoutSpec, "WoR.Run.EndLoadout", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	FWornGear HubWorn;
	FWornGear RunWorn;
	bool StartRunAndChangeGear();
END_DEFINE_SPEC(FRunEndLoadoutSpec)

bool FRunEndLoadoutSpec::StartRunAndChangeGear()
{
	if (!Pool)
	{
		return false;
	}
	HubWorn = MakeRunEndWorn(FGuid::NewGuid());
	RunWorn = MakeRunEndWorn(FGuid::NewGuid());
	Pool->SetWornGear(RUN_END_LOADOUT_KEY, HubWorn);
	if (!Pool->IsRunLayerActive())
	{
		Pool->BeginRunLayer();
	}
	Pool->SnapshotRunStartGear({RUN_END_LOADOUT_KEY});
	Pool->SetWornGear(RUN_END_LOADOUT_KEY, RunWorn);
	FWheelPick Pick;
	Pick.FieldAttackIndex = RUN_END_LOADOUT_PICKED_INDEX;
	Pick.bPicked = true;
	Pool->SetWheelPick(RUN_END_LOADOUT_KEY, Pick);
	RunWorn.WheelPick = Pick;
	return true;
}

void FRunEndLoadoutSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		TestWorld.Reset();
	});

	It("puts the run-start record back on a quit, the wheel pick included (D-219)", [this]()
	{
		if (!TestTrue(TEXT("run started"), StartRunAndChangeGear())) return;
		TestEqual(TEXT("one record kept at the start"), Pool->GetRunStartWornGear().Num(), 1);
		Pool->CloseRun(EPoolRunEnding::Quit);
		const FWornGear *After = Pool->GetWornGear(RUN_END_LOADOUT_KEY);
		if (!TestNotNull(TEXT("record"), After)) return;
		TestTrue(TEXT("the hub gear is back"), After->SameAs(HubWorn));
		TestFalse(TEXT("the run's pick is gone"), After->WheelPick.bPicked);
		TestFalse(TEXT("the layer is closed"), Pool->IsRunLayerActive());
		TestEqual(TEXT("the copy is spent"), Pool->GetRunStartWornGear().Num(), 0);
	});

	It("keeps the record as the run left it on an extract or a boss win", [this]()
	{
		if (!TestTrue(TEXT("run started"), StartRunAndChangeGear())) return;
		Pool->CloseRun(EPoolRunEnding::Kept);
		const FWornGear *After = Pool->GetWornGear(RUN_END_LOADOUT_KEY);
		TestTrue(TEXT("the run's gear and pick stay"), After && After->SameAs(RunWorn));
	});

	It("keeps the record as the run left it when the party runs out of wipes", [this]()
	{
		if (!TestTrue(TEXT("run started"), StartRunAndChangeGear())) return;
		Pool->CloseRun(EPoolRunEnding::Lost);
		const FWornGear *After = Pool->GetWornGear(RUN_END_LOADOUT_KEY);
		TestTrue(TEXT("the run's gear and pick stay"), After && After->SameAs(RunWorn));
	});

	It("S-25: a worn place naming a bought or run-only piece the run end dropped gets back its run-start piece, else empties", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const auto AddSword = [this]()
		{
			FWeaponInventoryEntry Sword;
			Sword.Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Sword.PersistentID = FGuid::NewGuid();
			Pool->AddWeaponToPool(Sword);
			return Sword.PersistentID;
		};
		const FGuid Starter = AddSword();
		const FName RecruitKey(TEXT("RunEndLoadoutRecruit"));
		Pool->SetWornGear(RUN_END_LOADOUT_KEY, MakeRunEndWorn(Starter));
		Pool->BeginRunLayer();
		Pool->SnapshotRunStartGear({RUN_END_LOADOUT_KEY});
		const FGuid Bought = AddSword();
		const FGuid Found = AddSword();
		TestTrue(TEXT("bought in the run"), Pool->MarkRunOnly(Bought) && Pool->MarkRunBought(Bought));
		TestTrue(TEXT("found in the run"), Pool->MarkRunOnly(Found) && Pool->MarkRunBought(Found));
		Pool->SetWornGear(RUN_END_LOADOUT_KEY, MakeRunEndWorn(Bought));
		Pool->SetWornGear(RecruitKey, MakeRunEndWorn(Found));

		Pool->CloseRun(EPoolRunEnding::Kept);
		const FWornGear *Hero = Pool->GetWornGear(RUN_END_LOADOUT_KEY);
		const FWornGear *Recruit = Pool->GetWornGear(RecruitKey);
		TestFalse(TEXT("the bought sword is gone"), Pool->FindWeaponInPool(Bought) != nullptr);
		TestTrue(TEXT("the hero wears its starter again, in hand"), Hero && Hero->GetEntry(WornGearLayout::PRIMARY_INDEX) &&
				 Hero->GetEntry(WornGearLayout::PRIMARY_INDEX)->GearID == Starter && Hero->ActiveGearID == Starter);
		TestTrue(TEXT("a character with no run-start record: the place is emptied"), Recruit && Recruit->GetPieceIDs().IsEmpty() &&
				 !Recruit->ActiveGearID.IsValid());
	});

	It("S-25: a run-start piece the run moved to another place is not put back twice", [this]()
	{
		if (!TestNotNull(TEXT("Pool"), Pool)) return;
		const auto AddSword = [this]()
		{
			FWeaponInventoryEntry Sword;
			Sword.Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Sword.PersistentID = FGuid::NewGuid();
			Pool->AddWeaponToPool(Sword);
			return Sword.PersistentID;
		};
		const FGuid Starter = AddSword();
		Pool->SetWornGear(RUN_END_LOADOUT_KEY, MakeRunEndWorn(Starter));
		Pool->BeginRunLayer();
		Pool->SnapshotRunStartGear({RUN_END_LOADOUT_KEY});
		const FGuid Bought = AddSword();
		TestTrue(TEXT("bought in the run"), Pool->MarkRunOnly(Bought) && Pool->MarkRunBought(Bought));
		FWornGear Moved = MakeRunEndWorn(Bought);
		Moved.Equipment.AddDefaulted_GetRef().GearID = Starter;
		Pool->SetWornGear(RUN_END_LOADOUT_KEY, Moved);

		Pool->CloseRun(EPoolRunEnding::Kept);
		const FWornGear *Hero = Pool->GetWornGear(RUN_END_LOADOUT_KEY);
		if (!TestNotNull(TEXT("record"), Hero)) return;
		TestEqual(TEXT("the starter is worn once"), Hero->GetPieceIDs().FilterByPredicate([&Starter](const FGuid &ID) { return ID == Starter; }).Num(), 1);
		TestFalse(TEXT("the bought sword's place is emptied"), Hero->GetEntry(WornGearLayout::PRIMARY_INDEX) &&
				  Hero->GetEntry(WornGearLayout::PRIMARY_INDEX)->GearID.IsValid());
	});

	It("settles a game closed mid-run as a quit: the run-start record comes back", [this]()
	{
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool) || !TestNotNull(TEXT("Run"), Run)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_END_LOADOUT_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		if (!TestTrue(TEXT("run started"), StartRunAndChangeGear())) return;
		Run->SettleRunAsQuit(/*bTravelIfAway=*/false);
		const FWornGear *After = Pool->GetWornGear(RUN_END_LOADOUT_KEY);
		TestTrue(TEXT("the hub gear is back"), After && After->SameAs(HubWorn));
	});

	It("saves the run-start record with the run and brings it back on a resume", [this]()
	{
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("Pool"), Pool) || !TestNotNull(TEXT("Run"), Run)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_END_LOADOUT_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		if (!TestTrue(TEXT("run started"), StartRunAndChangeGear())) return;
		const FSavedRun Saved = USaveSubsystem::CaptureRun(*Run, 0);
		TestEqual(TEXT("saved with the run"), Saved.RunStartWornGear.Num(), 1);
		USaveSubsystem::RestoreSavedRunLayer(Saved, *Pool);
		const FWornGear *Restored = Pool->GetRunStartWornGear().Find(RUN_END_LOADOUT_KEY);
		TestTrue(TEXT("the same hub record"), Restored && Restored->SameAs(HubWorn));
	});
}

#endif
