// D-193, D-181

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "CommonInputBaseTypes.h"
#include "CommonInputSettings.h"
#include "Blueprint/UserWidget.h"
#include "Character/CharacterData.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/EconomyService.h"
#include "Currency/EconomyYield.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Durability/GearRepair.h"
#include "Loadout/CarriedGearState.h"
#include "Memory/CurseData.h"
#include "Memory/CurseSubsystem.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemSlotUpgrade.h"
#include "Loadout/LoadoutComponent.h"
#include "Merchant/MerchantData.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "UI/Menus/VendorScreenModel.h"
#include "UI/Menus/VendorScreenWidget.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/WoRIconTable.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Trial/TrialData.h"
#include "Trial/TrialGate.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRGameNames.h"

namespace
{
	constexpr int32 VENDOR_SCREEN_GEM_COUNT = 3;
	const FCrystalId VENDOR_SCREEN_GEM(ECrystalType::Garnet, EItemTier::F_Tier);
	constexpr int32 VENDOR_SCREEN_WALLET = 100000;
	constexpr int32 VENDOR_SCREEN_RUN_SEED = 31;
	constexpr int32 VENDOR_SCREEN_SPEAR_ROW = 0;
	constexpr int32 VENDOR_SCREEN_GEM_ROW = 1;
	constexpr int32 VENDOR_SCREEN_STOCK_ROWS = 2;
	constexpr int32 VENDOR_SCREEN_WORN = 1;
	constexpr int32 VENDOR_SCREEN_MERGE_F_COUNT = 4;
	constexpr int32 VENDOR_SCREEN_FOR_SALE = 11;  // the S-31b mockup's count
	const FName VENDOR_SCREEN_CURSE(TEXT("Curse_VendorScreenSpec"));

	void AnswerYes(UVendorScreenWidget *Screen)
	{
		if (UWoRYesNoBox *Box = Screen->GetYesNoBox())
		{
			Box->Move();
		}
		Screen->Confirm();
	}
}

