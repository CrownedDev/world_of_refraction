
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Merchant/MerchantData.h"
#include "Merchant/MerchantStockRoll.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	constexpr int32 STOCK_ROLL_TEST_POOL_SIZE = 20;
	constexpr int32 STOCK_ROLL_TEST_SEED = 12345;
	constexpr int32 STOCK_ROLL_TEST_OTHER_SEEDS = 10;

	UMerchantData *StockRollTestMerchant(int32 Lines)
	{
		UMerchantData *Merchant = NewObject<UMerchantData>(GetTransientPackage());
		for (int32 i = 0; i < Lines; ++i)
		{
			FMerchantStockEntry Entry;
			Entry.Crystal = FCrystalId(ECrystalType::Garnet, EItemTier::E_Tier);
			Entry.Count = i + 1;
			Merchant->Stock.Add(Entry);
		}
		return Merchant;
	}

	constexpr int32 STOCK_ROLL_TEST_POOL_MARK = 100;

	TArray<FMerchantStockEntry> StockRollTestPool(int32 Lines)
	{
		TArray<FMerchantStockEntry> Pool;
		for (int32 i = 0; i < Lines; ++i)
		{
			FMerchantStockEntry &Entry = Pool.AddDefaulted_GetRef();
			Entry.Asset = NewObject<UMerchantData>(GetTransientPackage());
			Entry.Count = STOCK_ROLL_TEST_POOL_MARK + i + 1;
		}
		return Pool;
	}

	int32 StockRollTestPoolLines(const TArray<FMerchantStockEntry> &Stock)
	{
		return Stock.FilterByPredicate([](const FMerchantStockEntry &Entry) { return Entry.Count > STOCK_ROLL_TEST_POOL_MARK; }).Num();
	}

	TArray<int32> StockRollTestLines(const TArray<FMerchantStockEntry> &Stock)
	{
		TArray<int32> Lines;
		for (const FMerchantStockEntry &Entry : Stock)
		{
			Lines.Add(Entry.Count);
		}
		return Lines;
	}
}

