// D-288: the Void Market sells lasting upgrades once, all or nothing, and the save keeps them

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Currency/CurrencyComponent.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Hub/VoidMarketData.h"
#include "Hub/VoidMarketSubsystem.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Save/WoRSaveTypes.h"
#include "Trial/RunRewards.h"
#include "UI/Hub/VoidMarketWidget.h"
#include "Loadout/LoadoutRules.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/Trial/GateKitV5Model.h"

namespace
{
	constexpr int32 MARKET_SPEC_COST = 100;
	constexpr int32 MARKET_SPEC_SECOND_COST = 50;
	constexpr int32 MARKET_SPEC_START_GOLD = 120;
	constexpr int32 MARKET_SPEC_PERCENT = 10;
	const FName SPOILS_1(TEXT("Spoils1"));
	const FName SPOILS_2(TEXT("Spoils2"));
	const FName UNLOCK_AXE(TEXT("UnlockAxe"));
	const FName HONED(TEXT("Honed"));

	FVoidMarketUpgrade MakeRow(FName Id, EVoidUpgradeKind Kind, int32 Cost, int32 Amount, UObject *Target = nullptr, FName Requires = NAME_None)
	{
		FVoidMarketUpgrade Row;
		Row.Id = Id;
		Row.Name = FText::FromName(Id);
		Row.Kind = Kind;
		Row.Cost = Cost;
		Row.Amount = Amount;
		Row.Target = Target;
		Row.Requires = Requires;
		return Row;
	}
}

BEGIN_DEFINE_SPEC(FVoidMarketSpec, "WoR.Hub.VoidMarket", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UVoidMarketSubsystem *Market = nullptr;
	UCurrencyComponent *Wallet = nullptr;
	UWeaponData *Axe = nullptr;

	bool Setup()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		if (!TestWorld->Create())
		{
			return false;
		}
		Market = UVoidMarketSubsystem::Get(TestWorld->GetWorld());
		AActor *Payer = TestWorld->GetWorld()->SpawnActor<AActor>();
		Wallet = Payer ? FWoRTestWorld::AddComponent<UCurrencyComponent>(Payer) : nullptr;
		if (!Market || !Wallet)
		{
			return false;
		}
		Axe = NewObject<UWeaponData>(GetTransientPackage());
		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {MakeRow(SPOILS_1, EVoidUpgradeKind::FightGoldPercent, MARKET_SPEC_COST, MARKET_SPEC_PERCENT),
						  MakeRow(SPOILS_2, EVoidUpgradeKind::FightGoldPercent, MARKET_SPEC_SECOND_COST, MARKET_SPEC_PERCENT, nullptr, SPOILS_1),
						  MakeRow(UNLOCK_AXE, EVoidUpgradeKind::UnlockStarter, 0, 0, Axe),
						  MakeRow(HONED, EVoidUpgradeKind::StarterTier, 0, 1)};
		Market->SetDataForTest(Data);
		Market->ResetForDebug();
		Wallet->Add(ECurrencyType::Prisms, MARKET_SPEC_START_GOLD);
		return true;
	}
END_DEFINE_SPEC(FVoidMarketSpec)

