#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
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
}

#endif
