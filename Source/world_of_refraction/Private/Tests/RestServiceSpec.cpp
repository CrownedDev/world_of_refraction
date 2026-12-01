// D-214, Q-502

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Merchant/MerchantData.h"
#include "Player/WoRPlayerState.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Trial/LevelDropPlacement.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRestSpot.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/HubHUDModel.h"
#include "UI/Menus/MenuScreenStyle.h"
#include "WoRGameNames.h"

namespace
{
	constexpr int32 REST_SERVICE_TEST_SEED = 502;
	constexpr int32 REST_SERVICE_TEST_SHRINES = 3;
	constexpr int32 REST_SERVICE_TEST_RUNS = 60;
	constexpr int32 REST_SERVICE_TEST_RICH = 100000;
	const FName REST_SERVICE_TEST_MINI_BOSS(TEXT("TestMiniBoss"));

	ATrialRestSpot *SpawnRestSpot(UWorld *World, ERestService Service)
	{
		ATrialRestSpot *Spot = World->SpawnActor<ATrialRestSpot>();
		if (Spot)
		{
			Spot->SetService(Service);
		}
		return Spot;
	}
}

BEGIN_DEFINE_SPEC(FRestServiceSpec, "WoR.Trial.RestService", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UTrialRunSubsystem *Run = nullptr;

	void StartRun()
	{
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), REST_SERVICE_TEST_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
	}

	void RestAt(const ATrialRestSpot *Spot)
	{
		Run->NoteRestSpotUsed(Spot->GetRestSpotId());
		Run->SetAtRestSpot(true);
	}
END_DEFINE_SPEC(FRestServiceSpec)

void FRestServiceSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
		Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
	});

	AfterEach([this]()
	{
		Run = nullptr;
		TestWorld.Reset();
	});

	It("works the rest pages' buttons with keys: Up / Down skips hidden ones and wraps, Confirm is used (S-19)", [this]()
	{
		TArray<UButton *> Buttons;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Buttons.Add(NewObject<UButton>(GetTransientPackage()));
		}
		Buttons[1]->SetVisibility(ESlateVisibility::Collapsed);
		int32 Lit = 0;
		WoRMenuStyle::PaintButtonList(Buttons, Lit);
		TestEqual(TEXT("the first is lit"), Lit, 0);
		TestTrue(TEXT("Down is used"), WoRMenuStyle::HandleButtonListKey(Buttons, Lit, EKeys::Down, false));
		TestEqual(TEXT("Down skips the hidden one"), Lit, 2);
		WoRMenuStyle::HandleButtonListKey(Buttons, Lit, EKeys::Gamepad_DPad_Down, false);
		TestEqual(TEXT("and wraps (pad too)"), Lit, 0);
		WoRMenuStyle::HandleButtonListKey(Buttons, Lit, EKeys::Up, false);
		TestEqual(TEXT("Up wraps back"), Lit, 2);
		TestEqual(TEXT("the lit one is tinted"), Buttons[2]->GetBackgroundColor(), WoRMenuStyle::FocusColor);
		TestTrue(TEXT("Confirm is used"), WoRMenuStyle::HandleButtonListKey(Buttons, Lit, EKeys::Gamepad_FaceButton_Bottom, false));
		TestFalse(TEXT("other keys are not"), WoRMenuStyle::HandleButtonListKey(Buttons, Lit, EKeys::Q, false));
		Buttons[2]->SetVisibility(ESlateVisibility::Collapsed);
		WoRMenuStyle::PaintButtonList(Buttons, Lit);
		TestEqual(TEXT("a lit button that hides moves the light to the first shown"), Lit, 0);
	});

	It("names the service in the prompt; a plain rest spot only says Rest", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		const ATrialRestSpot *Plain = SpawnRestSpot(World, ERestService::None);
		const ATrialRestSpot *Anvil = SpawnRestSpot(World, ERestService::Blacksmith);
		if (!TestTrue(TEXT("spawned"), Plain && Anvil)) return;
		TestTrue(TEXT("rest only by default"), Plain->GetService() == ERestService::None);
		TestTrue(TEXT("plain: Rest"), WoRHubHUD::FormatPromptLine(Plain->GetPrompt()).ToString().EndsWith(TEXT("Rest")));
		TestTrue(TEXT("anvil: Rest · Anvil"), WoRHubHUD::FormatPromptLine(Anvil->GetPrompt()).ToString().EndsWith(TEXT("Rest · Anvil")));
		TestTrue(TEXT("listed by the debug string"), WoRRestSpot::GetRestSpotsString(World).Contains(TEXT("Blacksmith")));

		const ATrialRestSpot *Tree = SpawnRestSpot(World, ERestService::Spiritualist);
		if (!TestNotNull(TEXT("tree"), Tree)) return;
		TestTrue(TEXT("tree: Rest · Ritual tree"), WoRHubHUD::FormatPromptLine(Tree->GetPrompt()).ToString().EndsWith(TEXT("Rest · Ritual tree")));
	});

	It("makes an anvil the Blacksmith and a ritual tree the Spiritualist; a shrine and V have no shop", [this]()
	{
		EMerchantType Vendor = EMerchantType::CombatMaster;
		TestTrue(TEXT("anvil"), WoRRestSpot::GetServiceVendor(ERestService::Blacksmith, Vendor) && Vendor == EMerchantType::Blacksmith);
		TestTrue(TEXT("tree"), WoRRestSpot::GetServiceVendor(ERestService::Spiritualist, Vendor) && Vendor == EMerchantType::Spiritualist);
		TestTrue(TEXT("pedestal"), WoRRestSpot::GetServiceVendor(ERestService::Jeweler, Vendor) && Vendor == EMerchantType::Jeweler);
		for (const ERestService Named : {ERestService::Blacksmith, ERestService::Spiritualist, ERestService::Jeweler, ERestService::PillarShrine, ERestService::Extract})
		{
			TestFalse(TEXT("named"), WoRGameNames::GetRestServiceName(Named).IsEmpty());
		}
		for (const ERestService NoShop : {ERestService::None, ERestService::PillarShrine, ERestService::Extract})
		{
			TestFalse(TEXT("no shop"), WoRRestSpot::GetServiceVendor(NoShop, Vendor));
		}
	});

	It("gives a mini-boss's rest spot no service, whatever is set", [this]()
	{
		ATrialRestSpot *BossSpot = ATrialRestSpot::SpawnForMiniBoss(TestWorld->GetWorld(), FTransform::Identity, REST_SERVICE_TEST_MINI_BOSS);
		if (!TestNotNull(TEXT("spawned"), BossSpot)) return;
		BossSpot->SetService(ERestService::Blacksmith);
		TestTrue(TEXT("unchanged: rest only"), BossSpot->GetService() == ERestService::None);
	});

	It("sells pillar points at every found rest spot at twice the price, never where a mini-boss fell (D-289)", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		const ATrialRestSpot *Plain = SpawnRestSpot(World, ERestService::None);
		const ATrialRestSpot *Anvil = SpawnRestSpot(World, ERestService::Blacksmith);
		const ATrialRestSpot *BossSpot = ATrialRestSpot::SpawnForMiniBoss(World, FTransform::Identity, REST_SERVICE_TEST_MINI_BOSS);
		if (!TestTrue(TEXT("setup"), Plain && Anvil && BossSpot && Run)) return;

		StartRun();
		TestFalse(TEXT("not rested anywhere yet: no points here"), WoRRestSpot::SellsPointsHere(World));
		RestAt(Plain);
		TestTrue(TEXT("a found rest spot sells them"), WoRRestSpot::SellsPointsHere(World));
		RestAt(Anvil);
		TestTrue(TEXT("so does a found one with a service"), WoRRestSpot::SellsPointsHere(World));
		const FPartyMember NoOne;
		TestEqual(TEXT("at twice the rising price"), WoRRestSpot::GetPointPriceHere(World, NoOne),
				  WoRLevelDrops::GetPointPrice(World, NoOne) * WoRRestSpot::FOUND_SPOT_PRICE_SCALE);
		TestTrue(TEXT("the debug string says so"), WoRRestSpot::GetRestSpotsString(World).Contains(TEXT("sells points x2")));

		RestAt(BossSpot);
		TestFalse(TEXT("where a mini-boss fell: none sold"), WoRRestSpot::SellsPointsHere(World));
		TestTrue(TEXT("and the buy is refused"), WoRRestSpot::TryBuyPointHere(World, FPartyMember()).ToString().Contains(TEXT("No pillar points")));

		RestAt(Plain);
		WoRRestSpot::StepAway(World);
		TestTrue(TEXT("still the last rest spot"), WoRRestSpot::FindLastRestSpot(World) == Plain);
		TestFalse(TEXT("stepped away: no points"), WoRRestSpot::SellsPointsHere(World));
		TestTrue(TEXT("and the buy is refused"), WoRRestSpot::TryBuyPointHere(World, FPartyMember()).ToString().Contains(TEXT("No pillar points")));
	});

	It("gives each member a free point at the first rest where a beaten mini-boss fell, once a run (D-289)", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestTrue(TEXT("setup"), Party && Run)) return;
		Party->Members.Empty();
		for (const TCHAR *Name : {TEXT("First"), TEXT("Second")})
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = Name;
			Party->Members.AddDefaulted_GetRef().CharacterData = Data;
		}
		StartRun();
		TestEqual(TEXT("an unbeaten foe's spot gives none"), WoRRestSpot::GiveFreePoints(World, REST_SERVICE_TEST_MINI_BOSS), 0);
		Run->MarkEncounterBeaten(REST_SERVICE_TEST_MINI_BOSS, EEncounterRank::MiniBoss);
		TestEqual(TEXT("a found rest spot gives none"), WoRRestSpot::GiveFreePoints(World, TEXT("FoundSpot")), 0);
		TestEqual(TEXT("each member gets one"), WoRRestSpot::GiveFreePoints(World, REST_SERVICE_TEST_MINI_BOSS), Party->Members.Num());
		TestEqual(TEXT("only the first rest there"), WoRRestSpot::GiveFreePoints(World, REST_SERVICE_TEST_MINI_BOSS), 0);
		for (const FPartyMember &Member : Party->Members)
		{
			TestEqual(TEXT("one point to place"), Run->GetUnspentLevels(UPoolSubsystem::GetCharacterKey(Member)), WoRRestSpot::FREE_POINTS_PER_MEMBER);
		}
		StartRun();
		Run->MarkEncounterBeaten(REST_SERVICE_TEST_MINI_BOSS, EEncounterRank::MiniBoss);
		TestEqual(TEXT("a new run gives it again"), WoRRestSpot::GiveFreePoints(World, REST_SERVICE_TEST_MINI_BOSS), Party->Members.Num());
	});

	It("has the starting rest area give each hero a free point and sell one more at a flat price (D-289 refined, S-19)", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		ATrialRestSpot *Start = SpawnRestSpot(World, ERestService::None);
		AWoRPlayerState *Player = World->SpawnActor<AWoRPlayerState>();
		UCurrencyComponent *Wallet = Player ? Player->GetWallet() : nullptr;
		if (!TestTrue(TEXT("setup"), Party && Run && Start && Wallet)) return;
		Start->SetRunStartSpot(true);
		Party->Members.Empty();
		FPartyMember &Hero = Party->Members.AddDefaulted_GetRef();
		Hero.CharacterData = FWoRTestWorld::NewCharacterData();
		const FName Key = UPoolSubsystem::GetCharacterKey(Hero);
		StartRun();

		TestEqual(TEXT("the first rest: a free point each"), WoRRestSpot::GiveFreePoints(World, Start->GetRestSpotId()), Party->Members.Num());
		TestEqual(TEXT("only the first"), WoRRestSpot::GiveFreePoints(World, Start->GetRestSpotId()), 0);
		RestAt(Start);
		TestTrue(TEXT("it sells points"), WoRRestSpot::SellsPointsHere(World));
		const int32 Price = WoRRestSpot::GetPointPriceHere(World, Hero);
		TestEqual(TEXT("at the flat start-area price (S-19)"), Price, WoRRestSpot::RUN_START_SPOT_POINT_PRICE);
		Wallet->Add(ECurrencyType::Gold, REST_SERVICE_TEST_RICH);  // D-159: rest spots take the run's money
		const int32 Before = Wallet->GetBalance(ECurrencyType::Gold);
		TestTrue(TEXT("one bought"), WoRRestSpot::TryBuyPointHere(World, Hero, Wallet).IsEmpty());
		TestEqual(TEXT("and that is what it cost"), Wallet->GetBalance(ECurrencyType::Gold), Before - WoRRestSpot::RUN_START_SPOT_POINT_PRICE);
		TestFalse(TEXT("a second refused"), WoRRestSpot::TryBuyPointHere(World, Hero, Wallet).IsEmpty());
		TestEqual(TEXT("the free point and the bought one wait"), Run->GetUnspentLevels(Key), WoRRestSpot::FREE_POINTS_PER_MEMBER + WoRRestSpot::RUN_START_SPOT_POINTS_FOR_SALE);
		TestTrue(TEXT("the debug string names it"), WoRRestSpot::GetRestSpotsString(World).Contains(TEXT("run start")));
	});

	It("picks the shrine from the run's seed, inside the shrines placed; a lone shrine always sells", [this]()
	{
		TSet<int32> Picked;
		for (int32 Seed = 0; Seed < REST_SERVICE_TEST_RUNS; ++Seed)
		{
			const int32 Index = WoRRestSpot::PickShrineIndex(Seed, REST_SERVICE_TEST_SHRINES);
			TestTrue(TEXT("inside the placed shrines"), Index >= 0 && Index < REST_SERVICE_TEST_SHRINES);
			TestEqual(TEXT("the same seed, the same pick"), WoRRestSpot::PickShrineIndex(Seed, REST_SERVICE_TEST_SHRINES), Index);
			Picked.Add(Index);
		}
		TestEqual(TEXT("over many runs every shrine gets a turn"), Picked.Num(), REST_SERVICE_TEST_SHRINES);
		TestEqual(TEXT("one shrine: it sells"), WoRRestSpot::PickShrineIndex(REST_SERVICE_TEST_SEED, 1), 0);
		TestEqual(TEXT("none placed: no index past the end"), WoRRestSpot::PickShrineIndex(REST_SERVICE_TEST_SEED, 0), 0);
	});

	It("extracts at V's rest point, where a plain rest spot in the wild can't", [this]()
	{
		UWorld *World = TestWorld->GetWorld();
		const ATrialRestSpot *Plain = SpawnRestSpot(World, ERestService::None);
		const ATrialRestSpot *V = SpawnRestSpot(World, ERestService::Extract);
		if (!TestTrue(TEXT("setup"), Plain && V && Run)) return;
		TestFalse(TEXT("no run: no Extract"), WoRRestSpot::CanExtractHere(World));

		StartRun();
		RestAt(Plain);
		TestFalse(TEXT("a plain rest spot: no Extract (B-448)"), WoRRestSpot::CanExtractHere(World));
		RestAt(V);
		TestTrue(TEXT("V's rest point: Extract"), WoRRestSpot::CanExtractHere(World));
		WoRRestSpot::StepAway(World);
		TestFalse(TEXT("stepped away from V: no Extract"), WoRRestSpot::CanExtractHere(World));
		TestTrue(TEXT("the prompt names V"), WoRHubHUD::FormatPromptLine(V->GetPrompt()).ToString().EndsWith(TEXT("Rest · V")));
	});
}

#endif
