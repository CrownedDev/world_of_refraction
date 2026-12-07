// D-155, Q-155, D-160
// OBSOLETE rules until they are deleted after PIE.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Party/PartySessionSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Save/WoRSaveGame.h"
#include "Trial/DefeatRules.h"
#include "Trial/PrismDropPickup.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"
#include "Player/WoRGameState.h"
#include "Player/WoRPlayerState.h"

namespace
{
	constexpr int32 DEFEAT_TEST_SEED = 11;
	constexpr int32 DEFEAT_RICH_MEMBER_MIND = 3;
	constexpr int32 DEFEAT_POOR_MEMBER_BODY = 1;
	constexpr int32 DEFEAT_BELOW_LIMIT_WIPES = DefeatRules::MAX_WIPES_PER_RUN - 1;
	constexpr int32 DEFEAT_BELOW_LIMIT_BOSS_LOSSES = DefeatRules::MAX_MAIN_BOSS_LOSSES_PER_RUN - 1;
	const FName DEFEAT_TEST_REST_SPOT(TEXT("RestSpotA"));
	const FName DEFEAT_RICH_KEY(TEXT("DefeatRich"));
	const FName DEFEAT_POOR_KEY(TEXT("DefeatPoor"));
	constexpr int32 DEFEAT_RUN_PRISMS = 40;
	constexpr int32 DEFEAT_LATER_PRISMS = 15;
	const FName DEFEAT_TEAM_A(TEXT("DefeatTeamA"));
	const FVector DEFEAT_FALL_SPOT(1200.0f, -300.0f, 90.0f);
	const FVector DEFEAT_LATER_FALL_SPOT(-800.0f, 450.0f, 90.0f);
	constexpr float DEFEAT_SPOT_TOLERANCE = 1.0f;
	constexpr double DEFEAT_PILE_MIN_REACH = 100.0;
	const FVector DEFEAT_NEAR_PILE(300.0, 0.0, 0.0);
	const FVector DEFEAT_FAR_FROM_PILE(2000.0, 0.0, 0.0);
	constexpr int32 DEFEAT_LEAVER_DROP = 11;
	constexpr int32 DEFEAT_LEAVER_SHARE = 5;
	constexpr int32 DEFEAT_LEAVER_HOST_SHARE = 6;
	constexpr int32 DEFEAT_STAYING_PLAYERS = 2;
}

