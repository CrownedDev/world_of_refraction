// D-125, Q-333

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/EconomyService.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/LoadoutComponent.h"
#include "Merchant/MerchantData.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"

namespace
{
	const FCrystalId ECONOMY_TRIP_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	constexpr int32 ECONOMY_TRIP_GEM_COUNT = 3;
	constexpr int32 ECONOMY_TRIP_SHORT = 1;
	constexpr EItemTier ECONOMY_TRIP_WEAPON_TIER = EItemTier::F_Tier;
	constexpr EItemTier ECONOMY_TRIP_LEVELLED_TIER = EItemTier::E_Tier;
	constexpr int32 ECONOMY_TRIP_CART_PRISMS = 100;
	constexpr int32 ECONOMY_TRIP_CART_ELEMENTAL = 30;
	constexpr int32 ECONOMY_TRIP_STEP_GEAR = 10;
	constexpr int32 ECONOMY_TRIP_REVERT_REFUND = 5;
	constexpr int32 ECONOMY_TRIP_E_WEAPON_YIELD = 15;
	constexpr int32 ECONOMY_TRIP_GEMS_YIELD = 15;
	constexpr int32 ECONOMY_TRIP_GEMS_PRISMS = 75;
	constexpr int32 ECONOMY_TRIP_OTHER_BALANCE = 500;
	constexpr int32 ECONOMY_TRIP_RUN_SEED = 7;
}

