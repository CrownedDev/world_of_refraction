// S-91 (Q-S79): how long the trial Fire Lord fight runs, on its real data and phases

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Modules/ModuleManager.h"
#include "Balance/BalanceArchetypes.h"
#include "Balance/BalanceSimRunner.h"
#include "Character/CharacterData.h"
#include "Combat/Boss/BossData.h"

namespace
{
	constexpr int32 FIRE_LORD_FIGHTS = 10;
	constexpr int32 FIRE_LORD_BASE_SEED = 29400;
	const TCHAR *FIRE_LORD_SKIP_MESSAGE = TEXT("SKIPPED: the Fire Lord sim runs only with -WoRBalance=<preset> (WOR_BALANCE=quick; D-140)");
}

BEGIN_DEFINE_SPEC(FBalanceFireLordSpec, "WoR.Balance.Sim.FireLord",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FBalanceFireLordSpec)

void FBalanceFireLordSpec::Define()
{
	It("plays the trial Fire Lord against three F-tier Generics on Easy and reports turns and wins", [this]()
	{
		FString Preset;
		if (!FParse::Value(FCommandLine::Get(), TEXT("WoRBalance="), Preset))
		{
			AddWarning(FIRE_LORD_SKIP_MESSAGE);
			return;
		}
		const FBalanceMatchup Matchup = BalanceArchetypes::FireLordMatchup();
		const UCharacterData *FireLord = LoadObject<UCharacterData>(nullptr, *Matchup.EnemyAsset);
		if (!TestNotNull(TEXT("the Fire Lord's data loads"), FireLord)) return;
		FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().SearchAllAssets(/*bSynchronousSearch=*/true);  // FindFor reads the registry; a headless run has not scanned it (the runner scans too)
		const UBossData *Boss = UBossData::FindFor(FireLord);
		TestNotNull(TEXT("the Fire Lord has boss data"), Boss);
		AddInfo(FString::Printf(TEXT("Fire Lord MaxHealth %d; %s"), FireLord->MaxHealth, Boss ? *Boss->GetBossDataString() : TEXT("no boss data")));

		FBalanceSimRunner Runner;
		if (!TestTrue(TEXT("runner started"), Runner.Begin())) return;
		const TArray<FBalanceFightRecord> Records = Runner.RunMatchup(Matchup, FIRE_LORD_FIGHTS, FIRE_LORD_BASE_SEED);
		int32 Wins = 0;
		int32 Turns = 0;
		int32 Rounds = 0;
		for (const FBalanceFightRecord &Record : Records)
		{
			AddInfo(FString::Printf(TEXT("%s, spells %d"), *Record.ToString(), Record.SpellCasts));
			TestNotEqual(*Record.ToString(), Record.Outcome, EBalanceFightOutcome::Stalled);
			Wins += Record.Outcome == EBalanceFightOutcome::PartyWon ? 1 : 0;
			Turns += Record.Turns;
			Rounds += Record.Rounds;
		}
		const float Fights = FMath::Max(1, Records.Num());
		AddInfo(FString::Printf(TEXT("Fire Lord: party won %d of %d; mean turns %.1f, mean rounds %.1f"), Wins, Records.Num(), Turns / Fights,
								Rounds / Fights));
		Runner.End();
	});
}

#endif