BEGIN_DEFINE_SPEC(FDefeatSpec, "WoR.Trial.Defeat", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UTrialRunSubsystem *Run = nullptr;

	UCurrencyComponent *MakeWallet(int32 RunPrisms)
	{
		AActor *Holder = TestWorld->GetWorld() ? TestWorld->GetWorld()->SpawnActor<AActor>() : nullptr;
		if (!Holder)
		{
			return nullptr;
		}
		UCurrencyComponent *Wallet = NewObject<UCurrencyComponent>(Holder);
		Holder->AddInstanceComponent(Wallet);
		Wallet->RegisterComponent();
		Wallet->Add(ECurrencyType::Gold, RunPrisms);
		return Wallet;
	}
END_DEFINE_SPEC(FDefeatSpec)

void FDefeatSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("test world created"), TestWorld->Create());
		Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (Run)
		{
			Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), DEFEAT_TEST_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
			Run->AddRunEarnedLevels(DEFEAT_RICH_KEY, EWorldPillar::Mind, DEFEAT_RICH_MEMBER_MIND);
			Run->AddRunEarnedLevels(DEFEAT_POOR_KEY, EWorldPillar::Body, DEFEAT_POOR_MEMBER_BODY);
		}
		if (UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>())
		{
			PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>());
		}
	});

	AfterEach([this]()
	{
		Run = nullptr;
		TestWorld.Reset();
	});

	It("sets the points a wipe costs by the enemy's rank: 1 normal, 2 mini-boss, 0 main boss", [this]()
	{
		// D-155
		TestEqual(TEXT("normal"), DefeatRules::GetPointsLost(EEncounterRank::Normal), 1);
		TestEqual(TEXT("elite counts as normal"), DefeatRules::GetPointsLost(EEncounterRank::Elite), 1);
		TestEqual(TEXT("mini-boss"), DefeatRules::GetPointsLost(EEncounterRank::MiniBoss), 2);
		TestEqual(TEXT("main boss"), DefeatRules::GetPointsLost(EEncounterRank::Boss), 0);
	});

	It("ends the run at the 5th wipe or the 3rd main-boss loss, not before", [this]()
	{
		TestFalse(TEXT("4 wipes"), DefeatRules::RunEnds(DEFEAT_BELOW_LIMIT_WIPES, 0));
		TestTrue(TEXT("5 wipes"), DefeatRules::RunEnds(DefeatRules::MAX_WIPES_PER_RUN, 0));
		TestFalse(TEXT("2 boss losses"), DefeatRules::RunEnds(DEFEAT_BELOW_LIMIT_BOSS_LOSSES, DEFEAT_BELOW_LIMIT_BOSS_LOSSES));
		TestTrue(TEXT("3 boss losses"), DefeatRules::RunEnds(DefeatRules::MAX_MAIN_BOSS_LOSSES_PER_RUN, DefeatRules::MAX_MAIN_BOSS_LOSSES_PER_RUN));
	});

	It("takes the point from the pillar with the most run points, a tie going Mind, Body, Spirit", [this]()
	{
		EWorldPillar Pillar = EWorldPillar::Spirit;
		TestFalse(TEXT("no points, none taken"), DefeatRules::PickPillarToLose(0, 0, 0, Pillar));
		TestTrue(TEXT("Body is most"), DefeatRules::PickPillarToLose(1, 3, 2, Pillar) && Pillar == EWorldPillar::Body);
		TestTrue(TEXT("Spirit is most"), DefeatRules::PickPillarToLose(1, 1, 2, Pillar) && Pillar == EWorldPillar::Spirit);
		TestTrue(TEXT("a three-way tie: Mind"), DefeatRules::PickPillarToLose(2, 2, 2, Pillar) && Pillar == EWorldPillar::Mind);
		TestTrue(TEXT("Body and Spirit tie: Body"), DefeatRules::PickPillarToLose(0, 2, 2, Pillar) && Pillar == EWorldPillar::Body);
	});

	// D-237, D-160
	It("a wipe at any rank takes two run points from each member while it has any, and counts the wipe (D-237)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		TArray<int32> Taken;
		for (const EEncounterRank Rank : {EEncounterRank::Normal, EEncounterRank::MiniBoss, EEncounterRank::Boss})
		{
			Taken.Add(WoRDefeat::ApplyWipe(TestWorld->GetWorld(), Rank, {DEFEAT_RICH_KEY, DEFEAT_POOR_KEY}).PointsTaken);
		}
		TestEqual(TEXT("first wipe: two from the rich, the poor's last one"), Taken[0], DefeatRules::WIPE_POINTS_LOST + DEFEAT_POOR_MEMBER_BODY);
		TestEqual(TEXT("second wipe: the rich member's last"), Taken[1], DEFEAT_RICH_MEMBER_MIND - DefeatRules::WIPE_POINTS_LOST);
		TestEqual(TEXT("third wipe: nothing left to take"), Taken[2], 0);
		TestEqual(TEXT("never below the base"), Run->GetRunEarnedLevels(DEFEAT_RICH_KEY, EWorldPillar::Mind), 0);
		TestEqual(TEXT("the poor member too"), Run->GetRunEarnedLevels(DEFEAT_POOR_KEY, EWorldPillar::Body), 0);
		TestEqual(TEXT("three wipes"), Run->GetRunWipes(), 3);
		TestEqual(TEXT("one boss loss"), Run->GetRunMainBossLosses(), 1);
	});

	It("splits a leaver's share equally, the remainder to the host (B-428, Q-428)", [this]()
	{
		TestEqual(TEXT("a player's share"), WoRDefeat::LeaverDropShare(DEFEAT_LEAVER_DROP, DEFEAT_STAYING_PLAYERS, false), DEFEAT_LEAVER_SHARE);
		TestEqual(TEXT("the host's share"), WoRDefeat::LeaverDropShare(DEFEAT_LEAVER_DROP, DEFEAT_STAYING_PLAYERS, true), DEFEAT_LEAVER_HOST_SHARE);
		TestEqual(TEXT("nobody left"), WoRDefeat::LeaverDropShare(DEFEAT_LEAVER_DROP, 0, true), 0);
	});

	It("hands a leaver's dropped Prisms to the players still in the run and removes the drop (B-428, Q-428)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		UWorld *World = TestWorld->GetWorld();
		AWoRGameState *GameState = World->SpawnActor<AWoRGameState>();
		TArray<AWoRPlayerState *> Players;
		for (int32 Index = 0; Index <= DEFEAT_STAYING_PLAYERS; ++Index)
		{
			Players.Add(World->SpawnActor<AWoRPlayerState>());
		}
		if (!TestTrue(TEXT("game state and players"), GameState && !Players.Contains(nullptr))) return;
		World->SetGameState(GameState);
		for (int32 Index = 0; Index < Players.Num(); ++Index)
		{
			Players[Index]->SetPlayerId(Index + 1);
			GameState->AddPlayerState(Players[Index]);
		}
		AWoRPlayerState *Leaver = Players.Last();
		Run->DropPrismsForPlayer(WoRDefeat::PlayerDropKey(Leaver), DEFEAT_LEAVER_DROP);

		TestEqual(TEXT("all of it handed out"), WoRDefeat::SplitLeaverDrop(World, Leaver), DEFEAT_LEAVER_DROP);
		TestEqual(TEXT("the first player takes the remainder (no local host headless)"),
				  Players[0]->GetWallet()->GetBalance(ECurrencyType::Gold), DEFEAT_LEAVER_HOST_SHARE);
		TestEqual(TEXT("the other an equal share"), Players[1]->GetWallet()->GetBalance(ECurrencyType::Gold), DEFEAT_LEAVER_SHARE);
		TestEqual(TEXT("the leaver gets none"), Leaver->GetWallet()->GetBalance(ECurrencyType::Gold), 0);
		TestEqual(TEXT("the drop is gone"), Run->GetDroppedPrismsForPlayer(WoRDefeat::PlayerDropKey(Leaver)), 0);
	});

	It("places one pickup at the fall spot holding the whole balance (B-362c)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		UCurrencyComponent *Wallet = MakeWallet(DEFEAT_RUN_PRISMS);
		if (!TestNotNull(TEXT("Wallet"), Wallet)) return;
		Run->SetPendingEncounterSources({DEFEAT_TEAM_A});
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		int32 LostForGood = INDEX_NONE;
		TestEqual(TEXT("all of it dropped"), WoRDefeat::DropPrisms(*Run, Wallet, LostForGood), DEFEAT_RUN_PRISMS);
		TestEqual(TEXT("nothing earlier lost"), LostForGood, 0);
		TestEqual(TEXT("the wallet is empty"), Wallet->GetBalance(ECurrencyType::Gold), 0);
		FVector Spot;
		TestTrue(TEXT("the drop has a spot"), Run->GetDropSpot(Spot));
		TestTrue(TEXT("where the party stood"), Spot.Equals(DEFEAT_FALL_SPOT, DEFEAT_SPOT_TOLERANCE));
		const APrismDropPickup *Pickup = APrismDropPickup::PlaceForRun(TestWorld->GetWorld(), *Run);
		if (!TestNotNull(TEXT("a pickup placed"), Pickup)) return;
		TestTrue(TEXT("at the fall spot"), Pickup->GetActorLocation().Equals(DEFEAT_FALL_SPOT, DEFEAT_SPOT_TOLERANCE));
		TestEqual(TEXT("one pickup"), APrismDropPickup::CountIn(TestWorld->GetWorld()), 1);
		TestEqual(TEXT("a win recovers nothing now"), Run->GetDroppedPrisms(), DEFEAT_RUN_PRISMS);
	});

	It("reaches past the small pile and holds back a fight near it (S-85, Q-S85)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		UCurrencyComponent *Wallet = MakeWallet(DEFEAT_RUN_PRISMS);
		if (!TestNotNull(TEXT("Wallet"), Wallet)) return;
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		int32 LostForGood = 0;
		WoRDefeat::DropPrisms(*Run, Wallet, LostForGood);
		const APrismDropPickup *Pickup = APrismDropPickup::PlaceForRun(TestWorld->GetWorld(), *Run);
		if (!TestNotNull(TEXT("a pickup placed"), Pickup)) return;
		const UBoxComponent *Trigger = Pickup->FindComponentByClass<UBoxComponent>();
		if (!TestNotNull(TEXT("a trigger"), Trigger)) return;
		TestTrue(TEXT("the trigger keeps its full reach"),
				 Trigger->GetScaledBoxExtent().X >= DEFEAT_PILE_MIN_REACH && Trigger->GetScaledBoxExtent().Y >= DEFEAT_PILE_MIN_REACH);
		const AActor *Near = TestWorld->GetWorld()->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(), FTransform(DEFEAT_FALL_SPOT + DEFEAT_NEAR_PILE));
		const AActor *Far = TestWorld->GetWorld()->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(), FTransform(DEFEAT_FALL_SPOT + DEFEAT_FAR_FROM_PILE));
		TestTrue(TEXT("no fight starts beside the pile"), APrismDropPickup::HoldsBackFight(Near));
		TestFalse(TEXT("fights start as usual away from it"), APrismDropPickup::HoldsBackFight(Far));
	});

	It("gives the drop back once when the pickup is taken (B-362c)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		UCurrencyComponent *Wallet = MakeWallet(DEFEAT_RUN_PRISMS);
		if (!TestNotNull(TEXT("Wallet"), Wallet)) return;
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		int32 LostForGood = 0;
		WoRDefeat::DropPrisms(*Run, Wallet, LostForGood);
		TestEqual(TEXT("no wallet, nothing taken"), WoRDefeat::PickUpDrop(*Run, nullptr), 0);
		TestEqual(TEXT("the drop waits"), Run->GetDroppedPrisms(), DEFEAT_RUN_PRISMS);
		TestEqual(TEXT("picked up whole"), WoRDefeat::PickUpDrop(*Run, Wallet), DEFEAT_RUN_PRISMS);
		TestEqual(TEXT("back in the wallet"), Wallet->GetBalance(ECurrencyType::Gold), DEFEAT_RUN_PRISMS);
		TestEqual(TEXT("the drop is gone"), Run->GetDroppedPrisms(), 0);
		TestEqual(TEXT("only once"), WoRDefeat::PickUpDrop(*Run, Wallet), 0);
		TestNull(TEXT("no pickup placed for an empty drop"), APrismDropPickup::PlaceForRun(TestWorld->GetWorld(), *Run));
	});

	It("removes the earlier pickup on a second wipe, a boss loss dropping the same way (B-362c)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		UCurrencyComponent *Wallet = MakeWallet(DEFEAT_RUN_PRISMS);
		if (!TestNotNull(TEXT("Wallet"), Wallet)) return;
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		int32 LostForGood = 0;
		WoRDefeat::DropPrisms(*Run, Wallet, LostForGood);
		APrismDropPickup::PlaceForRun(TestWorld->GetWorld(), *Run);
		Wallet->Add(ECurrencyType::Gold, DEFEAT_LATER_PRISMS);
		Run->SetPendingFightSpot(DEFEAT_LATER_FALL_SPOT);
		Run->RecordWipe(EEncounterRank::Boss);
		TestEqual(TEXT("the boss fight takes the new balance"), WoRDefeat::DropPrisms(*Run, Wallet, LostForGood), DEFEAT_LATER_PRISMS);
		TestEqual(TEXT("the first drop is lost for good"), LostForGood, DEFEAT_RUN_PRISMS);
		const APrismDropPickup *Pickup = APrismDropPickup::PlaceForRun(TestWorld->GetWorld(), *Run);
		if (!TestNotNull(TEXT("a pickup placed"), Pickup)) return;
		TestEqual(TEXT("only the newest pickup"), APrismDropPickup::CountIn(TestWorld->GetWorld()), 1);
		TestTrue(TEXT("at the newer spot"), Pickup->GetActorLocation().Equals(DEFEAT_LATER_FALL_SPOT, DEFEAT_SPOT_TOLERANCE));
		TestEqual(TEXT("holding the newer balance"), WoRDefeat::PickUpDrop(*Run, Wallet), DEFEAT_LATER_PRISMS);
	});

	It("drops and gives back a fight with no map team and no map spot (B-362c)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		UCurrencyComponent *Wallet = MakeWallet(DEFEAT_RUN_PRISMS);
		if (!TestNotNull(TEXT("Wallet"), Wallet)) return;
		Run->SetPendingEncounterSources({});
		FVector Spot;
		TestFalse(TEXT("no fight spot recorded"), Run->GetPendingFightSpot(Spot));
		int32 LostForGood = 0;
		TestEqual(TEXT("dropped"), WoRDefeat::DropPrisms(*Run, Wallet, LostForGood), DEFEAT_RUN_PRISMS);
		TestFalse(TEXT("the drop lies at the trial's start"), Run->GetDropSpot(Spot));
		TestNotNull(TEXT("a pickup placed anyway"), APrismDropPickup::PlaceForRun(TestWorld->GetWorld(), *Run));
		TestEqual(TEXT("recoverable"), WoRDefeat::PickUpDrop(*Run, Wallet), DEFEAT_RUN_PRISMS);
	});

	It("ends the run on the 5th wipe", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		for (int32 Wipe = 1; Wipe < DefeatRules::MAX_WIPES_PER_RUN; ++Wipe)
		{
			TestFalse(TEXT("the run goes on"), WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Normal, {}).bRunEnds);
		}
		TestTrue(TEXT("the 5th wipe ends it"), WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Normal, {}).bRunEnds);
	});

	It("ends the run on the 3rd main-boss loss", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		for (int32 Loss = 1; Loss < DefeatRules::MAX_MAIN_BOSS_LOSSES_PER_RUN; ++Loss)
		{
			TestFalse(TEXT("the run goes on"), WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Boss, {}).bRunEnds);
		}
		TestTrue(TEXT("the 3rd loss ends it"), WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Boss, {}).bRunEnds);
	});

	It("returns the party to the last rest spot after a wipe, or the trial's start before any (S-81, D-155)", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		const FTransform FightSpot(DEFEAT_FALL_SPOT);
		const FTransform Rested(DEFEAT_LATER_FALL_SPOT);
		FTransform Stand;
		Run->SetPendingReturnStand(FightSpot);  // as entering a fight does
		WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Normal, {});
		TestFalse(TEXT("no rest spot used: no return stand, so the trial's start"), Run->ConsumePendingReturnStand(Stand));
		Run->NoteRestStand(Rested);
		Run->SetPendingReturnStand(FightSpot);
		WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Normal, {});
		TestTrue(TEXT("back at the rest spot, not the fight's spot"),
				 Run->ConsumePendingReturnStand(Stand) && Stand.GetLocation().Equals(DEFEAT_LATER_FALL_SPOT, DEFEAT_SPOT_TOLERANCE));
	});

	It("costs nothing outside a run", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		Run->RestoreRun(nullptr, 0, 0, ETrialDifficulty::Medium, {}, {}, {});
		const WoRDefeat::FWipeResult Result = WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::MiniBoss, {DEFEAT_RICH_KEY});
		TestEqual(TEXT("nothing taken"), Result.PointsTaken, 0);
		TestEqual(TEXT("not counted"), Run->GetRunWipes(), 0);
	});

	It("keeps the counters, the last rest spot and the Prism drop through a save", [this]()
	{
		if (!TestNotNull(TEXT("Run"), Run)) return;
		WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Boss, {});
		WoRDefeat::ApplyWipe(TestWorld->GetWorld(), EEncounterRank::Normal, {});
		Run->NoteRestSpotUsed(DEFEAT_TEST_REST_SPOT);
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		Run->DropPrisms(DEFEAT_RUN_PRISMS);
		UWoRSaveGame *Save = NewObject<UWoRSaveGame>();
		Save->HandlePreSave();
		Save->Data.Run = USaveSubsystem::CaptureRun(*Run, 0);
		TArray<uint8> Bytes;
		if (!TestTrue(TEXT("saved to memory"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) return;
		UWoRSaveGame *Loaded = Cast<UWoRSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (!TestNotNull(TEXT("Loaded"), Loaded)) return;
		TestEqual(TEXT("wipes saved"), Loaded->Data.Run.Wipes, 2);
		TestEqual(TEXT("boss losses saved"), Loaded->Data.Run.MainBossLosses, 1);
		TestTrue(TEXT("rest spot saved"), Loaded->Data.Run.LastRestSpot == DEFEAT_TEST_REST_SPOT);
		TestEqual(TEXT("drop saved"), Loaded->Data.Run.DroppedPrisms, DEFEAT_RUN_PRISMS);
		TestTrue(TEXT("its spot saved"), Loaded->Data.Run.bDropHasSpot && Loaded->Data.Run.DropSpot.Equals(DEFEAT_FALL_SPOT, DEFEAT_SPOT_TOLERANCE));

		FWoRTestWorld After;
		if (!TestTrue(TEXT("second world"), After.Create())) return;
		UTrialRunSubsystem *RunAfter = After.GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("RunAfter"), RunAfter)) return;
		RunAfter->RestoreRunLosses(Loaded->Data.Run.Wipes, Loaded->Data.Run.MainBossLosses, Loaded->Data.Run.LastRestSpot);
		TestEqual(TEXT("wipes back"), RunAfter->GetRunWipes(), 2);
		TestEqual(TEXT("boss losses back"), RunAfter->GetRunMainBossLosses(), 1);
		TestTrue(TEXT("rest spot back"), RunAfter->GetLastRestSpot() == DEFEAT_TEST_REST_SPOT);
		RunAfter->RestoreDrop(Loaded->Data.Run.DroppedPrisms, Loaded->Data.Run.bDropHasSpot, Loaded->Data.Run.DropSpot);
		TestEqual(TEXT("drop back"), RunAfter->GetDroppedPrisms(), DEFEAT_RUN_PRISMS);
		FVector Spot;
		TestTrue(TEXT("its spot back"), RunAfter->GetDropSpot(Spot) && Spot.Equals(DEFEAT_FALL_SPOT, DEFEAT_SPOT_TOLERANCE));
	});

	It("keeps each player's own drop at the shared spot, the newest only, and the pickup while any is left (B-235)", [this]()
	{
		if (!TestNotNull(TEXT("run"), Run)) return;
		const FString Friend(TEXT("Friend"));
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		Run->DropPrisms(DEFEAT_RUN_PRISMS);
		TestEqual(TEXT("the friend's first drop: nothing lost"), Run->DropPrismsForPlayer(Friend, DEFEAT_RUN_PRISMS + 1), 0);
		TestEqual(TEXT("the friend's own drop"), Run->GetDroppedPrismsForPlayer(Friend), DEFEAT_RUN_PRISMS + 1);
		TestEqual(TEXT("both lie there"), Run->GetTotalDroppedPrisms(), 2 * DEFEAT_RUN_PRISMS + 1);
		TestEqual(TEXT("the local player's drop is unchanged"), Run->GetDroppedPrisms(), DEFEAT_RUN_PRISMS);

		TestEqual(TEXT("the local player takes only theirs"), Run->TakeDrop(), DEFEAT_RUN_PRISMS);
		FVector Spot;
		TestTrue(TEXT("the spot stays for the friend"), Run->GetDropSpot(Spot));
		TestEqual(TEXT("the friend takes theirs"), Run->TakeDropForPlayer(Friend), DEFEAT_RUN_PRISMS + 1);
		TestEqual(TEXT("once"), Run->TakeDropForPlayer(Friend), 0);
		TestEqual(TEXT("nothing left"), Run->GetTotalDroppedPrisms(), 0);

		Run->DropPrismsForPlayer(Friend, DEFEAT_RUN_PRISMS);
		TestEqual(TEXT("a newer drop loses the earlier one for good"), Run->DropPrismsForPlayer(Friend, 1), DEFEAT_RUN_PRISMS);
	});

	It("counts only the players here toward keeping the pickup up (B-235b)", [this]()
	{
		if (!TestNotNull(TEXT("run"), Run))
		{
			return;
		}
		Run->SetPendingFightSpot(DEFEAT_FALL_SPOT);
		Run->DropPrisms(DEFEAT_RUN_PRISMS);
		Run->DropPrismsForPlayer(TEXT("FriendWhoLeft"), DEFEAT_RUN_PRISMS + 1);
		TestEqual(TEXT("the local player's drop counts"), WoRDefeat::GetPresentDroppedPrisms(TestWorld->GetWorld()), DEFEAT_RUN_PRISMS);
		Run->TakeDrop();
		TestEqual(TEXT("nobody here has a drop"), WoRDefeat::GetPresentDroppedPrisms(TestWorld->GetWorld()), 0);
		TestEqual(TEXT("the absent player's drop is still recorded"), Run->GetDroppedPrismsForPlayer(TEXT("FriendWhoLeft")), DEFEAT_RUN_PRISMS + 1);
	});
}

#endif