BEGIN_DEFINE_SPEC(FEconomyRoundTripSpec, "WoR.Economy.RoundTrip",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UEconomyService *Economy = nullptr;
	AActor *Owner = nullptr;
	UInventoryComponent *Inventory = nullptr;
	UCurrencyComponent *Wallet = nullptr;

	static UWeaponData *NewWeapon()
	{
		UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
		Weapon->Tier = ECONOMY_TRIP_WEAPON_TIER;
		return Weapon;
	}

	FWeaponInventoryEntry *GiveWeapon()
	{
		if (!TestTrue(TEXT("Weapon added"), Inventory->AddWeapon(NewWeapon())) || Inventory->Weapons.Num() == 0)
		{
			return nullptr;
		}
		return &Inventory->Weapons.Last();
	}

	TArray<FMerchantStockEntry> Cart() const
	{
		FMerchantStockEntry Gems;
		Gems.Crystal = ECONOMY_TRIP_GEM;
		Gems.Count = ECONOMY_TRIP_GEM_COUNT;
		FMerchantStockEntry Weapon;
		Weapon.Asset = NewWeapon();
		return {Gems, Weapon};
	}

	static TArray<FMerchantStockEntry> GemsCart()
	{
		FMerchantStockEntry Gems;
		Gems.Crystal = ECONOMY_TRIP_GEM;
		Gems.Count = ECONOMY_TRIP_GEM_COUNT;
		return {Gems};
	}
END_DEFINE_SPEC(FEconomyRoundTripSpec)

void FEconomyRoundTripSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Economy = TestWorld->GetSubsystem<UEconomyService>();
		Owner = TestWorld->SpawnCombatant(FWoRTestWorld::NewCharacterData());
		if (Owner)
		{
			FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Owner);
			FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Owner);
			Wallet = FWoRTestWorld::AddComponent<UCurrencyComponent>(Owner);
			Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Owner);
			FWoRTestWorld::AddComponent<ULoadoutComponent>(Owner);
		}
		if (!TestNotNull(TEXT("EconomyService"), Economy) || !TestNotNull(TEXT("Inventory"), Inventory) ||
			!TestNotNull(TEXT("Wallet"), Wallet))
		{
			Economy = nullptr;
		}
	});

	AfterEach([this]()
	{
		Economy = nullptr;
		Owner = nullptr;
		Inventory = nullptr;
		Wallet = nullptr;
		TestWorld.Reset();
	});

	It("prices a cart as the sum of its Prisms prices", [this]()
	{
		if (!Economy) return;
		const FPurchaseCost Cost = Economy->PreviewCartCost(Cart());
		TestEqual(TEXT("Prisms"), Cost.Prisms, ECONOMY_TRIP_CART_PRISMS);
		TestEqual(TEXT("Gems cost Elemental essence (B-333)"), Cost.ElementalEssence, ECONOMY_TRIP_CART_ELEMENTAL);
		TestEqual(TEXT("No skill essence for gems and bare gear"), Cost.SkillEssence, 0);
		TestEqual(TEXT("No pillar essence"), Cost.PillarEssence, 0);
		TestEqual(TEXT("No typed essence (obsolete)"), Cost.Typed.Num(), 0);
	});

	It("spends exactly the cart's price, or nothing when short", [this]()
	{
		if (!Economy) return;
		Wallet->Add(ECurrencyType::ElementalEssence, ECONOMY_TRIP_CART_ELEMENTAL);
		Wallet->Add(ECurrencyType::Prisms, ECONOMY_TRIP_CART_PRISMS - ECONOMY_TRIP_SHORT);
		TestFalse(TEXT("Short by one: refused"), Economy->Purchase(Owner, Cart()));
		TestEqual(TEXT("Nothing spent"), Wallet->GetBalance(ECurrencyType::Prisms), ECONOMY_TRIP_CART_PRISMS - ECONOMY_TRIP_SHORT);
		TestEqual(TEXT("No Elemental spent"), Wallet->GetElementalEssence(), ECONOMY_TRIP_CART_ELEMENTAL);
		TestEqual(TEXT("No weapon given"), Inventory->Weapons.Num(), 0);
		TestEqual(TEXT("No gems given"), Owner->FindComponentByClass<UCrystalInventoryComponent>()->GetCount(ECONOMY_TRIP_GEM), 0);

		Wallet->Add(ECurrencyType::Prisms, ECONOMY_TRIP_SHORT);
		TestTrue(TEXT("Exact: bought"), Economy->Purchase(Owner, Cart()));
		TestEqual(TEXT("All spent"), Wallet->GetBalance(ECurrencyType::Prisms), 0);
		TestEqual(TEXT("All Elemental spent"), Wallet->GetElementalEssence(), 0);
		TestEqual(TEXT("The weapon arrived"), Inventory->Weapons.Num(), 1);
		const UCrystalInventoryComponent *Crystals = Owner->FindComponentByClass<UCrystalInventoryComponent>();
		TestEqual(TEXT("The gems arrived"), Crystals->GetCount(ECONOMY_TRIP_GEM), ECONOMY_TRIP_GEM_COUNT);
	});

	It("charges a hub purchase to the hub balance, the run balance untouched (B-366c)", [this]()
	{
		if (!Economy) return;
		TestEqual(TEXT("at home the place is the hub"), UEconomyService::GetPlaceCurrency(Owner), ECurrencyType::Prisms);
		Wallet->Add(ECurrencyType::ElementalEssence, ECONOMY_TRIP_CART_ELEMENTAL);
		Wallet->Add(ECurrencyType::Gold, ECONOMY_TRIP_OTHER_BALANCE);
		TestFalse(TEXT("the run balance can't pay at home"), Economy->Purchase(Owner, GemsCart()));
		Wallet->Add(ECurrencyType::Prisms, ECONOMY_TRIP_GEMS_PRISMS);
		TestTrue(TEXT("bought"), Economy->Purchase(Owner, GemsCart()));
		TestEqual(TEXT("the hub balance paid"), Wallet->GetBalance(ECurrencyType::Prisms), 0);
		TestEqual(TEXT("the run balance untouched"), Wallet->GetBalance(ECurrencyType::Gold), ECONOMY_TRIP_OTHER_BALANCE);
	});

	It("charges a run purchase to the run balance, the hub balance untouched (B-366c)", [this]()
	{
		if (!Economy) return;
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("Run"), Run)) return;
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), ECONOMY_TRIP_RUN_SEED, 0, ETrialDifficulty::Medium, {}, {}, {});
		TestEqual(TEXT("in a run the place is the run"), UEconomyService::GetPlaceCurrency(Owner), ECurrencyType::Gold);
		Wallet->Add(ECurrencyType::ElementalEssence, ECONOMY_TRIP_CART_ELEMENTAL);
		Wallet->Add(ECurrencyType::Prisms, ECONOMY_TRIP_OTHER_BALANCE);
		Wallet->Add(ECurrencyType::Gold, ECONOMY_TRIP_GEMS_PRISMS - ECONOMY_TRIP_SHORT);
		TestFalse(TEXT("the run balance short by one: refused"), Economy->Purchase(Owner, GemsCart()));
		TestEqual(TEXT("nothing spent"), Wallet->GetBalance(ECurrencyType::Gold), ECONOMY_TRIP_GEMS_PRISMS - ECONOMY_TRIP_SHORT);
		Wallet->Add(ECurrencyType::Gold, ECONOMY_TRIP_SHORT);
		TestTrue(TEXT("bought"), Economy->Purchase(Owner, GemsCart()));
		TestEqual(TEXT("the run balance paid"), Wallet->GetBalance(ECurrencyType::Gold), 0);
		TestEqual(TEXT("the hub balance untouched"), Wallet->GetBalance(ECurrencyType::Prisms), ECONOMY_TRIP_OTHER_BALANCE);
		TestEqual(TEXT("the essence paid as listed"), Wallet->GetElementalEssence(), 0);
	});

	It("levels a weapon for Gear only (B-333), and refunds half the Gear on the way back", [this]()
	{
		if (!Economy) return;
		FWeaponInventoryEntry *Entry = GiveWeapon();
		if (!Entry) return;
		const FGuid Id = Entry->PersistentID;
		Wallet->AddGearEssence(ECONOMY_TRIP_STEP_GEAR);

		TestTrue(TEXT("Levelled with Gear essence alone"), Economy->LevelUpWeapon(Owner, Id));
		TestEqual(TEXT("One tier up"), Inventory->Weapons.Last().Tier, ECONOMY_TRIP_LEVELLED_TIER);
		TestEqual(TEXT("Gear essence spent"), Wallet->GetGearEssence(), 0);
		TestEqual(TEXT("No Elemental asked"), Wallet->GetElementalEssence(), 0);

		TestTrue(TEXT("Reverted"), Economy->DowngradeWeapon(Owner, Id));
		TestEqual(TEXT("Back to its authored tier"), Inventory->Weapons.Last().Tier, ECONOMY_TRIP_WEAPON_TIER);
		TestEqual(TEXT("Half the Gear essence back"), Wallet->GetGearEssence(), ECONOMY_TRIP_REVERT_REFUND);
		TestFalse(TEXT("Never below the authored tier"), Economy->DowngradeWeapon(Owner, Id));
		TestEqual(TEXT("The refused revert refunds nothing"), Wallet->GetGearEssence(), ECONOMY_TRIP_REVERT_REFUND);
		TestEqual(TEXT("and leaves the tier"), Inventory->Weapons.Last().Tier, ECONOMY_TRIP_WEAPON_TIER);
	});

	It("refuses a level-up it can't fully pay for, and spends nothing", [this]()
	{
		if (!Economy) return;
		FWeaponInventoryEntry *Entry = GiveWeapon();
		if (!Entry) return;
		const FGuid Id = Entry->PersistentID;
		Wallet->AddGearEssence(ECONOMY_TRIP_STEP_GEAR - ECONOMY_TRIP_SHORT);
		TestFalse(TEXT("Short of Gear essence: refused"), Economy->LevelUpWeapon(Owner, Id));
		TestEqual(TEXT("Gear essence kept"), Wallet->GetGearEssence(), ECONOMY_TRIP_STEP_GEAR - ECONOMY_TRIP_SHORT);
		TestEqual(TEXT("Tier unchanged"), Inventory->Weapons.Last().Tier, ECONOMY_TRIP_WEAPON_TIER);
	});

	It("pays a weapon's dismantle by its levelled tier, and a crystal's by type and count", [this]()
	{
		if (!Economy) return;
		FWeaponInventoryEntry *Entry = GiveWeapon();
		if (!Entry) return;
		Entry->Tier = ECONOMY_TRIP_LEVELLED_TIER;
		TestTrue(TEXT("Weapon dismantled"), Economy->DismantleWeapon(Owner, Entry->PersistentID));
		TestEqual(TEXT("Paid by the levelled tier"), Wallet->GetGearEssence(), ECONOMY_TRIP_E_WEAPON_YIELD);
		TestEqual(TEXT("Weapon gone"), Inventory->Weapons.Num(), 0);

		Inventory->AddCrystal(ECONOMY_TRIP_GEM, ECONOMY_TRIP_GEM_COUNT);
		TestTrue(TEXT("Gems dismantled"), Economy->DismantleCrystal(Owner, ECONOMY_TRIP_GEM, ECONOMY_TRIP_GEM_COUNT));
		TestEqual(TEXT("A Garnet pays Elemental essence (B-333)"), Wallet->GetElementalEssence(), ECONOMY_TRIP_GEMS_YIELD);
		TestEqual(TEXT("and no Pillar essence"), Wallet->GetPillarEssence(), 0);
		TestFalse(TEXT("None left to dismantle"), Economy->DismantleCrystal(Owner, ECONOMY_TRIP_GEM, ECONOMY_TRIP_GEM_COUNT));
	});
}

#endif