BEGIN_DEFINE_SPEC(FMerchantStockRollSpec, "WoR.Merchant.StockRoll",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	UMerchantData *Merchant = nullptr;
END_DEFINE_SPEC(FMerchantStockRollSpec)

void FMerchantStockRollSpec::Define()
{
	BeforeEach([this]()
	{
		Merchant = StockRollTestMerchant(STOCK_ROLL_TEST_POOL_SIZE);
		Merchant->AddToRoot();
	});

	AfterEach([this]()
	{
		Merchant->RemoveFromRoot();
		Merchant = nullptr;
	});

	Describe("a home shop", [this]()
	{
		It("shows its full authored list", [this]()
		{
			TestEqual(TEXT("full list"), StockRollTestLines(MerchantStockRoll::StockFor(*Merchant, false, STOCK_ROLL_TEST_SEED)),
					  StockRollTestLines(Merchant->Stock));
		});

		It("shows its full list through the trial run when no trial is active", [this]()
		{
			FWoRTestWorld TestWorld;
			TestTrue(TEXT("test world created"), TestWorld.Create());
			const UTrialRunSubsystem *TrialRun = TestWorld.GetSubsystem<UTrialRunSubsystem>();
			if (!TestNotNull(TEXT("trial run subsystem"), TrialRun))
			{
				return;
			}
			TestEqual(TEXT("no run seed"), TrialRun->GetRunSeed(), 0);
			TestEqual(TEXT("full list"), TrialRun->GetMerchantStock(Merchant).Num(), STOCK_ROLL_TEST_POOL_SIZE);
		});
	});

	Describe("a trial vendor", [this]()
	{
		It("rolls the same stock from the same seed", [this]()
		{
			TestEqual(TEXT("same stock"), StockRollTestLines(MerchantStockRoll::StockFor(*Merchant, true, STOCK_ROLL_TEST_SEED)),
					  StockRollTestLines(MerchantStockRoll::StockFor(*Merchant, true, STOCK_ROLL_TEST_SEED)));
		});

		It("shows TRIAL_VENDOR_STOCK_SIZE different lines, in authored order", [this]()
		{
			const TArray<int32> Lines = StockRollTestLines(MerchantStockRoll::StockFor(*Merchant, true, STOCK_ROLL_TEST_SEED));
			TestEqual(TEXT("stock size"), Lines.Num(), MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE);
			for (int32 i = 1; i < Lines.Num(); ++i)
			{
				TestTrue(TEXT("authored order, no repeats"), Lines[i - 1] < Lines[i]);
			}
		});

		It("rolls a different stock on another run", [this]()
		{
			const TArray<int32> First = StockRollTestLines(MerchantStockRoll::StockFor(*Merchant, true, STOCK_ROLL_TEST_SEED));
			bool bAnyDifferent = false;
			for (int32 i = 1; i <= STOCK_ROLL_TEST_OTHER_SEEDS; ++i)
			{
				bAnyDifferent |= StockRollTestLines(MerchantStockRoll::StockFor(*Merchant, true, STOCK_ROLL_TEST_SEED + i)) != First;
			}
			TestTrue(TEXT("another seed rolls other lines"), bAnyDifferent);
		});

		It("shows everything when its list is smaller than the stock size", [this]()
		{
			UMerchantData *Small = StockRollTestMerchant(MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE - 1);
			TestEqual(TEXT("whole list"), MerchantStockRoll::StockFor(*Small, true, STOCK_ROLL_TEST_SEED).Num(),
					  MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE - 1);
		});
	});

	Describe("a trial vendor with the trial's pool (B-571)", [this]()
	{
		It("shows half its own list and half the pool, its own lines first, the same on the same seed", [this]()
		{
			const TArray<FMerchantStockEntry> Pool = StockRollTestPool(STOCK_ROLL_TEST_POOL_SIZE);
			const TArray<FMerchantStockEntry> Shelf = MerchantStockRoll::RollWithPool(Merchant->Stock, Pool, STOCK_ROLL_TEST_SEED);
			const int32 Half = FMath::RoundToInt(MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE * MerchantStockRoll::TRIAL_POOL_SHARE);
			TestEqual(TEXT("the shelf's size"), Shelf.Num(), MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE);
			TestEqual(TEXT("half from the pool"), StockRollTestPoolLines(Shelf), Half);
			TestTrue(TEXT("its own lines first"), Shelf[0].Count < STOCK_ROLL_TEST_POOL_MARK && Shelf.Last().Count > STOCK_ROLL_TEST_POOL_MARK);
			TestEqual(TEXT("the same shelf on the same seed"), StockRollTestLines(MerchantStockRoll::RollWithPool(Merchant->Stock, Pool, STOCK_ROLL_TEST_SEED)),
					  StockRollTestLines(Shelf));
		});

		It("lets one side fill the places the other can't", [this]()
		{
			constexpr int32 FEW = 2;
			const TArray<FMerchantStockEntry> Pool = StockRollTestPool(STOCK_ROLL_TEST_POOL_SIZE);
			const TArray<FMerchantStockEntry> FewOwn = MerchantStockRoll::RollWithPool(StockRollTestMerchant(FEW)->Stock, Pool, STOCK_ROLL_TEST_SEED);
			TestEqual(TEXT("a short own list: the pool fills"), StockRollTestPoolLines(FewOwn), MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE - FEW);
			const TArray<FMerchantStockEntry> FewPool = MerchantStockRoll::RollWithPool(Merchant->Stock, StockRollTestPool(FEW), STOCK_ROLL_TEST_SEED);
			TestTrue(TEXT("a short pool: its own list fills"),
					 FewPool.Num() == MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE && StockRollTestPoolLines(FewPool) == FEW);
			TestEqual(TEXT("no pool: its own list only, as before"), MerchantStockRoll::RollWithPool(Merchant->Stock, {}, STOCK_ROLL_TEST_SEED).Num(),
					  MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE);
		});

		It("doesn't offer a pool line the vendor already lists", [this]()
		{
			TArray<FMerchantStockEntry> Pool = StockRollTestPool(1);
			Pool.Add(Merchant->Stock[0]);
			const FMerchantStockEntry Twice = Pool[0];
			Pool.Add(Twice);
			const TArray<FMerchantStockEntry> Shelf = MerchantStockRoll::RollWithPool(Merchant->Stock, Pool, STOCK_ROLL_TEST_SEED);
			TestEqual(TEXT("one pool line, once"), StockRollTestPoolLines(Shelf), 1);
			TestEqual(TEXT("a full shelf"), Shelf.Num(), MerchantStockRoll::TRIAL_VENDOR_STOCK_SIZE);
		});
	});
}

#endif
