// D-006, D-048, D-094, D-159, Q-073

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Currency/CurrencyComponent.h"
#include "Player/WoRGameState.h"
#include "Player/WoRPlayerState.h"
#include "Trial/RunRewards.h"
#include "Trial/TrialData.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRTestWorld.h"

namespace
{
	constexpr int32 RUN_REWARDS_TEST_SEED = 7;
	constexpr float RUN_REWARDS_TEST_PASSIVE = 1.1f;
	constexpr int32 RUN_REWARDS_TEST_ODD_ESSENCE = 7;
	constexpr int32 RUN_REWARDS_TEST_HALF_OF_ODD_PAIR = 7;
}

BEGIN_DEFINE_SPEC(FRunRewardsSpec, "WoR.Trial.RunRewards", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UTrialRunSubsystem *Run = nullptr;
	UCurrencyComponent *Wallet = nullptr;
END_DEFINE_SPEC(FRunRewardsSpec)

void FRunRewardsSpec::Define()
{
	It("pays more for harder fights and harder trials", [this]()
	{
		TestTrue(TEXT("a boss pays more than a normal fight"),
				 RunRewards::WinRunPrisms(EEncounterRank::Boss, ETrialDifficulty::Medium) > RunRewards::WinRunPrisms(EEncounterRank::Normal, ETrialDifficulty::Medium));
		TestTrue(TEXT("Hard pays more than Easy"),
				 RunRewards::WinRunPrisms(EEncounterRank::Normal, ETrialDifficulty::Hard) > RunRewards::WinRunPrisms(EEncounterRank::Normal, ETrialDifficulty::Easy));
		TestTrue(TEXT("a mini-boss adds more essence than a normal fight"),
				 RunRewards::FightTally(EEncounterRank::MiniBoss).GearEssence > RunRewards::FightTally(EEncounterRank::Normal).GearEssence);
		TestTrue(TEXT("a chest adds more than a normal fight"), RunRewards::ChestTally().HubGold > RunRewards::FightTally(EEncounterRank::Normal).HubGold);
	});

	It("scales the tally at the end by difficulty, the boss bonus and the multiplier", [this]()
	{
		const FRunPayout Tally = RunRewards::FightTally(EEncounterRank::Boss);
		const FRunPayout Plain = RunRewards::ScalePayout(Tally, ETrialDifficulty::Medium, false, RunRewards::BASE_PAYOUT_MULTIPLIER);
		TestEqual(TEXT("Medium, no boss, x1: the tally"), Plain.HubGold, Tally.HubGold);
		TestTrue(TEXT("the boss beaten pays more"),
				 RunRewards::ScalePayout(Tally, ETrialDifficulty::Medium, true, RunRewards::BASE_PAYOUT_MULTIPLIER).HubGold > Plain.HubGold);
		TestTrue(TEXT("a passive's multiplier pays more"),
				 RunRewards::ScalePayout(Tally, ETrialDifficulty::Medium, false, RUN_REWARDS_TEST_PASSIVE).HubGold > Plain.HubGold);
		TestTrue(TEXT("Easy pays less"), RunRewards::ScalePayout(Tally, ETrialDifficulty::Easy, false, RunRewards::BASE_PAYOUT_MULTIPLIER).HubGold < Plain.HubGold);
	});

	It("S-38: leaving early pays half the Dormant Essence, floored once on the total", [this]()
	{
		FRunPayout Tally;
		Tally.GearEssence = RUN_REWARDS_TEST_ODD_ESSENCE;
		Tally.SkillEssence = RUN_REWARDS_TEST_ODD_ESSENCE;
		const FRunPayout Half = RunRewards::ScalePayout(Tally, ETrialDifficulty::Medium, false, RunRewards::LEAVE_EARLY_SHARE);
		TestEqual(TEXT("half of 7 + 7 is 7, not 3 + 3"), Half.GetDormantEssence(), RUN_REWARDS_TEST_HALF_OF_ODD_PAIR);
		TestEqual(TEXT("Skill floored on its own"), Half.SkillEssence, FMath::FloorToInt(RUN_REWARDS_TEST_ODD_ESSENCE * RunRewards::LEAVE_EARLY_SHARE));
		TestEqual(TEXT("Gear takes the rest"), Half.GearEssence, RUN_REWARDS_TEST_HALF_OF_ODD_PAIR - Half.SkillEssence);
	});

	Describe("in a run", [this]()
	{
		BeforeEach([this]()
		{
			TestWorld = MakeUnique<FWoRTestWorld>();
			TestTrue(TEXT("world"), TestWorld->Create());
			UWorld *World = TestWorld->GetWorld();
			AWoRGameState *GameState = World ? World->SpawnActor<AWoRGameState>() : nullptr;
			AWoRPlayerState *Player = World ? World->SpawnActor<AWoRPlayerState>() : nullptr;
			if (GameState && Player)
			{
				World->SetGameState(GameState);
				GameState->AddPlayerState(Player);
				Wallet = Player->GetWallet();
			}
			Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		});
		AfterEach([this]()
		{
			Run = nullptr;
			Wallet = nullptr;
			TestWorld.Reset();
		});

		It("pays run Prisms for a win at once and banks nothing until the run ends", [this]()
		{
			if (!TestTrue(TEXT("setup"), Run && Wallet))
			{
				return;
			}
			Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_REWARDS_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
			const int32 HubBefore = Wallet->GetBalance(ECurrencyType::Prisms);
			Run->RecordFightReward(TestWorld->GetWorld(), EEncounterRank::Normal);
			TestEqual(TEXT("run Prisms at once"), Wallet->GetBalance(ECurrencyType::Gold),
					  RunRewards::WinRunPrisms(EEncounterRank::Normal, ETrialDifficulty::Medium));
			TestEqual(TEXT("no hub Gold mid-run"), Wallet->GetBalance(ECurrencyType::Prisms), HubBefore);
			TestFalse(TEXT("the tally grew"), Run->GetRunTally().IsEmpty());

			const FRunPayout Payout = Run->GetRunEndPayout();
			TestEqual(TEXT("paid to the one player"), Run->PayRunEnd(TestWorld->GetWorld()), 1);
			TestEqual(TEXT("hub Gold at the end"), Wallet->GetBalance(ECurrencyType::Prisms), HubBefore + Payout.HubGold);
			TestEqual(TEXT("Dormant Essence at the end (B-550)"), Wallet->GetBalance(ECurrencyType::GearEssence), Payout.GetDormantEssence());
			TestTrue(TEXT("hub Gold buys in the hub afterwards"), Wallet->CanAfford(ECurrencyType::Prisms, Payout.HubGold));
			TestEqual(TEXT("paid once"), Run->PayRunEnd(TestWorld->GetWorld()), 0);
		});

		It("pays the tally when the run ends in a loss too (D-006: win or lose)", [this]()
		{
			if (!TestTrue(TEXT("setup"), Run && Wallet))
			{
				return;
			}
			Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), RUN_REWARDS_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
			Run->RecordFightReward(TestWorld->GetWorld(), EEncounterRank::MiniBoss);
			const FRunPayout Payout = Run->GetRunEndPayout();
			TestEqual(TEXT("the losing run's end pays"), Run->PayRunEnd(TestWorld->GetWorld()), 1);
			TestEqual(TEXT("its hub Gold"), Wallet->GetBalance(ECurrencyType::Prisms), Payout.HubGold);
		});

		It("pays nothing for a fight outside a run", [this]()
		{
			if (!TestTrue(TEXT("setup"), Run && Wallet))
			{
				return;
			}
			Run->RecordFightReward(TestWorld->GetWorld(), EEncounterRank::Boss);
			TestEqual(TEXT("no run Prisms"), Wallet->GetBalance(ECurrencyType::Gold), 0);
			TestTrue(TEXT("no tally"), Run->GetRunTally().IsEmpty());
		});
	});
}

#endif