BEGIN_DEFINE_SPEC(FVendorScreenSpec, "WoR.UI.VendorScreen", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UWeaponData *Sword = nullptr;
	UWeaponData *Dagger = nullptr;
	UWeaponData *Spear = nullptr;
	UMerchantData *Merchant = nullptr;
	UParty *Party = nullptr;
	UCharacterData *Member = nullptr;
	UInventoryComponent *Inventory = nullptr;

	FName Key() const { return UPoolSubsystem::GetCharacterKey(Member); }
	UWorld *World() const { return TestWorld->GetWorld(); }
	AActor *Payer() const { return Inventory->GetOwner(); }
	UCurrencyComponent *Wallet() const { return Payer()->FindComponentByClass<UCurrencyComponent>(); }
	int32 Money() const { return Wallet()->GetBalance(ECurrencyType::Prisms); }

	void Fund()
	{
		Wallet()->Add(ECurrencyType::Prisms, VENDOR_SCREEN_WALLET);
		Wallet()->Add(ECurrencyType::ElementalEssence, VENDOR_SCREEN_WALLET);
	}

	UInventoryComponent *AddMember(const TCHAR *Name, UCharacterData *&OutData)
	{
		OutData = FWoRTestWorld::NewCharacterData();
		OutData->Name = Name;
		FPartyMember &PartyMember = Party->Members.AddDefaulted_GetRef();
		PartyMember.PawnClass = ACombatCharacter::StaticClass();
		PartyMember.CharacterData = OutData;
		AActor *Actor = TestWorld->SpawnCombatant(OutData);
		if (!Actor)
		{
			return nullptr;
		}
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UCurrencyComponent>(Actor);
		UInventoryComponent *Added = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		Added->AddWeapon(Sword);
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		Added->SavedLoadouts = {Loadout};
		Added->ActiveLoadoutIndex = 0;
		Added->LinkLoadoutsToOwned();
		Added->DrawSharedGear();
		return Added;
	}

	bool Owns(FName Owner, const UWeaponData *Weapon) const
	{
		return Pool->GetOwnedGearOf(Owner).Weapons.ContainsByPredicate([Weapon](const FWeaponInventoryEntry *E) { return E->Weapon == Weapon; });
	}

	FGuid IdOf(const UWeaponData *Weapon) const
	{
		const FWeaponInventoryEntry *Entry = Inventory->Weapons.FindByPredicate([Weapon](const FWeaponInventoryEntry &E) { return E.Weapon == Weapon; });
		return Entry ? Entry->PersistentID : FGuid();
	}

	static int32 FindGear(const FVendorScreenPage &Page, const FGuid &GearID)
	{
		return Page.Rows.IndexOfByPredicate([&GearID](const FVendorScreenRow &Row) { return Row.Row.GearID == GearID; });
	}

	static int32 FindStack(const FVendorScreenPage &Page, const FCrystalId &Item)
	{
		return Page.Rows.IndexOfByPredicate([&Item](const FVendorScreenRow &Row) { return !Row.Row.IsGear() && Row.Row.Item == Item; });
	}

	UVendorScreenWidget *OpenScreen(EVendorScreenTab Tab = EVendorScreenTab::Sell, EMerchantType Vendor = EMerchantType::Blacksmith)
	{
		UVendorScreenWidget *Screen = CreateWidget<UVendorScreenWidget>(World(), UVendorScreenWidget::StaticClass());
		if (Screen)
		{
			Screen->ActivateWidget();
			Screen->SetVendor(Vendor, Merchant, Payer());
			for (int32 Step = 0; Step < WoRVendorScreen::GetTabs(Vendor).Num() && Screen->GetTab() != Tab; ++Step)
			{
				Screen->MoveTab(1);
			}
		}
		return Screen;
	}
END_DEFINE_SPEC(FVendorScreenSpec)

void FVendorScreenSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		Pool = TestWorld->GetSubsystem<UPoolSubsystem>();
		Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->Name = TEXT("Screen sword");
		Dagger = NewObject<UWeaponData>(GetTransientPackage());
		Dagger->Name = TEXT("Screen dagger");
		Spear = NewObject<UWeaponData>(GetTransientPackage());
		Spear->Name = TEXT("Screen spear");
		Merchant = NewObject<UMerchantData>(GetTransientPackage());
		Merchant->MerchantType = EMerchantType::Blacksmith;
		Merchant->Stock.SetNum(VENDOR_SCREEN_STOCK_ROWS + 1);
		Merchant->Stock[VENDOR_SCREEN_SPEAR_ROW].Asset = Spear;
		Merchant->Stock[VENDOR_SCREEN_GEM_ROW].Crystal = VENDOR_SCREEN_GEM;
		Merchant->Stock[VENDOR_SCREEN_GEM_ROW].Count = VENDOR_SCREEN_GEM_COUNT;
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool)) return;
		Party->Members.Empty();

		Inventory = AddMember(TEXT("Screen member"), Member);
		if (!TestNotNull(TEXT("member actor"), Inventory)) return;
		Inventory->AddWeapon(Dagger);
	});
	AfterEach([this]()
	{
		Pool = nullptr;
		Sword = nullptr;
		Dagger = nullptr;
		Spear = nullptr;
		Merchant = nullptr;
		Party = nullptr;
		Member = nullptr;
		Inventory = nullptr;
		TestWorld.Reset();
	});

	It("gives each vendor its service tabs (D-193) and says which aren't built yet", [this]()
	{
		const TArray<EVendorScreenTab> Blacksmith = {EVendorScreenTab::Buy, EVendorScreenTab::Sell, EVendorScreenTab::Upgrade, EVendorScreenTab::Dismantle};
		TestFalse(TEXT("B-616: Upgrade is named"), WoRVendorScreen::GetTabName(EVendorScreenTab::Upgrade).IsEmpty());
		const TArray<EVendorScreenTab> Jeweler = {EVendorScreenTab::Buy, EVendorScreenTab::Sell, EVendorScreenTab::ItemSlots};
		const TArray<EVendorScreenTab> Spiritualist = {EVendorScreenTab::Buy,	 EVendorScreenTab::Sell,	  EVendorScreenTab::Repair,
													   EVendorScreenTab::Curses, EVendorScreenTab::Dismantle, EVendorScreenTab::Merge,
													   EVendorScreenTab::Release};
		TestTrue(TEXT("Blacksmith"), WoRVendorScreen::GetTabs(EMerchantType::Blacksmith) == Blacksmith);
		TestTrue(TEXT("Jeweler"), WoRVendorScreen::GetTabs(EMerchantType::Jeweler) == Jeweler);
		TestTrue(TEXT("Spiritualist"), WoRVendorScreen::GetTabs(EMerchantType::Spiritualist) == Spiritualist);
		TestTrue(TEXT("a vendor D-193 doesn't name has Buy alone"),
				 WoRVendorScreen::GetTabs(EMerchantType::SpellShop) == TArray<EVendorScreenTab>({EVendorScreenTab::Buy}));
		TestTrue(TEXT("B-616c: the Combat Master has Buy and the skills' Upgrade"),
				 WoRVendorScreen::GetTabs(EMerchantType::CombatMaster) == TArray<EVendorScreenTab>({EVendorScreenTab::Buy, EVendorScreenTab::SkillUpgrade}));
		for (const EVendorScreenTab Tab : Spiritualist)
		{
			TestFalse(TEXT("every tab is named"), WoRVendorScreen::GetTabName(Tab).IsEmpty());
		}
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Release, EMerchantType::Spiritualist);
		if (TestNotNull(TEXT("screen"), Screen))
		{
			if (!TestNotNull(TEXT("CommonInput settings"), FCommonInputBase::GetInputSettings())) return;
			FCommonInputBase::GetInputSettings()->LoadData();
			const TSharedRef<SWidget> Built = Screen->TakeWidget();
			TestTrue(TEXT("the Spiritualist's screen reaches Release"), Screen->GetTab() == EVendorScreenTab::Release);
			for (const EMerchantType Vendor : TEnumRange<EMerchantType>())
			{
				TestTrue(FString::Printf(TEXT("vendor %d's tabs fit the row"), static_cast<int32>(Vendor)), WoRVendorScreen::GetTabs(Vendor).Num() <= Screen->GetServiceTabSlots());
			}
		}
		// D-193
		for (const EVendorScreenTab Tab : Spiritualist)
		{
			TestTrue(TEXT("every Spiritualist tab is built"), WoRVendorScreen::IsBuilt(Tab));
		}
		TestTrue(TEXT("Item slots is built"), WoRVendorScreen::IsBuilt(EVendorScreenTab::ItemSlots));
	});

	It("lists what the member can sell with its pay, and the loadout's primary greyed with the reason", [this]()
	{
		if (!Inventory) return;
		const FVendorScreenPage Page = WoRVendorScreen::BuildPage(World(), EMerchantType::Blacksmith, EVendorScreenTab::Sell, Key());
		const int32 DaggerRow = FindGear(Page, IdOf(Dagger));
		const int32 SwordRow = FindGear(Page, IdOf(Sword));
		if (!TestTrue(TEXT("both weapons are rows"), DaggerRow != INDEX_NONE && SwordRow != INDEX_NONE)) return;
		TestEqual(TEXT("named as the inventory names it"), Page.Rows[DaggerRow].Name.ToString(), FString(TEXT("Screen dagger")));
		TestFalse(TEXT("a kind line"), Page.Rows[DaggerRow].KindLine.IsEmpty());
		TestFalse(TEXT("what it pays"), Page.Rows[DaggerRow].Pay.IsEmpty());
		TestTrue(TEXT("the spare can be sold"), Page.Rows[DaggerRow].Refusal.IsEmpty());
		TestFalse(TEXT("the primary can't, and says why"), Page.Rows[SwordRow].Refusal.IsEmpty());
		TestFalse(TEXT("the Dismantle tab says its rule"),
				  WoRVendorScreen::BuildPage(World(), EMerchantType::Blacksmith, EVendorScreenTab::Dismantle, Key()).Rule.IsEmpty());
	});

	It("Sell: A asks, Back cancels, and the second A sells", [this]()
	{
		if (!Inventory) return;
		UVendorScreenWidget *Screen = OpenScreen();
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		TestTrue(TEXT("RB from Buy is Sell"), Screen->GetTab() == EVendorScreenTab::Sell);
		const FGuid DaggerID = IdOf(Dagger);
		const int32 Before = Money();
		Screen->SelectRow(FindGear(Screen->GetPage(), DaggerID));

		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		TestNotNull(TEXT("nothing sold yet"), Pool->FindWeaponInPool(DaggerID));
		Screen->PressBack();
		TestFalse(TEXT("Back cancels the question"), Screen->IsConfirming());
		TestNotNull(TEXT("still nothing sold"), Pool->FindWeaponInPool(DaggerID));

		Screen->Confirm();
		TestTrue(TEXT("B-660: the question is the Yes / No box, No lit"), Screen->GetYesNoBox() && Screen->GetYesNoBox()->IsOpen() && !Screen->GetYesNoBox()->IsYesLit());
		Screen->Confirm();
		TestFalse(TEXT("B-660: A on No answers No"), Screen->IsConfirming() || Screen->GetYesNoBox()->IsOpen());
		TestNotNull(TEXT("B-660: and sells nothing"), Pool->FindWeaponInPool(DaggerID));
		Screen->Confirm();
		AnswerYes(Screen);
		TestFalse(TEXT("done asking"), Screen->IsConfirming());
		TestNull(TEXT("Yes sells"), Pool->FindWeaponInPool(DaggerID));
		TestTrue(TEXT("paid"), Money() > Before);
		TestFalse(TEXT("the screen says what happened"), Screen->GetStatus().IsEmpty());
		TestEqual(TEXT("the row is gone"), FindGear(Screen->GetPage(), DaggerID), static_cast<int32>(INDEX_NONE));
	});

	It("says why on a refused row and asks nothing; changing the tab drops a pending question", [this]()
	{
		if (!Inventory) return;
		UVendorScreenWidget *Screen = OpenScreen();
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		const int32 SwordRow = FindGear(Screen->GetPage(), IdOf(Sword));
		if (!TestTrue(TEXT("the primary is listed"), SwordRow != INDEX_NONE)) return;
		Screen->SelectRow(SwordRow);
		Screen->Confirm();
		TestFalse(TEXT("no question for a refused row"), Screen->IsConfirming());
		TestEqual(TEXT("the reason is said"), Screen->GetStatus().ToString(), Screen->GetPage().Rows[SwordRow].Refusal.ToString());

		Screen->SelectRow(FindGear(Screen->GetPage(), IdOf(Dagger)));
		Screen->Confirm();
		TestTrue(TEXT("asking about the dagger"), Screen->IsConfirming());
		Screen->MoveTab(1);
		TestTrue(TEXT("RB moves to the next service (Upgrade, B-616)"), Screen->GetTab() == EVendorScreenTab::Upgrade);
		TestFalse(TEXT("and drops the question"), Screen->IsConfirming());
		TestNotNull(TEXT("nothing happened to the dagger"), Pool->FindWeaponInPool(IdOf(Dagger)));
	});

	It("sells one of a stack, or all of it with X", [this]()
	{
		if (!Inventory) return;
		Pool->CarryOrStore(Key(), VENDOR_SCREEN_GEM, VENDOR_SCREEN_GEM_COUNT);
		UVendorScreenWidget *Screen = OpenScreen();
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		const int32 Price = UEconomyService::GetSellPriceForTier(VENDOR_SCREEN_GEM.Tier);
		const int32 Before = Money();
		Screen->SelectRow(FindStack(Screen->GetPage(), VENDOR_SCREEN_GEM));
		Screen->Confirm();
		AnswerYes(Screen);
		TestEqual(TEXT("one sold"), Pool->GetCarriedCount(Key(), VENDOR_SCREEN_GEM), VENDOR_SCREEN_GEM_COUNT - 1);
		TestEqual(TEXT("paid for one"), Money(), Before + Price);

		Screen->SelectRow(FindStack(Screen->GetPage(), VENDOR_SCREEN_GEM));
		Screen->Confirm();
		Screen->ToggleWholeStack();
		TestFalse(TEXT("X after the question drops it: the amount changed"), Screen->IsConfirming());
		Screen->Confirm();
		AnswerYes(Screen);
		TestEqual(TEXT("the rest sold"), Pool->GetCarriedCount(Key(), VENDOR_SCREEN_GEM), 0);
		TestEqual(TEXT("paid for all"), Money(), Before + Price * VENDOR_SCREEN_GEM_COUNT);
	});

	It("Buy lists the vendor's stock with its cost, skips an empty line, and greys what the wallet can't pay", [this]()
	{
		if (!Inventory) return;
		Wallet()->Spend(ECurrencyType::Prisms, Money());
		const FVendorScreenPage Poor = WoRVendorScreen::BuildBuyPage(World(), Merchant, Payer(), Key(), {});
		if (!TestEqual(TEXT("the spear and the gems; the empty line is skipped"), Poor.Rows.Num(), VENDOR_SCREEN_STOCK_ROWS)) return;
		const FVendorScreenRow &SpearRow = Poor.Rows[VENDOR_SCREEN_SPEAR_ROW];
		TestEqual(TEXT("named as the loadout screen names it"), SpearRow.Name.ToString(), FString(TEXT("Screen spear")));
		TestFalse(TEXT("a kind line"), SpearRow.KindLine.IsEmpty());
		TestFalse(TEXT("what it costs"), SpearRow.Pay.IsEmpty());
		TestTrue(TEXT("money alone: no second price for the row"), SpearRow.PayMoney.IsEmpty());
		TestFalse(TEXT("an empty wallet is refused, with the reason"), SpearRow.Refusal.IsEmpty());
		TestFalse(TEXT("gems cost an essence too: the row shows the money alone"), Poor.Rows[VENDOR_SCREEN_GEM_ROW].PayMoney.IsEmpty());

		Fund();
		const FVendorScreenPage Rich = WoRVendorScreen::BuildBuyPage(World(), Merchant, Payer(), Key(), {});
		TestTrue(TEXT("with money both can be bought"),
				 Rich.Rows[VENDOR_SCREEN_SPEAR_ROW].Refusal.IsEmpty() && Rich.Rows[VENDOR_SCREEN_GEM_ROW].Refusal.IsEmpty());
		TestFalse(TEXT("no vendor: nothing for sale, and it says so"), WoRVendorScreen::BuildBuyPage(World(), nullptr, Payer(), Key(), {}).EmptyNote.IsEmpty());
	});

	It("Buy: opens on it; A puts the focused line in the cart, Left takes it back, and X buys the cart", [this]()
	{
		if (!Inventory) return;
		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Buy);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		TestTrue(TEXT("opens on Buy"), Screen->GetTab() == EVendorScreenTab::Buy);
		const int32 Before = Money();
		Screen->SelectRow(VENDOR_SCREEN_SPEAR_ROW);
		Screen->Confirm();
		Screen->Confirm();
		if (!TestEqual(TEXT("two presses on one line: one cart line"), Screen->GetCart().Num(), 1)) return;
		TestEqual(TEXT("of two"), Screen->GetCart()[0].Stock.Count, 2);
		TestEqual(TEXT("the row says how many the cart holds"), Screen->GetPage().Rows[VENDOR_SCREEN_SPEAR_ROW].Row.Count, 2);
		TestEqual(TEXT("bought for the payer: the cart says yourself"), Screen->GetCart()[0].ForName.ToString(), FString(TEXT("yourself")));
		Screen->RemoveFocusedFromCart();
		TestEqual(TEXT("Left takes one back"), Screen->GetCart()[0].Stock.Count, 1);
		TestEqual(TEXT("nothing spent yet"), Money(), Before);
		TestFalse(TEXT("nor owned"), Owns(Key(), Spear));

		Screen->Purchase();
		TestTrue(TEXT("X buys: the cart is empty"), Screen->GetCart().IsEmpty());
		TestTrue(TEXT("paid"), Money() < Before);
		TestTrue(TEXT("the spear is the member's"), Owns(Key(), Spear));
		TestFalse(TEXT("the screen says what happened"), Screen->GetStatus().IsEmpty());
	});

	It("S-31: the portal shop sells the starter list in a run only; A asks (No lit), Yes buys one into the payer's inventory, marked to go at run end", [this]()
	{
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UClassDefaultLoadoutData *Table = NewObject<UClassDefaultLoadoutData>(GetTransientPackage());
		if (!Inventory || !TestTrue(TEXT("setup"), Run && Table)) return;
		Table->StarterList.Weapons = {Spear};
		Table->StarterList.Items = {VENDOR_SCREEN_GEM};
		Run->SetClassDefaultLoadouts(Table);
		TestTrue(TEXT("one tab, the portal buy"), WoRVendorScreen::GetTabs(EMerchantType::PortalShop) == TArray<EVendorScreenTab>({EVendorScreenTab::PortalBuy}));
		TestTrue(TEXT("a tile grid"), WoRVendorScreen::HasTileGrid(EVendorScreenTab::PortalBuy));

		const FVendorScreenPage Hub = WoRVendorScreen::BuildPortalShopPage(World(), Payer());
		if (!TestEqual(TEXT("the starter weapon and item"), Hub.Rows.Num(), VENDOR_SCREEN_STOCK_ROWS)) return;
		TestFalse(TEXT("outside a run: refused, with the reason"), Hub.Rows[VENDOR_SCREEN_SPEAR_ROW].Refusal.IsEmpty());

		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), VENDOR_SCREEN_RUN_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		Pool->BeginRunLayer();
		Wallet()->Add(ECurrencyType::Gold, VENDOR_SCREEN_WALLET);
		const FVendorScreenPage InRun = WoRVendorScreen::BuildPortalShopPage(World(), Payer());
		const FVendorScreenRow &SpearRow = InRun.Rows[VENDOR_SCREEN_SPEAR_ROW];
		TestTrue(TEXT("in a run with Prisms: open"), SpearRow.Refusal.IsEmpty());
		TestFalse(TEXT("priced"), SpearRow.Pay.IsEmpty());
		if (!TestEqual(TEXT("two changes: the inventory and the wallet"), SpearRow.Changes.Num(), 2)) return;
		TestEqual(TEXT("in the inventory 0"), SpearRow.Changes[0].Old.ToString(), FString(TEXT("0")));
		TestEqual(TEXT("to 1"), SpearRow.Changes[0].New.ToString(), FString(TEXT("1")));
		TestEqual(TEXT("the wallet now"), SpearRow.Changes[1].Old.ToString(), FText::AsNumber(VENDOR_SCREEN_WALLET).ToString());

		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::PortalBuy, EMerchantType::PortalShop);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		TestTrue(TEXT("opens on the portal buy"), Screen->GetTab() == EVendorScreenTab::PortalBuy);
		const int32 Before = Wallet()->GetBalance(ECurrencyType::Gold);
		Screen->SelectRow(VENDOR_SCREEN_SPEAR_ROW);
		Screen->Confirm();
		TestTrue(TEXT("A asks with the Yes / No box, No lit"), Screen->IsConfirming() && Screen->GetYesNoBox() && Screen->GetYesNoBox()->IsOpen() && !Screen->GetYesNoBox()->IsYesLit());
		TestTrue(TEXT("no cart"), Screen->GetCart().IsEmpty());
		TestFalse(TEXT("nothing bought yet"), Owns(Key(), Spear));
		AnswerYes(Screen);
		TestTrue(TEXT("Yes buys it for the payer"), Owns(Key(), Spear));
		TestTrue(TEXT("paid in the run's Prisms"), Wallet()->GetBalance(ECurrencyType::Gold) < Before);
		TestEqual(TEXT("says it is in the inventory"), Screen->GetStatus().ToString(), FString(TEXT("Bought. It's in the inventory.")));
		const FWeaponInventoryEntry *Bought = Pool->GetOwnedWeapons().FindByPredicate([this](const FWeaponInventoryEntry &E) { return E.Weapon == Spear; });
		TestTrue(TEXT("marked to go at the run's end (S-19)"), Bought && Pool->GetRunMarks().FindRef(Bought->PersistentID).bBought);
		TestEqual(TEXT("the row now says 1 to 2"), Screen->GetPage().Rows[VENDOR_SCREEN_SPEAR_ROW].Changes[0].New.ToString(), FString(TEXT("2")));
		Pool->EndRunLayer();
	});

	It("S-31b: the portal shop's look: Stock and n for sale, the five chips, badge tiles, Speed and Cells, the place's currency alone, a shortfall, an item's rule", [this]()
	{
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UClassDefaultLoadoutData *Table = NewObject<UClassDefaultLoadoutData>(GetTransientPackage());
		if (!Inventory || !TestTrue(TEXT("setup"), Run && Table)) return;
		Table->StarterList.Weapons = {Spear};
		Table->StarterList.Items = {VENDOR_SCREEN_GEM};
		Run->SetClassDefaultLoadouts(Table);
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), VENDOR_SCREEN_RUN_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		Pool->BeginRunLayer();

		TestEqual(TEXT("the grid is Stock"), WoRVendorScreen::GetGridTitle(EVendorScreenTab::PortalBuy).ToString(), FString(TEXT("Stock")));
		TestEqual(TEXT("counted for sale"), WoRVendorScreen::GetGridCount(EMerchantType::PortalShop, EVendorScreenTab::PortalBuy, VENDOR_SCREEN_FOR_SALE).ToString(), FString(TEXT("11 for sale")));
		const TArray<FPauseMenuChip> Chips = WoRVendorScreen::BuildChips(World(), EMerchantType::PortalShop);
		if (TestEqual(TEXT("one header chip"), Chips.Num(), 1))
		{
			TestTrue(TEXT("the place's currency"), Chips[0].Label.EqualTo(WoRGameNames::GetCurrencyName(UEconomyService::GetPlaceCurrency(World()))));
			TestTrue(TEXT("with the diamond mark"), Chips[0].Value.ToString().StartsWith(TEXT("◆")));
		}

		const FVendorScreenPage Broke = WoRVendorScreen::BuildPortalShopPage(World(), Payer());
		if (!TestEqual(TEXT("the starter weapon and item"), Broke.Rows.Num(), VENDOR_SCREEN_STOCK_ROWS)) return;
		const FVendorScreenRow &Short = Broke.Rows[VENDOR_SCREEN_SPEAR_ROW];
		if (TestEqual(TEXT("two changes"), Short.Changes.Num(), 2))
		{
			TestTrue(TEXT("too few: no after-value (no arrow)"), Short.Changes[1].New.IsEmpty());
			TestTrue(TEXT("the shortfall, not a balance below 0"), Short.Changes[1].Old.ToString().EndsWith(TEXT(" short")) && !Short.Changes[1].bBetter);
		}

		Wallet()->Add(ECurrencyType::Gold, VENDOR_SCREEN_WALLET);
		const FVendorScreenPage Page = WoRVendorScreen::BuildPortalShopPage(World(), Payer());
		const FVendorScreenRow &SpearRow = Page.Rows[VENDOR_SCREEN_SPEAR_ROW];
		const FVendorScreenRow *GemRow = Page.Rows.FindByPredicate([](const FVendorScreenRow &Row) { return Row.Stock.IsCrystalEntry(); });
		if (!TestNotNull(TEXT("the gem row"), GemRow)) return;
		TestFalse(TEXT("with Prisms: the after-value again"), SpearRow.Changes[1].New.IsEmpty());
		TestTrue(TEXT("a gear tile has its tier badge"), SpearRow.bTierBadge);
		const auto HasDetail = [&SpearRow](const TCHAR *Label)
		{ return SpearRow.Details.ContainsByPredicate([Label](const FLoadoutScreenDetail &Detail) { return Detail.Label.ToString() == Label; }); };
		TestTrue(TEXT("a Speed row"), HasDetail(TEXT("Speed")));
		TestTrue(TEXT("a Cells row"), HasDetail(TEXT("Cells")));
		TestTrue(TEXT("gear keeps the page's rule"), SpearRow.Rule.IsEmpty() && !Page.Rule.IsEmpty());
		TestTrue(TEXT("an item has its own come-home rule"), !GemRow->Rule.IsEmpty() && !GemRow->Rule.EqualTo(Page.Rule));

		const TArray<FVendorGridFilter> Filters = WoRVendorScreen::GetGridFilters(Page.Rows, EVendorScreenTab::PortalBuy);
		if (TestEqual(TEXT("All, weapon, adapter, item, apparel"), Filters.Num(), 5))
		{
			TestTrue(TEXT("All first"), Filters[0].IsAll());
			TestTrue(TEXT("the spear is a weapon"), WoRVendorScreen::PassesFilter(SpearRow, Filters[1]) && !WoRVendorScreen::PassesFilter(SpearRow, Filters[3]));
			TestTrue(TEXT("the gem is an item"), WoRVendorScreen::PassesFilter(*GemRow, Filters[3]) && !WoRVendorScreen::PassesFilter(*GemRow, Filters[1]));
			TestFalse(TEXT("nothing on apparel yet"), WoRVendorScreen::PassesFilter(SpearRow, Filters[4]) || WoRVendorScreen::PassesFilter(*GemRow, Filters[4]));
		}
		Pool->EndRunLayer();
	});

	It("S-31c: an empty chip focuses nothing and A asks nothing; rings on sale use the Ring picture; Sell gear tiles have the tier badge", [this]()
	{
		UTrialRunSubsystem *Run = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		UClassDefaultLoadoutData *Table = NewObject<UClassDefaultLoadoutData>(GetTransientPackage());
		UWoRIconTable *Icons = NewObject<UWoRIconTable>(GetTransientPackage());
		if (!Inventory || !TestTrue(TEXT("setup"), Run && Table && Icons)) return;
		UTexture2D *const Frame = NewObject<UTexture2D>(GetTransientPackage());
		UTexture2D *const Badge = NewObject<UTexture2D>(GetTransientPackage());
		Icons->EmptySocket = Frame;
		Icons->ElementBadges.Add(ESpellElement::Fire, Badge);
		WoRIcons::SetActiveForTests(Icons);
		Table->StarterList.Weapons = {Spear};
		Table->StarterList.Items = {VENDOR_SCREEN_GEM};
		Run->SetClassDefaultLoadouts(Table);
		Run->RestoreRun(NewObject<UTrialData>(GetTransientPackage()), VENDOR_SCREEN_RUN_SEED, INDEX_NONE, ETrialDifficulty::Medium, {}, {}, {});
		Pool->BeginRunLayer();
		Wallet()->Add(ECurrencyType::Gold, VENDOR_SCREEN_WALLET);

		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::PortalBuy, EMerchantType::PortalShop);
		if (!TestNotNull(TEXT("screen created"), Screen) || !TestEqual(TEXT("All, weapon, adapter, item, apparel"), Screen->GetFilters().Num(), 5))
		{
			Pool->EndRunLayer();
			WoRIcons::SetActiveForTests(nullptr);
			return;
		}
		const TSharedRef<SWidget> Built = Screen->TakeWidget();  // S-31d: the panels exist only once built
		Screen->PickFilter(0);  // refreshes the built panels
		Screen->SelectRow(VENDOR_SCREEN_SPEAR_ROW);
		TestEqual(TEXT("S-31d: the big picture's brush is the size it asks for, not the default 32"), Screen->GetDetailPictureBrushSize().X,
				  static_cast<double>(UVendorScreenWidget::GetDetailPictureSize()));
		TestFalse(TEXT("a lit tile shows the page's rule line"), Screen->GetRuleLine().IsEmpty());
		const FString AboveStock = Screen->GetLineAboveStock().ToString();
		TestTrue(TEXT("S-71: no empty-chip line while tiles show"), Screen->GetStockEmptyLine().IsEmpty());
		Screen->PickFilter(4);
		TestTrue(TEXT("apparel: no tile shown"), Screen->GetShownRows().IsEmpty());
		TestTrue(TEXT("S-31d (check 21): and no rule line in the empty middle panel"), Screen->GetRuleLine().IsEmpty());
		TestEqual(TEXT("S-71: the empty chip's line is in the Stock panel"), Screen->GetStockEmptyLine().ToString(), FString(TEXT("None of this kind here.")));
		TestEqual(TEXT("S-71: the line above the panel stays as it was, so the panel doesn't move"), Screen->GetLineAboveStock().ToString(), AboveStock);
		Screen->Confirm();
		TestFalse(TEXT("A on nothing asks nothing (the old tile isn't focused)"), Screen->IsConfirming() || (Screen->GetYesNoBox() && Screen->GetYesNoBox()->IsOpen()));
		TestFalse(TEXT("and buys nothing"), Owns(Key(), Spear));
		TestTrue(TEXT("the Adapter chip shows the ring picture"),
				 WoRVendorScreen::GetFilterIcon(Screen->GetFilters()[2]).Kind == EWoRIconKind::Ring);
		Pool->EndRunLayer();

		FWoRIcon Ring = WoRIcons::MakeAdapterIcon(ESpellElement::Fire, FText());
		Ring.Kind = EWoRIconKind::Ring;
		TestTrue(TEXT("no Ring picture in the table: the adapter frame"), WoRIcons::Find(Ring) == Frame);
		UTexture2D *const RingPicture = NewObject<UTexture2D>(GetTransientPackage());
		Icons->Ring = RingPicture;
		TestTrue(TEXT("with one: the Ring picture"), WoRIcons::Find(Ring) == RingPicture);
		TestTrue(TEXT("a ring keeps its element centre"), WoRIcons::FindCentre(Ring) == Badge);
		TestTrue(TEXT("a ring is in the Adapter group"), WoRVendorScreen::GetStockGroup([&Ring]() { FVendorScreenRow Row; Row.Icon = Ring; return Row; }()) == EVendorStockGroup::Adapter);

		const FVendorScreenPage Sell = WoRVendorScreen::BuildPage(World(), EMerchantType::Blacksmith, EVendorScreenTab::Sell, Key());
		const int32 DaggerRow = FindGear(Sell, IdOf(Dagger));
		TestTrue(TEXT("a Sell gear tile has the hex badge"), Sell.Rows.IsValidIndex(DaggerRow) && Sell.Rows[DaggerRow].bTierBadge);
		WoRIcons::SetActiveForTests(nullptr);
	});

	It("B-608: a click on a Buy row only selects it, its + adds; on another service a click on the selected row is A", [this]()
	{
		TestTrue(TEXT("Buy, the row: select"), UVendorScreenWidget::GetRowClick(true, false, false) == EVendorRowClick::Select);
		TestTrue(TEXT("Buy, the selected row again: still select"), UVendorScreenWidget::GetRowClick(true, false, true) == EVendorRowClick::Select);
		TestTrue(TEXT("Buy, its +: add"), UVendorScreenWidget::GetRowClick(true, true, false) == EVendorRowClick::Add);
		TestTrue(TEXT("Sell, a new row: select"), UVendorScreenWidget::GetRowClick(false, false, false) == EVendorRowClick::Select);
		TestTrue(TEXT("Sell, the selected row: A"), UVendorScreenWidget::GetRowClick(false, false, true) == EVendorRowClick::Confirm);

		if (!Inventory) return;
		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Buy);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->ClickRow(VENDOR_SCREEN_SPEAR_ROW, /*bOnAddButton=*/false);
		TestEqual(TEXT("the click selects the row"), Screen->GetSelectedRow(), VENDOR_SCREEN_SPEAR_ROW);
		Screen->ClickRow(VENDOR_SCREEN_SPEAR_ROW, /*bOnAddButton=*/false);
		TestTrue(TEXT("clicking it again adds nothing"), Screen->GetCart().IsEmpty());
		Screen->ClickRow(VENDOR_SCREEN_SPEAR_ROW, /*bOnAddButton=*/true);
		TestTrue(TEXT("its + adds one"), Screen->GetCart().Num() == 1 && Screen->GetCart()[0].Stock.Count == 1);
	});

	It("Buy: a line the wallet can't pay says why and stays out of the cart; X on an empty cart buys nothing", [this]()
	{
		if (!Inventory) return;
		Wallet()->Spend(ECurrencyType::Prisms, Money());
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Buy);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->SelectRow(VENDOR_SCREEN_SPEAR_ROW);
		Screen->Confirm();
		TestTrue(TEXT("nothing in the cart"), Screen->GetCart().IsEmpty());
		TestEqual(TEXT("the reason is said"), Screen->GetStatus().ToString(), Screen->GetPage().Rows[VENDOR_SCREEN_SPEAR_ROW].Refusal.ToString());
		Screen->Purchase();
		TestFalse(TEXT("still not owned"), Owns(Key(), Spear));
	});

	It("Buy: R / Y changes who it is bought for; the cart names them and the weapon becomes theirs", [this]()
	{
		if (!Inventory) return;
		UCharacterData *Friend = nullptr;
		if (!TestNotNull(TEXT("a second member"), AddMember(TEXT("Screen friend"), Friend))) return;
		const FName FriendKey = UPoolSubsystem::GetCharacterKey(Friend);
		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Buy);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->SelectRow(VENDOR_SCREEN_GEM_ROW);
		Screen->MoveMember(1);
		TestEqual(TEXT("buying for the second member"), Screen->GetMemberIndex(), 1);
		TestEqual(TEXT("the focused line stays put"), Screen->GetSelectedRow(), static_cast<int32>(VENDOR_SCREEN_GEM_ROW));
		Screen->SelectRow(VENDOR_SCREEN_SPEAR_ROW);
		Screen->Confirm();
		if (!TestEqual(TEXT("in the cart"), Screen->GetCart().Num(), 1)) return;
		TestEqual(TEXT("the cart says who it is for"), Screen->GetCart()[0].ForName.ToString(), FString(TEXT("Screen friend")));
		const int32 Before = Money();
		Screen->Purchase();
		TestTrue(TEXT("bought"), Screen->GetCart().IsEmpty());
		TestTrue(TEXT("the payer's wallet paid"), Money() < Before);
		TestTrue(TEXT("the spear is the friend's"), Owns(FriendKey, Spear));
		TestFalse(TEXT("not the payer's"), Owns(Key(), Spear));
	});

	It("Item slots lists each member's pouch with the next slot's price, and greys one the wallet can't pay or that is full", [this]()
	{
		if (!Inventory) return;
		FVendorScreenPage Page = WoRVendorScreen::BuildItemSlotsPage(World(), Payer());
		if (!TestEqual(TEXT("a row per member"), Page.Rows.Num(), 1)) return;
		TestEqual(TEXT("the row is the member's"), Page.Rows[0].Member, Key());
		TestEqual(TEXT("the pouch's slots"), Page.Rows[0].Slots, InventoryConstants::ITEM_SLOTS_START);
		TestEqual(TEXT("the most it can have"), Page.Rows[0].SlotsMax, InventoryConstants::ITEM_SLOTS_MAX);
		TestFalse(TEXT("an empty wallet is refused with the reason"), Page.Rows[0].Refusal.IsEmpty());
		TestFalse(TEXT("and still shows the price"), Page.Rows[0].Pay.IsEmpty());
		TestFalse(TEXT("the tab says what a slot is"), Page.Intro.IsEmpty());

		Fund();
		Page = WoRVendorScreen::BuildItemSlotsPage(World(), Payer());
		TestTrue(TEXT("a funded wallet can buy"), Page.Rows[0].Refusal.IsEmpty());
		TestEqual(TEXT("the slot after this one is priced too"), Page.Rows[0].Details.Num(), 1);
		TestFalse(TEXT("what the pouch will hold"), Page.Rows[0].Note.IsEmpty());

		for (int32 Slot = InventoryConstants::ITEM_SLOTS_START; Slot < InventoryConstants::ITEM_SLOTS_MAX; ++Slot)
		{
			Pool->AddItemSlot(Key());
		}
		Page = WoRVendorScreen::BuildItemSlotsPage(World(), Payer());
		TestEqual(TEXT("a full pouch"), Page.Rows[0].Slots, InventoryConstants::ITEM_SLOTS_MAX);
		TestFalse(TEXT("is refused with the reason"), Page.Rows[0].Refusal.IsEmpty());
		TestTrue(TEXT("and prices no further slot"), Page.Rows[0].Details.IsEmpty());
	});

	It("Item slots: A asks, Back cancels, and the second A buys one slot for the focused member", [this]()
	{
		if (!Inventory) return;
		UCharacterData *Friend = nullptr;
		if (!TestNotNull(TEXT("a second member"), AddMember(TEXT("Screen friend"), Friend))) return;
		const FName FriendKey = UPoolSubsystem::GetCharacterKey(Friend);
		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::ItemSlots, EMerchantType::Jeweler);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		TestTrue(TEXT("on Item slots"), Screen->GetTab() == EVendorScreenTab::ItemSlots);
		if (!TestEqual(TEXT("a row per member"), Screen->GetPage().Rows.Num(), 2)) return;
		Screen->MoveMember(1);
		TestEqual(TEXT("the rows are the members: no character tab to change"), Screen->GetMemberIndex(), 0);

		const int32 Before = Money();
		Screen->SelectRow(1);
		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		TestEqual(TEXT("nothing spent yet"), Money(), Before);
		Screen->PressBack();
		TestFalse(TEXT("Back cancels the question"), Screen->IsConfirming());
		Screen->Confirm();
		AnswerYes(Screen);
		TestEqual(TEXT("the friend's pouch has one more slot"), Pool->GetItemSlotCount(FriendKey), InventoryConstants::ITEM_SLOTS_START + 1);
		TestEqual(TEXT("the member's pouch is as it was"), Pool->GetItemSlotCount(Key()), InventoryConstants::ITEM_SLOTS_START);
		TestEqual(TEXT("the payer's wallet paid the price"), Money(), Before - ItemSlotUpgrade::GetPrice(InventoryConstants::ITEM_SLOTS_START));
		TestEqual(TEXT("the row shows the new slot"), Screen->GetPage().Rows[1].Slots, InventoryConstants::ITEM_SLOTS_START + 1);
		TestFalse(TEXT("the screen says what happened"), Screen->GetStatus().IsEmpty());

		Wallet()->Spend(ECurrencyType::Prisms, Money());
		Screen->MoveTab(1);
		Screen->MoveTab(-1);
		Screen->Confirm();
		TestFalse(TEXT("a pouch the wallet can't pay asks nothing"), Screen->IsConfirming());
		TestFalse(TEXT("the row is refused"), Screen->GetPage().Rows[0].Refusal.IsEmpty());
		TestEqual(TEXT("and says why"), Screen->GetStatus().ToString(), Screen->GetPage().Rows[0].Refusal.ToString());
	});

	It("Repair: lists each worn piece with its price; A asks and the second A repairs it; X asks and the second X repairs the rest", [this]()
	{
		if (!Inventory) return;
		FCarriedGearState &Gear = Party->Members[0].CarriedGear;
		Gear.bCarried = true;
		for (const int32 Durability : {VENDOR_SCREEN_WORN, 0})
		{
			FCarriedAttachment &Carried = Gear.Attachments.AddDefaulted_GetRef();
			Carried.Attached.Kind = EAttachedItemKind::Crystal;
			Carried.Attached.Crystal = FCrystalAttachment(VENDOR_SCREEN_GEM, Durability);
		}
		const int32 WornCost = GearRepair::GetRepairCost(Gear.Attachments[0].Attached);
		const int32 AllCost = GearRepair::GetPartyRepairCost(*Party);
		Wallet()->Spend(ECurrencyType::Prisms, Money());

		FVendorScreenPage Page = WoRVendorScreen::BuildRepairPage(World(), Payer());
		if (!TestEqual(TEXT("a row per worn piece"), Page.Rows.Num(), 2)) return;
		TestTrue(TEXT("the broken one says so"), Page.Rows[1].bStateIsBad && !Page.Rows[1].State.IsEmpty());
		TestFalse(TEXT("an empty wallet is refused with the reason"), Page.Rows[0].Refusal.IsEmpty());
		TestFalse(TEXT("so is repairing everything"), Page.AllRefusal.IsEmpty());

		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Repair, EMerchantType::Spiritualist);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		TestTrue(TEXT("on Repair"), Screen->GetTab() == EVendorScreenTab::Repair);
		const int32 Before = Money();
		Screen->SelectRow(0);
		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		TestEqual(TEXT("nothing spent yet"), Money(), Before);
		AnswerYes(Screen);
		TestEqual(TEXT("the worn piece paid for"), Money(), Before - WornCost);
		TestEqual(TEXT("and at full"), Gear.Attachments[0].Attached.GetCurrentDurability(), Gear.Attachments[0].Attached.GetMaxDurability());
		TestEqual(TEXT("one row left"), Screen->GetPage().Rows.Num(), 1);

		Screen->PressRepairAll();
		TestTrue(TEXT("the first X asks"), Screen->IsConfirmingAll());
		Screen->PressRepairAll();
		TestFalse(TEXT("B-660: X on No answers No"), Screen->IsConfirmingAll());
		TestTrue(TEXT("B-660: and repairs nothing"), GearRepair::GetPartyRepairCost(*Party) > 0);
		Screen->PressRepairAll();
		Screen->PressBack();
		TestFalse(TEXT("Back cancels it"), Screen->IsConfirmingAll());
		Screen->PressRepairAll();
		AnswerYes(Screen);
		TestEqual(TEXT("the rest paid for"), Money(), Before - AllCost);
		TestEqual(TEXT("nothing left to repair"), GearRepair::GetPartyRepairCost(*Party), 0);
		TestTrue(TEXT("no rows left"), Screen->GetPage().Rows.IsEmpty());
	});

	It("Curses: lists each held curse with its price; A asks and the second A clears it", [this]()
	{
		if (!Inventory) return;
		UCurseSubsystem *Curses = TestWorld->GetSubsystem<UCurseSubsystem>();
		if (!TestNotNull(TEXT("curses"), Curses)) return;
		Curses->SetCurseAssets({});  // Q-390
		Curses->AddCurse(VENDOR_SCREEN_CURSE);
		FVendorScreenPage Page = WoRVendorScreen::BuildCursesPage(World(), Payer());
		if (!TestEqual(TEXT("a row per held curse"), Page.Rows.Num(), 1)) return;
		TestFalse(TEXT("an empty wallet is refused with the reason"), Page.Rows[0].Refusal.IsEmpty());
		TestFalse(TEXT("and still shows the price"), Page.Rows[0].Pay.IsEmpty());
		// S-47 (D-296.1)
		TestTrue(TEXT("says how long it lasts"), Page.Rows[0].Details.ContainsByPredicate([](const FLoadoutScreenDetail &Detail)
		{
			return Detail.Value.ToString() == TEXT("until cleansed");
		}));
		TestTrue(TEXT("the brands held go down by one"), Page.Rows[0].Changes.Num() > 0 && Page.Rows[0].Changes[0].Old.ToString() == TEXT("1") &&
														   Page.Rows[0].Changes[0].New.ToString() == TEXT("0"));
		TestEqual(TEXT("the tab reads Cleanse"), WoRVendorScreen::GetTabName(EVendorScreenTab::Curses).ToString(), FString(TEXT("Cleanse")));

		const UCurseData *Priced = GetDefault<UCurseData>();
		Wallet()->Add(Priced->GetClearCurrency(), Priced->GetClearPrice());
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Curses, EMerchantType::Spiritualist);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		TestTrue(TEXT("still held"), Curses->HasCurse(VENDOR_SCREEN_CURSE));
		AnswerYes(Screen);
		TestFalse(TEXT("the second A clears it"), Curses->HasCurse(VENDOR_SCREEN_CURSE));
		TestEqual(TEXT("for its price"), Wallet()->GetBalance(Priced->GetClearCurrency()), 0);
		TestTrue(TEXT("no rows left"), Screen->GetPage().Rows.IsEmpty());
	});

	It("Merge: a row per crystal kind at the highest tier it makes; Left / Right picks the tier; the second A merges", [this]()
	{
		if (!Inventory) return;
		Pool->CarryOrStore(Key(), VENDOR_SCREEN_GEM, VENDOR_SCREEN_MERGE_F_COUNT);
		FVendorScreenPage Page = WoRVendorScreen::BuildMergePage(World(), Key(), {});
		if (!TestEqual(TEXT("a row per crystal kind"), Page.Rows.Num(), 1)) return;
		TestTrue(TEXT("aims at the highest tier it can make"), Page.Rows[0].Row.Item == FCrystalId(VENDOR_SCREEN_GEM.Type, EItemTier::D_Tier));
		TestEqual(TEXT("uses, makes, change back"), Page.Rows[0].Details.Num(), 3);
		Wallet()->Spend(ECurrencyType::Prisms, Money());
		Page = WoRVendorScreen::BuildMergePage(World(), Key(), {});
		TestFalse(TEXT("an empty wallet is refused with the reason"), Page.Rows[0].Refusal.IsEmpty());
		TestTrue(TEXT("the same reason the merge gives"),
				 Page.Rows[0].Refusal.EqualTo(UEconomyService::GetMergeRefusal(Payer(), VENDOR_SCREEN_GEM.Type, EItemTier::D_Tier)));

		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Merge, EMerchantType::Spiritualist);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->MoveMergeTarget(-1);
		TestTrue(TEXT("Left: one tier down"), Screen->GetPage().Rows[0].Row.Item.Tier == EItemTier::E_Tier);
		Screen->MoveMergeTarget(-1);
		TestTrue(TEXT("past E it wraps to S"), Screen->GetPage().Rows[0].Row.Item.Tier == EItemTier::S_Tier);
		TestFalse(TEXT("S is out of reach, with the reason"), Screen->GetPage().Rows[0].Refusal.IsEmpty());
		Screen->MoveMergeTarget(1);
		const int32 Before = Money();
		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		AnswerYes(Screen);
		const FCrystalId MadeE(VENDOR_SCREEN_GEM.Type, EItemTier::E_Tier);
		TestEqual(TEXT("one E made"), Pool->GetCarriedCount(Key(), MadeE), 1);
		TestEqual(TEXT("two F used"), Pool->GetCarriedCount(Key(), VENDOR_SCREEN_GEM), VENDOR_SCREEN_MERGE_F_COUNT - 2);
		TestEqual(TEXT("for the merge's price"), Money(), Before - EconomyYield::GetMergeCostForTier(EItemTier::E_Tier));
	});

	It("B-616 Upgrade: aims at the next tier; a jump costs every step; Y / R picks the tier (B-616b); the second A raises it; S is refused", [this]()
	{
		if (!Inventory) return;
		const FGuid DaggerId = IdOf(Dagger);
		FWeaponInventoryEntry *Owned = Inventory->FindOwnedWeapon(DaggerId);
		if (!TestNotNull(TEXT("the dagger is owned"), Owned)) return;
		const int32 FromValue = TierHelpers::GetTierValue(Owned->Tier);
		if (!TestTrue(TEXT("room for a two-tier jump"), FromValue + 2 <= TierHelpers::GetTierValue(EItemTier::S_Tier))) return;
		const EItemTier From = Owned->Tier;
		const EItemTier Next = TierHelpers::GetTierFromValue(FromValue + 1);
		const EItemTier Jump = TierHelpers::GetTierFromValue(FromValue + 2);
		const int32 JumpCost = EconomyYield::GetTierUpCostForTier(From) + EconomyYield::GetTierUpCostForTier(Next);
		TestEqual(TEXT("a jump costs every single step on the way"), WoRVendorScreen::GetUpgradeCost(From, Jump), JumpCost);
		TestEqual(TEXT("nothing to pay going nowhere"), WoRVendorScreen::GetUpgradeCost(Jump, From), 0);
		TestTrue(TEXT("past S the target wraps to the next tier"), WoRVendorScreen::StepUpgradeTarget(From, EItemTier::S_Tier, 1) == Next);
		TestTrue(TEXT("a piece at S stays at S"), WoRVendorScreen::StepUpgradeTarget(EItemTier::S_Tier, EItemTier::S_Tier, 1) == EItemTier::S_Tier);

		Wallet()->Spend(ECurrencyType::GearEssence, Wallet()->GetBalance(ECurrencyType::GearEssence));
		FVendorScreenPage Page = WoRVendorScreen::BuildUpgradePage(World(), Key(), {});
		int32 Row = FindGear(Page, DaggerId);
		if (!TestTrue(TEXT("the dagger is a row"), Row != INDEX_NONE)) return;
		TestTrue(TEXT("aims at the next tier"), Page.Rows[Row].UpgradeTo == Next);
		TestFalse(TEXT("its cost is shown"), Page.Rows[Row].Pay.IsEmpty());
		TestFalse(TEXT("an empty wallet is refused with the reason"), Page.Rows[Row].Refusal.IsEmpty());

		Wallet()->Add(ECurrencyType::GearEssence, VENDOR_SCREEN_WALLET);
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Upgrade);
		if (!TestNotNull(TEXT("screen created"), Screen) || !TestTrue(TEXT("opens on Upgrade"), Screen->GetTab() == EVendorScreenTab::Upgrade)) return;
		Row = FindGear(Screen->GetPage(), DaggerId);
		if (!TestTrue(TEXT("the dagger is a row on the screen"), Row != INDEX_NONE)) return;
		Screen->SelectRow(Row);
		Screen->PressSecond();
		TestTrue(TEXT("Y / R: one tier further"), Screen->GetPage().Rows[Row].UpgradeTo == Jump);
		TestEqual(TEXT("Details: tier, what it dismantles for, the wallet before and after"), Screen->GetPage().Rows[Row].Changes.Num(), 3);
		const int32 Before = Wallet()->GetBalance(ECurrencyType::GearEssence);
		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		TestTrue(TEXT("nothing raised yet"), Inventory->FindOwnedWeapon(DaggerId)->Tier == From);
		AnswerYes(Screen);
		TestTrue(TEXT("the second A raises it to the target"), Inventory->FindOwnedWeapon(DaggerId)->Tier == Jump);
		TestEqual(TEXT("for every step's cost"), Wallet()->GetBalance(ECurrencyType::GearEssence), Before - JumpCost);

		Inventory->FindOwnedWeapon(DaggerId)->Tier = EItemTier::S_Tier;
		Page = WoRVendorScreen::BuildUpgradePage(World(), Key(), {});
		Row = FindGear(Page, DaggerId);
		TestTrue(TEXT("a piece at S is refused with the reason"), Row != INDEX_NONE && !Page.Rows[Row].Refusal.IsEmpty());
	});

	It("S-69 (D-303): the run-start rest spot's Upgrade service has the hub's gear Upgrade, Skill upgrade and Merge, and raises an owned piece at the hub's price", [this]()
	{
		if (!Inventory) return;
		const TArray<EVendorScreenTab> Expected = {EVendorScreenTab::Upgrade, EVendorScreenTab::SkillUpgrade, EVendorScreenTab::Merge};
		TestTrue(TEXT("three tabs, the hub's own pages"), WoRVendorScreen::GetTabs(EMerchantType::RunUpgrades) == Expected);
		TestFalse(TEXT("the gear and skill tabs read apart"),
				  WoRVendorScreen::GetTabName(EVendorScreenTab::Upgrade).EqualTo(WoRVendorScreen::GetTabName(EVendorScreenTab::SkillUpgrade)));
		TestEqual(TEXT("its row and title read Upgrade"), WoRGameNames::GetMerchantTypeName(EMerchantType::RunUpgrades).ToString(), FString(TEXT("Upgrade")));
		bool bInRange = false;
		for (const EMerchantType Vendor : TEnumRange<EMerchantType>())
		{
			bInRange |= Vendor == EMerchantType::RunUpgrades;
		}
		TestFalse(TEXT("not a hub merchant: past the merchants' range"), bInRange);

		const FGuid DaggerId = IdOf(Dagger);
		const FWeaponInventoryEntry *Owned = Inventory->FindOwnedWeapon(DaggerId);
		if (!TestTrue(TEXT("an owned dagger below S"), Owned && Owned->Tier != EItemTier::S_Tier)) return;
		const EItemTier From = Owned->Tier;
		const EItemTier Next = TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(From) + 1);
		Wallet()->Add(ECurrencyType::GearEssence, VENDOR_SCREEN_WALLET);
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Upgrade, EMerchantType::RunUpgrades);
		if (!TestNotNull(TEXT("screen created"), Screen) || !TestTrue(TEXT("opens on Upgrade"), Screen->GetTab() == EVendorScreenTab::Upgrade)) return;
		const int32 Row = FindGear(Screen->GetPage(), DaggerId);
		if (!TestTrue(TEXT("the dagger is a row"), Row != INDEX_NONE)) return;
		Screen->SelectRow(Row);
		const int32 Before = Wallet()->GetBalance(ECurrencyType::GearEssence);
		Screen->Confirm();
		AnswerYes(Screen);
		TestTrue(TEXT("raised one tier"), Inventory->FindOwnedWeapon(DaggerId)->Tier == Next);
		TestEqual(TEXT("for the hub's price"), Wallet()->GetBalance(ECurrencyType::GearEssence), Before - WoRVendorScreen::GetUpgradeCost(From, Next));
		Screen->MoveTab(1);
		TestTrue(TEXT("then Skill upgrade"), Screen->GetTab() == EVendorScreenTab::SkillUpgrade);
		Screen->MoveTab(1);
		TestTrue(TEXT("then Merge"), Screen->GetTab() == EVendorScreenTab::Merge);
	});

	It("S-33i (Q-S69 point 1): the gear Upgrade page lists the member's own apparel and raises it; another member's apparel is not theirs to raise", [this]()
	{
		if (!Inventory || !TestNotNull(TEXT("Pool"), Pool)) return;
		UApparelData *Coat = NewObject<UApparelData>(GetTransientPackage());
		Coat->Tier = EItemTier::F_Tier;
		const FGuid CoatId = Pool->AddApparelToPool(FApparelEntry::CreateFromApparel(Coat), Key());
		const FGuid TheirsId = Pool->AddApparelToPool(FApparelEntry::CreateFromApparel(Coat), FName(TEXT("VendorScreenOther")));
		const EItemTier Next = TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(EItemTier::F_Tier) + 1);
		Wallet()->Add(ECurrencyType::GearEssence, VENDOR_SCREEN_WALLET);

		const FVendorScreenPage Page = WoRVendorScreen::BuildUpgradePage(World(), Key(), {});
		const int32 Row = FindGear(Page, CoatId);
		if (!TestTrue(TEXT("the coat is a row"), Row != INDEX_NONE)) return;
		TestTrue(TEXT("aims at the next tier"), Page.Rows[Row].UpgradeTo == Next);
		TestEqual(TEXT("Details: tier and the wallet (apparel isn't dismantled)"), Page.Rows[Row].Changes.Num(), 2);
		TestEqual(TEXT("another member's coat is not a row"), FindGear(Page, TheirsId), INDEX_NONE);

		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Upgrade, EMerchantType::RunUpgrades);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->SelectRow(FindGear(Screen->GetPage(), CoatId));
		const int32 Before = Wallet()->GetBalance(ECurrencyType::GearEssence);
		Screen->Confirm();
		AnswerYes(Screen);
		TestTrue(TEXT("raised one tier"), Pool->FindApparelInPool(CoatId)->Tier == Next);
		TestEqual(TEXT("for the hub's price"), Wallet()->GetBalance(ECurrencyType::GearEssence), Before - WoRVendorScreen::GetUpgradeCost(EItemTier::F_Tier, Next));

		UEconomyService *Economy = TestWorld->GetSubsystem<UEconomyService>();
		if (!TestNotNull(TEXT("Economy"), Economy)) return;
		TestFalse(TEXT("another member's coat is refused"), Economy->LevelUpApparel(Inventory->GetOwner(), TheirsId));
		TestTrue(TEXT("and stays F"), Pool->FindApparelInPool(TheirsId)->Tier == EItemTier::F_Tier);
	});

	It("B-616b (Q-616b): Buy is a tile grid under filters; the arrows move, Up reaches the filters, A adds and Y / R takes one back", [this]()
	{
		if (!Inventory) return;
		Fund();
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::Buy);
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		TestTrue(TEXT("Buy is a grid"), Screen->IsTileGrid());
		const TArray<FVendorGridFilter> &Filters = Screen->GetFilters();
		if (!TestEqual(TEXT("All, the spear's weapon type, the gems"), Filters.Num(), 3)) return;
		TestTrue(TEXT("the first filter is All"), Filters[0].IsAll());
		TestEqual(TEXT("All shows every line"), Screen->GetShownRows().Num(), Screen->GetPage().Rows.Num());

		Screen->SelectRow(VENDOR_SCREEN_SPEAR_ROW);
		Screen->MoveInGrid(1, 0);
		TestEqual(TEXT("Right: the next tile"), Screen->GetSelectedRow(), static_cast<int32>(VENDOR_SCREEN_GEM_ROW));
		Screen->MoveInGrid(0, -1);
		TestTrue(TEXT("Up off the top row: the filters"), Screen->IsOnFilters());
		Screen->MoveInGrid(1, 0);
		TestEqual(TEXT("Right on the filters picks the next"), Screen->GetFilterIndex(), 1);
		const FVendorGridFilter Picked = Filters[1];
		TestEqual(TEXT("one kind: one tile"), Screen->GetShownRows().Num(), 1);
		for (const int32 Shown : Screen->GetShownRows())
		{
			TestTrue(TEXT("each tile passes the filter"), WoRVendorScreen::PassesFilter(Screen->GetPage().Rows[Shown], Picked));
		}
		TestTrue(TEXT("the lit line is a shown tile"), Screen->GetShownRows().Contains(Screen->GetSelectedRow()));
		Screen->MoveInGrid(0, 1);
		TestFalse(TEXT("Down: back to the tiles"), Screen->IsOnFilters());
		Screen->PickFilter(0);
		TestEqual(TEXT("All again"), Screen->GetShownRows().Num(), Screen->GetPage().Rows.Num());

		Screen->SelectRow(VENDOR_SCREEN_GEM_ROW);
		Screen->Confirm();
		const int32 OneLine = Screen->GetPage().Rows[VENDOR_SCREEN_GEM_ROW].Row.Count;
		TestEqual(TEXT("A: the line in the cart"), OneLine, VENDOR_SCREEN_GEM_COUNT);
		Screen->Confirm();
		TestEqual(TEXT("two A: twice"), Screen->GetPage().Rows[VENDOR_SCREEN_GEM_ROW].Row.Count, 2 * OneLine);
		Screen->PressSecond();
		TestEqual(TEXT("Y / R takes one line back"), Screen->GetPage().Rows[VENDOR_SCREEN_GEM_ROW].Row.Count, OneLine);

		UVendorScreenWidget *Slots = OpenScreen(EVendorScreenTab::ItemSlots, EMerchantType::Jeweler);
		if (!TestNotNull(TEXT("item slots screen"), Slots)) return;
		TestFalse(TEXT("Item slots stays a list"), Slots->IsTileGrid());
		TestTrue(TEXT("and has no filters"), Slots->GetFilters().IsEmpty());
	});

	It("B-616c (Q-616c): the Combat Master's Upgrade lists the learned skills one tier up; A asks, the second A raises it in the pool; S is refused", [this]()
	{
		if (!Inventory) return;
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Name = TEXT("Screen bolt");
		Spell->Element = ESpellElement::None;
		Spell->Tier = EItemTier::F_Tier;
		if (!Pool->HasBankedSkills(Key()))
		{
			Pool->BankSkills(Key(), {}, {});
		}
		if (!TestTrue(TEXT("the member learns the spell"), Pool->LearnSkillCopy(Key(), Spell))) return;
		const auto PoolTier = [this, Spell]()
		{
			const FPoolSkills *Skills = Pool->FindSkills(Key());
			const FSpellInstance *Entry = Skills ? Skills->Spells.FindByPredicate([Spell](const FSpellInstance &Each) { return Each.Spell == Spell; }) : nullptr;
			return Entry ? Entry->Tier : EItemTier::S_Tier;
		};
		const auto FindSpell = [Spell](const FVendorScreenPage &Page)
		{
			return Page.Rows.IndexOfByPredicate([Spell](const FVendorScreenRow &Each) { return Each.Skill.Get() == Spell; });
		};
		const EItemTier From = PoolTier();
		const EItemTier Next = TierHelpers::GetTierFromValue(TierHelpers::GetTierValue(From) + 1);

		Wallet()->Spend(ECurrencyType::GearEssence, Wallet()->GetBalance(ECurrencyType::GearEssence));
		FVendorScreenPage Page = WoRVendorScreen::BuildSkillUpgradePage(World(), Key());
		int32 Row = FindSpell(Page);
		if (!TestTrue(TEXT("the spell is a tile"), Row != INDEX_NONE)) return;
		TestTrue(TEXT("aims one tier up"), Page.Rows[Row].UpgradeTo == Next);
		TestFalse(TEXT("its cost is shown"), Page.Rows[Row].Pay.IsEmpty());
		TestFalse(TEXT("an empty wallet is refused with the reason"), Page.Rows[Row].Refusal.IsEmpty());

		Wallet()->Add(ECurrencyType::GearEssence, VENDOR_SCREEN_WALLET);
		UVendorScreenWidget *Screen = OpenScreen(EVendorScreenTab::SkillUpgrade, EMerchantType::CombatMaster);
		if (!TestNotNull(TEXT("screen created"), Screen) || !TestTrue(TEXT("opens on the skills' Upgrade"), Screen->GetTab() == EVendorScreenTab::SkillUpgrade)) return;
		TestTrue(TEXT("a tile grid"), Screen->IsTileGrid());
		Row = FindSpell(Screen->GetPage());
		if (!TestTrue(TEXT("the spell is a tile on the screen"), Row != INDEX_NONE)) return;
		Screen->SelectRow(Row);
		const int32 Before = Wallet()->GetBalance(ECurrencyType::GearEssence);
		Screen->Confirm();
		TestTrue(TEXT("the first A asks"), Screen->IsConfirming());
		TestTrue(TEXT("nothing raised yet"), PoolTier() == From);
		AnswerYes(Screen);
		TestTrue(TEXT("the second A raises it one tier in the pool"), PoolTier() == Next);
		TestEqual(TEXT("for one step's Dormant Essence"), Wallet()->GetBalance(ECurrencyType::GearEssence), Before - EconomyYield::GetTierUpCostForTier(From));

		FPoolSkills AtS = *Pool->FindSkills(Key());
		for (FSpellInstance &Each : AtS.Spells)
		{
			Each.Tier = Each.Spell == Spell ? EItemTier::S_Tier : Each.Tier;
		}
		Pool->SetSkills(Key(), AtS.Spells, AtS.Abilities);
		Page = WoRVendorScreen::BuildSkillUpgradePage(World(), Key());
		Row = FindSpell(Page);
		TestTrue(TEXT("a skill at S is refused with the reason"), Row != INDEX_NONE && !Page.Rows[Row].Refusal.IsEmpty());
	});

	It("B-616c: LevelUpPoolSkill raises an ability, charges an elemental spell its half Elemental, and refuses a skill not learned", [this]()
	{
		if (!Inventory) return;
		UEconomyService *Economy = TestWorld->GetSubsystem<UEconomyService>();
		if (!TestNotNull(TEXT("economy"), Economy)) return;
		UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
		Ability->Name = TEXT("Screen strike");
		Ability->Tier = EItemTier::F_Tier;
		USpellData *FireSpell = NewObject<USpellData>(GetTransientPackage());
		FireSpell->Name = TEXT("Screen flame");
		FireSpell->Element = ESpellElement::Fire;
		FireSpell->Tier = EItemTier::F_Tier;
		USpellData *Unlearned = NewObject<USpellData>(GetTransientPackage());
		if (!Pool->HasBankedSkills(Key()))
		{
			Pool->BankSkills(Key(), {}, {});
		}
		if (!TestTrue(TEXT("learns the ability"), Pool->LearnSkillCopy(Key(), Ability)) || !TestTrue(TEXT("learns the fire spell"), Pool->LearnSkillCopy(Key(), FireSpell))) return;
		Wallet()->Add(ECurrencyType::GearEssence, VENDOR_SCREEN_WALLET);
		Wallet()->Add(ECurrencyType::ElementalEssence, VENDOR_SCREEN_WALLET);
		const FPoolSkills *Skills = Pool->FindSkills(Key());
		const EItemTier AbilityFrom = Skills->Abilities.FindByPredicate([Ability](const FAbilityInstance &Each) { return Each.Ability == Ability; })->Tier;
		const EItemTier SpellFrom = Skills->Spells.FindByPredicate([FireSpell](const FSpellInstance &Each) { return Each.Spell == FireSpell; })->Tier;

		TestTrue(TEXT("the ability is raised"), Economy->LevelUpPoolSkill(Payer(), Key(), Ability));
		Skills = Pool->FindSkills(Key());
		TestEqual(TEXT("one tier up in the pool"), TierHelpers::GetTierValue(Skills->Abilities.FindByPredicate([Ability](const FAbilityInstance &Each) { return Each.Ability == Ability; })->Tier),
				  TierHelpers::GetTierValue(AbilityFrom) + 1);

		const int32 ElementalBefore = Wallet()->GetBalance(ECurrencyType::ElementalEssence);
		TestTrue(TEXT("the fire spell is raised"), Economy->LevelUpPoolSkill(Payer(), Key(), FireSpell));
		TestEqual(TEXT("for half its Dormant Essence in Elemental"), Wallet()->GetBalance(ECurrencyType::ElementalEssence),
				  ElementalBefore - EconomyYield::GetElementalCoCost(EconomyYield::GetTierUpCostForTier(SpellFrom)));

		TestFalse(TEXT("a skill not learned is refused"), Economy->LevelUpPoolSkill(Payer(), Key(), Unlearned));
	});
}

#endif
