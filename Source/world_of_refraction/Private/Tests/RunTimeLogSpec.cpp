#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Combat/TurnManager.h"
#include "GameFramework/Pawn.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 RUN_TIME_SPEC_SEED = 98;
}

BEGIN_DEFINE_SPEC(FRunTimeLogSpec, "WoR.Trial.RunTime", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UTrialRunSubsystem *Run = nullptr;
END_DEFINE_SPEC(FRunTimeLogSpec)

void FRunTimeLogSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world"), TestWorld->Create());
		Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
	});

	AfterEach([this]()
	{
		Run = nullptr;
		TestWorld.Reset();
	});

	It("writes a fight's line in minutes with its rank and turns", [this]()
	{
		TestEqual(TEXT("fight line"), UTrialRunSubsystem::GetFightTimeString(3, 102.4, 12, EEncounterRank::MiniBoss),
				  FString(TEXT("[RunTime] Fight 3 (MiniBoss): 1:42 over 12 turn(s)")));
	});

	It("writes the run's line: total, fights and their average, the time outside fights, wins and finds", [this]()
	{
		TestEqual(TEXT("run line"), UTrialRunSubsystem::GetRunTimeString(TEXT("Trial"), TEXT("boss beaten"), 1290.0, 9, 840.0, 9, 10),
				  FString(TEXT("[RunTime] Run of 'Trial' ended (boss beaten): 21:30 in all; 9 fight(s) took 14:00 (1:33 a fight), 7:30 outside fights ")
						  TEXT("(walking, menus, loads); 9 fight(s) won, 10 item(s) found")));
		TestTrue(TEXT("no fights: no average"), UTrialRunSubsystem::GetRunTimeString(TEXT("Trial"), TEXT("quit"), 60.0, 0, 0.0, 0, 0).Contains(TEXT("0 fight(s) took 0:00, 1:00 outside")));
	});

	It("adds each fight of an active run to the run's totals, and none outside a run", [this]()
	{
		if (!TestNotNull(TEXT("run subsystem"), Run)) return;
		Run->RecordFightTime(30.0, 4);
		TestEqual(TEXT("no run: nothing counted"), Run->GetRunFightsTimed(), 0);
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_TIME_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		Run->RecordFightTime(30.0, 4);
		Run->RecordFightTime(45.5, 6);
		TestEqual(TEXT("two fights"), Run->GetRunFightsTimed(), 2);
		TestEqual(TEXT("their seconds"), Run->GetRunFightSeconds(), 75.5);
		Run->RestoreRunStats(0, 0.0);
		TestEqual(TEXT("a new run starts at zero"), Run->GetRunFightsTimed(), 0);
	});

	It("S-102: a fight left before its end counts once, unfinished; a quit mid-fight counts it", [this]()
	{
		UTurnManager *Turns = TestWorld->GetSubsystem<UTurnManager>();
		AActor *Hero = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		AActor *Foe = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (!TestTrue(TEXT("setup"), Run && Turns && Hero && Foe)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_TIME_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		Turns->InitializeCombat({Hero}, {Foe});
		if (!TestTrue(TEXT("a fight is on"), Turns->IsCombatActive())) return;
		Turns->RecordUnfinishedFightTime();
		TestEqual(TEXT("counted as a fight"), Run->GetRunFightsTimed(), 1);
		Turns->RecordUnfinishedFightTime();
		Turns->EndCombat();
		TestEqual(TEXT("counted once"), Run->GetRunFightsTimed(), 1);

		Turns->InitializeCombat({Hero}, {Foe});
		TestTrue(TEXT("the second fight's clock runs"), Turns->IsFightClockOpen());
		Run->SettleRunAsQuit(false);  // FinishRun logs the totals, then resets them, so the clock shows it was counted
		TestTrue(TEXT("the fight is still on"), Turns->IsCombatActive());
		TestFalse(TEXT("the quit recorded the open fight"), Turns->IsFightClockOpen());
		TestFalse(TEXT("the run is over"), Run->IsRunActive());
	});

	It("S-103: a run keeps what a fight loaded, once each, until it ends; nothing outside a run", [this]()
	{
		if (!TestNotNull(TEXT("run subsystem"), Run)) return;
		UClass *PawnClass = APawn::StaticClass();
		Run->KeepForRun(PawnClass);
		TestEqual(TEXT("no run: nothing kept"), Run->GetRunKeptLoadCount(), 0);
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_TIME_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		Run->KeepForRun(PawnClass);
		Run->KeepForRun(PawnClass);
		Run->KeepForRun(nullptr);
		TestEqual(TEXT("kept once"), Run->GetRunKeptLoadCount(), 1);
		Run->SettleRunAsQuit(false);
		TestEqual(TEXT("the run's end lets it go"), Run->GetRunKeptLoadCount(), 0);
	});

	It("S-98 return summary: the header, each find, a cap with the rest counted, the payout", [this]()
	{
		FRunPayout Payout;
		Payout.HubGold = 40;
		Payout.GearEssence = 5;
		const FString Two = UTrialRunSubsystem::MakeReturnSummary(FText::FromString(TEXT("Trial")), FText::FromString(TEXT("boss beaten")), false,
																  {FText::FromString(TEXT("Found: Sword")), FText::FromString(TEXT("Found: Hood"))}, Payout).ToString();
		TestTrue(TEXT("header"), Two.StartsWith(TEXT("Back from Trial (boss beaten)\n2 finds:\nFound: Sword\nFound: Hood\nPaid: 40 ")));
		TestTrue(TEXT("essence paid"), Two.Contains(TEXT(", 5 ")));
		TArray<FText> Many;
		for (int32 Index = 0; Index < 12; ++Index)
		{
			Many.Add(FText::FromString(FString::Printf(TEXT("Found: %d"), Index)));
		}
		const FString Capped = UTrialRunSubsystem::MakeReturnSummary(FText::FromString(TEXT("Trial")), FText::FromString(TEXT("left early")), false, Many, FRunPayout()).ToString();
		TestTrue(TEXT("ten listed, two counted"), Capped.Contains(TEXT("Found: 9\nand 2 more")) && !Capped.Contains(TEXT("Found: 10")));
		TestFalse(TEXT("nothing paid: no payout line"), Capped.Contains(TEXT("Paid")));
	});

	It("S-98 return summary: a quit says its finds stay behind; the next run clears it", [this]()
	{
		if (!TestNotNull(TEXT("run subsystem"), Run)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_TIME_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		Run->RecordItemFound(FText::FromString(TEXT("Found: Sword")));
		AddExpectedError(TEXT("settled as a quit"), EAutomationExpectedErrorFlags::Contains, 1);
		Run->SettleRunAsQuit(/*bTravelIfAway=*/false);
		const FString Summary = Run->GetReturnSummary().ToString();
		TestTrue(TEXT("quit summary"), Summary.Contains(TEXT("(quit)")) && Summary.Contains(TEXT("finds stay behind")) && !Summary.Contains(TEXT("Sword")));
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_TIME_SPEC_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		TestTrue(TEXT("cleared when a run starts (here a loaded one)"), Run->GetReturnSummary().IsEmpty());
	});
}

#endif