void FVoidMarketSpec::Define()
{
	AfterEach([this]()
	{
		if (Market)
		{
			Market->SetDataForTest(nullptr);
			Market->ResetForDebug();
		}
		Market = nullptr;
		Wallet = nullptr;
		TestWorld.Reset();
	});

	It("sells each upgrade once, in its order, and takes nothing when it can't be paid", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		TestTrue(TEXT("rank 2 needs rank 1 first"), Market->Buy(SPOILS_2, Wallet) == EVoidBuyResult::NeedsFirst);
		TestTrue(TEXT("rank 1 is bought"), Market->Buy(SPOILS_1, Wallet) == EVoidBuyResult::Ok);
		TestEqual(TEXT("its cost is paid in hub Gold"), Wallet->GetBalance(ECurrencyType::Prisms), MARKET_SPEC_START_GOLD - MARKET_SPEC_COST);
		TestTrue(TEXT("only once"), Market->Buy(SPOILS_1, Wallet) == EVoidBuyResult::AlreadyBought);
		TestTrue(TEXT("rank 2 is too dear"), Market->Buy(SPOILS_2, Wallet) == EVoidBuyResult::NotEnough);
		TestEqual(TEXT("a refused buy takes nothing"), Wallet->GetBalance(ECurrencyType::Prisms), MARKET_SPEC_START_GOLD - MARKET_SPEC_COST);
		TestTrue(TEXT("an unknown id"), Market->Buy(TEXT("Nope"), Wallet) == EVoidBuyResult::Unknown);
		TestEqual(TEXT("rank 1's gold bonus"), Market->GetFightGoldPercent(), static_cast<float>(MARKET_SPEC_PERCENT));
	});

	It("raises a fight's Gold and the run-end payout, under ER-09's cap", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		constexpr int32 FIGHT_GOLD = 40;
		TestEqual(TEXT("nothing bought: a fight pays as before"), Market->ApplyFightGold(FIGHT_GOLD), FIGHT_GOLD);
		TestEqual(TEXT("nothing bought: the payout as before"), Market->ApplyRunPayout(1.0f), 1.0f);

		Market->Buy(SPOILS_1, Wallet);
		TestEqual(TEXT("+10% of 40"), Market->ApplyFightGold(FIGHT_GOLD), 44);

		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {MakeRow(TEXT("Cut"), EVoidUpgradeKind::RunPayoutPercent, 0, MARKET_SPEC_PERCENT)};
		Market->SetDataForTest(Data);
		Market->Buy(TEXT("Cut"), Wallet);
		TestEqual(TEXT("+10% on the run-end multiplier"), Market->ApplyRunPayout(1.0f), 1.1f, KINDA_SMALL_NUMBER);
		TestEqual(TEXT("capped with the evolutions' bonus"), Market->ApplyRunPayout(RunRewards::MAX_PAYOUT_MULTIPLIER), RunRewards::MAX_PAYOUT_MULTIPLIER);
	});

	It("S-32: Starting Prisms adds up by rank, and a run with none bought pays nobody", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		constexpr int32 START_PRISMS = 50;
		const FName Purse1(TEXT("Purse1"));
		const FName Purse2(TEXT("Purse2"));
		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {MakeRow(Purse1, EVoidUpgradeKind::StartingRunPrisms, 0, START_PRISMS),
						  MakeRow(Purse2, EVoidUpgradeKind::StartingRunPrisms, 0, START_PRISMS, nullptr, Purse1)};
		Market->SetDataForTest(Data);
		TestEqual(TEXT("nothing bought: no starting Prisms"), Market->GetStartingRunPrisms(), 0);
		TestEqual(TEXT("so the run start pays nobody"), RunRewards::PayRunStartToPlayers(TestWorld->GetWorld(), Market->GetStartingRunPrisms()), 0);
		Market->Buy(Purse1, Wallet);
		TestEqual(TEXT("rank 1"), Market->GetStartingRunPrisms(), START_PRISMS);
		Market->Buy(Purse2, Wallet);
		TestEqual(TEXT("rank 2 adds its own"), Market->GetStartingRunPrisms(), 2 * START_PRISMS);
		TestEqual(TEXT("no other upgrade counts"), Market->GetFightGoldPercent(), 0.0f);
	});

	It("S-33f: Starting cells add up by rank and widen the Gate's budget for starting gear (D-293.1)", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		constexpr int32 CELLS_PER_RANK = 1;
		const FName Cells1(TEXT("Cells1"));
		const FName Cells2(TEXT("Cells2"));
		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {MakeRow(Cells1, EVoidUpgradeKind::StartingCells, 0, CELLS_PER_RANK),
						  MakeRow(Cells2, EVoidUpgradeKind::StartingCells, 0, CELLS_PER_RANK, nullptr, Cells1)};
		Market->SetDataForTest(Data);
		const UGameInstance *GI = Market->GetGameInstance();
		TestEqual(TEXT("nothing bought: no extra cells"), WoRGateKit::GetExtraCells(GI), 0);
		Market->Buy(Cells1, Wallet);
		Market->Buy(Cells2, Wallet);
		TestEqual(TEXT("two ranks: two cells"), WoRGateKit::GetExtraCells(GI), 2 * CELLS_PER_RANK);
		TestEqual(TEXT("no other upgrade counts"), Market->GetStartingRunPrisms(), 0);

		// a Resonator: its weapon (2 cells) and rings at 1 each, up to its 5 rings
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(ECharacterClass::Resonator);
		FStartKitPick Pick;
		Pick.Weapon = NewObject<UWeaponData>(GetTransientPackage());
		for (int32 Ring = 0; Ring < Limits.MaxAdapters; ++Ring)
		{
			Pick.Adapters.Add(NewObject<URingData>(GetTransientPackage()));
		}
		const auto CountRings = [](const FClassDefaultLoadout &Kit)
		{ return Kit.Pieces.FilterByPredicate([](const FClassDefaultPiece &Piece) { return Cast<URingData>(Piece.Piece) != nullptr; }).Num(); };
		const auto HasWeapon = [](const FClassDefaultLoadout &Kit)
		{ return Kit.Pieces.ContainsByPredicate([](const FClassDefaultPiece &Piece) { return Cast<UWeaponData>(Piece.Piece) != nullptr; }); };
		// D-306: the Gate's 1 cell alone buys a ring (1), not the weapon (2)
		const FClassDefaultLoadout Plain = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, Pick);
		TestTrue(TEXT("D-306: 1 cell alone buys one ring and no weapon"),
				 !HasWeapon(Plain) && CountRings(Plain) == StartKitRules::GATE_BASE_CELLS / Limits.AdapterCost);
		Pick.ExtraCells = WoRGateKit::GetExtraCells(GI);
		const int32 Budget = StartKitRules::GATE_BASE_CELLS + Pick.ExtraCells;
		const FClassDefaultLoadout Widened = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, Pick);
		TestTrue(TEXT("the bought cells buy the weapon, then rings with the rest"),
				 HasWeapon(Widened) && CountRings(Widened) == (Budget - Limits.WeaponCost) / Limits.AdapterCost);
		TestEqual(TEXT("the Gate page counts them"), WoRGateKitV5::GetCellBudget(ECharacterClass::Resonator, Pick), Budget);
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Resonator, ESpellElement::None, Pick, TMap<FCrystalId, int32>());
		TestTrue(TEXT("and its Gear line shows the wider budget"), !Rows.IsEmpty() && Rows[0].Line.ToString().EndsWith(FString::Printf(TEXT("/%d"), Budget)));
		Pick.ExtraCells = 2 * Limits.Budget;
		TestEqual(TEXT("D-306: never past the class's budget (the run's)"), WoRGateKitV5::GetCellBudget(ECharacterClass::Resonator, Pick), Limits.Budget);
		TestEqual(TEXT("so the kit wears no more rings than the run takes"), CountRings(UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Resonator, Pick)),
				  (Limits.Budget - Limits.WeaponCost) / Limits.AdapterCost);
	});

	It("adds bought unlocks to the starter list and raises starter weapons' tier", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		FClassStarterList Before;
		Market->AddUnlocks(Before);
		TestFalse(TEXT("not before it is bought"), Before.Weapons.Contains(Axe));
		TestEqual(TEXT("no tier before"), Market->GetStarterTierBonus(Axe), 0);

		Market->Buy(UNLOCK_AXE, Wallet);
		Market->Buy(HONED, Wallet);
		FClassStarterList After;
		Market->AddUnlocks(After);
		TestTrue(TEXT("the axe joins the Gate's list"), After.Weapons.Contains(Axe));
		TestEqual(TEXT("an empty target raises every starter weapon"), Market->GetStarterTierBonus(Axe), 1);
		TestEqual(TEXT("but not a ring"), Market->GetStarterTierBonus(NewObject<URingData>(GetTransientPackage())), 0);
	});

	It("lists each upgrade on the page with its price, Bought, or why it can't be bought", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		Market->Buy(SPOILS_1, Wallet);
		const TArray<FText> Lines = UVoidMarketWidget::GetRowLines(*Market, Wallet);
		if (!TestEqual(TEXT("one line per upgrade"), Lines.Num(), 4))
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("bought: %s"), *Lines[0].ToString()), Lines[0].ToString().Contains(TEXT("Bought")));
		TestTrue(FString::Printf(TEXT("too dear: %s"), *Lines[1].ToString()), Lines[1].ToString().Contains(TEXT("Not enough")));
		TestTrue(FString::Printf(TEXT("too dear still shows its price (S-81): %s"), *Lines[1].ToString()),
				 Lines[1].ToString().Contains(FText::AsNumber(MARKET_SPEC_SECOND_COST).ToString()));
		TestTrue(FString::Printf(TEXT("free: %s"), *Lines[2].ToString()), Lines[2].ToString().Contains(TEXT("Buy (0")));
	});

	It("keeps what was bought through the save, even an id the asset lost", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		Market->Buy(SPOILS_1, Wallet);
		FWoRSaveData Saved;
		Saved.VoidMarket.Bought = Market->Capture();
		Saved.VoidMarket.Bought.Add(TEXT("RenamedRow"));
		Market->ResetForDebug();
		TestFalse(TEXT("cleared"), Market->IsBought(SPOILS_1));

		Market->Restore(Saved.VoidMarket.Bought);
		TestTrue(TEXT("restored"), Market->IsBought(SPOILS_1));
		TestTrue(TEXT("an unknown id is kept"), Market->Capture().Contains(FName(TEXT("RenamedRow"))));
		TestTrue(TEXT("an old save has none"), FWoRSaveData().VoidMarket.Bought.IsEmpty());
	});

	It("S-100: the Broken Darkness starting EP is the bought rows' percent as a share, never past the whole pool", [this]()
	{
		if (!TestTrue(TEXT("setup"), Setup()))
		{
			return;
		}
		constexpr int32 HALF_POOL_PERCENT = 50;
		constexpr int32 OVER_POOL_PERCENT = 80;
		const FName HalfEP(TEXT("VoidBDHalfEP"));
		const FName MoreEP(TEXT("VoidBDMoreEP"));
		UVoidMarketData *Data = NewObject<UVoidMarketData>(GetTransientPackage());
		Data->Upgrades = {MakeRow(HalfEP, EVoidUpgradeKind::BrokenDarknessStartEP, 0, HALF_POOL_PERCENT),
						  MakeRow(MoreEP, EVoidUpgradeKind::BrokenDarknessStartEP, 0, OVER_POOL_PERCENT, nullptr, HalfEP)};
		Market->SetDataForTest(Data);
		TestEqual(TEXT("nothing bought: no starting EP"), Market->GetBrokenDarknessStartEPShare(), 0.0f);
		Market->Buy(HalfEP, Wallet);
		TestEqual(TEXT("half the pool"), Market->GetBrokenDarknessStartEPShare(), 0.5f);
		TestEqual(TEXT("no other upgrade counts"), Market->GetExtraStartCells(), 0);
		Market->Buy(MoreEP, Wallet);
		TestEqual(TEXT("capped at the whole pool"), Market->GetBrokenDarknessStartEPShare(), 1.0f);
	});
}

#endif
