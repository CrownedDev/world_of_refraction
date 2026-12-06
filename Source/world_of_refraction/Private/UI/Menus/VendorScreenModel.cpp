
#include "UI/Menus/VendorScreenModel.h"

#include "Character/CharacterDataComponent.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/CurrencyWallet.h"
#include "Currency/EconomyService.h"
#include "Currency/EconomyYield.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/EquipmentDataBase.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/GearGive.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemSlotUpgrade.h"
#include "Loadout/CarriedGearState.h"
#include "Loadout/FLoadoutSlot.h"
#include "Memory/CurseData.h"
#include "Memory/CurseSubsystem.h"
#include "Merchant/MerchantInteractable.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Trial/PrebuiltFindData.h"
#include "Trial/TrialLoot.h"
#include "Pool/PoolSubsystem.h"
#include "Hub/PortalShop.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Hub/CurseClearWidget.h"
#include "UI/Menus/InventoryScreenModel.h"
#include "UI/Menus/LoadoutV2Model.h"
#include "UI/WoRIconTable.h"
#include "Equipment/Apparel/ApparelData.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRVendorScreen"

namespace VendorScreenBuild
{
	constexpr int32 ChipCount = 2;

	UEconomyService *EconomyOf(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UEconomyService>() : nullptr;
	}

	FText CostText(const FPurchaseCost &Cost, ECurrencyType Place, bool bMoneyOnly = false)
	{
		TArray<FText> Parts;
		for (const ECurrencyType Balance : PurchaseCostBalances::CHARGED)
		{
			const int32 Amount = Cost.Get(Balance);
			if (Balance == ECurrencyType::Prisms || (Amount > 0 && !bMoneyOnly))
			{
				Parts.Add(FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber(Amount),
										WoRGameNames::GetCurrencyName(PurchaseCostBalances::PaidFrom(Balance, Place))));
			}
		}
		return FText::Join(LOCTEXT("CostSeparator", ", "), Parts);
	}

	bool SameStockLine(const FMerchantStockEntry &A, const FMerchantStockEntry &B)
	{
		return A.IsAssetEntry() ? A.Asset == B.Asset : B.IsCrystalEntry() && A.Crystal == B.Crystal;
	}

	TArray<FMerchantStockEntry> AllStock(const TArray<FVendorCartLine> &Cart)
	{
		TArray<FMerchantStockEntry> Stock;
		for (const FVendorCartLine &Line : Cart)
		{
			Stock.Add(Line.Stock);
		}
		return Stock;
	}

	TArray<FMerchantStockEntry> StockFor(const TArray<FVendorCartLine> &Cart, FName For)
	{
		TArray<FMerchantStockEntry> Stock;
		for (const FVendorCartLine &Line : Cart)
		{
			if (Line.For == For)
			{
				Stock.Add(Line.Stock);
			}
		}
		return Stock;
	}

	FText KindWithElement(const FText &Kind, ESpellElement Element)
	{
		return Element == ESpellElement::None ? Kind : FText::Format(LOCTEXT("KindAndElement", "{0} · {1}"), Kind, WoRGameNames::GetElementName(Element));
	}

	FText ComparePower(UWorld *World, const UWeaponData &Stock, FName Member)
	{
		const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		if (!Inventory || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
		{
			return FText::GetEmpty();
		}
		const FCombatLoadout &Loadout = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		const UWeaponData *Worn = Loadout.PrimarySlotType == EPrimarySlotType::Weapon ? Loadout.PrimaryWeapon.WeaponEntry.Weapon : nullptr;
		if (!Worn || Worn->Power <= 0 || Stock.Power <= 0)
		{
			return FText::GetEmpty();
		}
		FNumberFormattingOptions Signed;
		Signed.AlwaysSign = true;
		return FText::Format(LOCTEXT("ComparePower", "{0} Power vs {1}"), FText::AsNumber(Stock.Power - Worn->Power, &Signed),
							 FText::FromString(Worn->GetDisplayName()));
	}

	void CopyIcons(const FInventoryScreenTile &Tile, FVendorScreenRow &Line)
	{
		Line.Icon = Tile.Icon;
		// S-31c: gear shows the hex badge here as on the buy tabs (the Inventory screen's gear tiles keep their letter)
		Line.bTierBadge = Tile.bTierBadge || Tile.Kind == EInventoryScreenKind::Weapon || Tile.Kind == EInventoryScreenKind::Adapter;
		Line.TierValue = Tile.TierValue;
		Line.EffectIcon = Tile.EffectIcon;
	}

	// S-31b: the mockup's rows as v6's gear view reads them (LoadoutV6Model.cpp, BuildTileView): v2's numbers, then Speed and Cells
	TArray<FLoadoutScreenDetail> MakeGearStats(const TArray<FLoadoutV2DetailLine> &Lines, const UWeaponData *Weapon, int32 Cells)
	{
		TArray<FLoadoutScreenDetail> Stats;
		for (const FLoadoutV2DetailLine &Line : Lines)
		{
			if (Line.Kind == ELoadoutV2DetailKind::Stat && !Line.Value.IsEmpty())
			{
				Stats.Add({Line.Label, Line.Value});
			}
		}
		if (Weapon)
		{
			// shortcut: as v6, a weapon's speed is its action speed bonus; "—" without one, until gear gets a speed stat
			const int32 Speed = Weapon->BaseStatBonus.BonusActionSpeed;
			Stats.Add({LOCTEXT("StatSpeed", "Speed"), Speed > 0	  ? FText::Format(LOCTEXT("StatPlus", "+{0}"), Speed)
													  : Speed < 0 ? FText::AsNumber(Speed)
																  : LOCTEXT("StatSpeedNone", "—")});
		}
		Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(Cells)});
		return Stats;
	}

	FVendorScreenRow MakeStockRow(UWorld *World, const FMerchantStockEntry &Entry, FName Member, bool bGearStats = false)
	{
		FVendorScreenRow Line;
		Line.Stock = Entry;
		UPrimaryDataAsset *Asset = Entry.Asset;
		if (Entry.IsCrystalEntry())
		{
			WoRInventoryVerbs::FInventoryRow Stack;
			Stack.Item = Entry.Crystal;
			Stack.Count = Entry.Count;
			const FInventoryScreenTile Tile = WoRInventoryScreen::BuildStackTile(Stack);
			Line.Name = Tile.Name;
			Line.Tier = Tile.Tier;
			Line.KindLine = Tile.KindLine;
			Line.Element = Tile.Element;
			Line.Note = Tile.Note;
			CopyIcons(Tile, Line);
		}
		else if (const USkillDataBase *Skill = Cast<USkillDataBase>(Asset))
		{
			// TODO: skill and evolution names are FString assets; FText with B-127 (D-061).
			const USpellData *Spell = Cast<USpellData>(Skill);
			Line.Name = FText::FromString(Skill->Name);
			Line.Tier = WoRGameNames::GetTierLetter(Skill->Tier);
			Line.Element = Spell ? Spell->Element : ESpellElement::None;
			Line.KindLine = Spell ? KindWithElement(LOCTEXT("KindSpell", "Spell"), Line.Element) : LOCTEXT("KindAbility", "Ability");
			Line.Note = FText::FromString(Skill->Description);
		}
		else if (const UEvolutionItemData *Evolution = Cast<UEvolutionItemData>(Asset))
		{
			Line.Name = FText::FromString(Evolution->ItemName);
			Line.Tier = WoRGameNames::GetTierLetter(Evolution->Tier);
			Line.Element = Evolution->GetAssociatedElement();
			Line.KindLine = KindWithElement(LOCTEXT("KindEvolution", "Evolution"), Line.Element);
			Line.Icon.Kind = EWoRIconKind::LooseGem;  // D-256
			Line.Icon.Element = Line.Element;
			Line.Icon.Name = Line.Name;
			Line.bTierBadge = true;
			Line.TierValue = Evolution->Tier;
			Line.Note = FText::FromString(Evolution->Description);
		}
		else
		{
			// D-224, D-226
			const UPrebuiltFindData *Prebuilt = Cast<UPrebuiltFindData>(Asset);
			UPrimaryDataAsset *Piece = Prebuilt ? Prebuilt->Piece.Get() : Asset;
			FLoadoutSlot Slot;
			UWeaponData *Weapon = Cast<UWeaponData>(Piece);
			FWeaponInventoryEntry WeaponEntry;
			FRingInventoryEntry AdapterEntry;
			if (Weapon)
			{
				WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Weapon);
				Slot.Gear = FGearInstance::FromWeaponEntry(WeaponEntry);
			}
			else if (URingData *Adapter = Cast<URingData>(Piece))
			{
				AdapterEntry = FRingInventoryEntry::CreateFromRing(Adapter);
				Slot.Gear = FGearInstance::FromRingEntry(AdapterEntry);
			}
			if (Slot.IsEmpty())
			{
				Line.Name = FText::FromString(GetNameSafe(Asset));
				return Line;
			}
			const FLoadoutScreenRow Gear = WoRLoadoutScreen::BuildGearRow(Slot, ECharacterClass::Generic);
			Line.Name = Prebuilt ? TrialLoot::GetItemName(Prebuilt) : Gear.Name;
			Line.Tier = Gear.Tier;
			Line.KindLine = Gear.KindLine;
			Line.Element = Slot.Gear.AttachedItem.GetElement();
			if (Prebuilt)
			{
				Line.Element = Prebuilt->Crystal.Type != ECrystalType::None ? CrystalTypeHelpers::GetElement(Prebuilt->Crystal.Type)
							   : Prebuilt->Evolution								? Prebuilt->Evolution->GetAssociatedElement()
																					: Line.Element;
			}
			Line.Details = bGearStats ? MakeGearStats(Weapon ? WoRLoadoutV2::BuildWeaponPickDetails(WeaponEntry, /*bSimple=*/true)
															 : WoRLoadoutV2::BuildAdapterDetails(AdapterEntry, /*bSimple=*/true),
													  Weapon, Gear.Cost)
									  : Gear.Details;
			// S-31b: the v6 grid's tile, a picture and a tier badge (an adapter was a word)
			Line.bTierBadge = true;
			Line.TierValue = Slot.Gear.Tier;
			if (Weapon)
			{
				Line.Icon.Kind = EWoRIconKind::WeaponType;
				Line.Icon.WeaponType = Weapon->WeaponType;
				Line.Icon.Name = WoRGameNames::GetWeaponTypeName(Weapon->WeaponType);
			}
			else
			{
				Line.Icon = WoRIcons::MakeAdapterIcon(Line.Element, Line.Name);
				Line.Icon.Kind = EWoRIconKind::Ring;  // S-31c: on the shelf, a picture of the ring
			}
			const FText Compared = Weapon ? ComparePower(World, *Weapon, Member) : FText::GetEmpty();
			if (!Compared.IsEmpty())
			{
				Line.Details.Add({LOCTEXT("DetailCompared", "Compared"), Compared});
			}
		}
		if (Entry.Count > 1)
		{
			Line.KindLine = FText::Format(LOCTEXT("KindAndBundle", "{0} · x{1}"), Line.KindLine, FText::AsNumber(Entry.Count));
		}
		return Line;
	}

	FText BuyRefusal(UEconomyService &Economy, AActor *Payer, const FMerchantStockEntry &Entry, FName Member, const TArray<FVendorCartLine> &Cart)
	{
		TArray<FMerchantStockEntry> Theirs = StockFor(Cart, Member);
		Theirs.Add(Entry);
		const FText Refusal = Economy.GetPurchaseRefusal(Payer, Member, Theirs);
		if (!Refusal.IsEmpty())
		{
			return Refusal;
		}
		TArray<FMerchantStockEntry> Everything = AllStock(Cart);
		Everything.Add(Entry);
		return UEconomyService::GetAffordRefusal(Payer, Economy.PreviewCartCost(Everything));
	}

	const FInventoryScreenTile *FindTile(const TArray<FInventoryScreenTile> &Tiles, const WoRVendorServices::FVendorRow &Row)
	{
		return Tiles.FindByPredicate([&Row](const FInventoryScreenTile &Tile)
		{
			return Row.IsGear() ? Tile.Row.GearID == Row.GearID : Tile.IsStack() && Tile.Row.Item == Row.Item;
		});
	}
}

TArray<EVendorScreenTab> WoRVendorScreen::GetTabs(EMerchantType Vendor)
{
	switch (Vendor)
	{
	case EMerchantType::Blacksmith:
		return {EVendorScreenTab::Buy, EVendorScreenTab::Sell, EVendorScreenTab::Upgrade, EVendorScreenTab::Dismantle};  // Q-609
	case EMerchantType::Jeweler:
		return {EVendorScreenTab::Buy, EVendorScreenTab::Sell, EVendorScreenTab::ItemSlots};
	case EMerchantType::Spiritualist:
		return {EVendorScreenTab::Buy,	  EVendorScreenTab::Sell,	   EVendorScreenTab::Repair,
				EVendorScreenTab::Curses, EVendorScreenTab::Dismantle, EVendorScreenTab::Merge, EVendorScreenTab::Release};
	case EMerchantType::CombatMaster:
		return {EVendorScreenTab::Buy, EVendorScreenTab::SkillUpgrade};
	case EMerchantType::PortalShop:
		return {EVendorScreenTab::PortalBuy};  // S-31
	case EMerchantType::RunUpgrades:
		// S-69 (D-303): the hub's own pages, as the Blacksmith (Q-609), the Combat Master (Q-616c) and the Spiritualist (merge) run them
		return {EVendorScreenTab::Upgrade, EVendorScreenTab::SkillUpgrade, EVendorScreenTab::Merge};
	default:
		return {EVendorScreenTab::Buy};  // D-193
	}
}

FText WoRVendorScreen::GetTabName(EVendorScreenTab Tab)
{
	switch (Tab)
	{
	case EVendorScreenTab::Buy:
	case EVendorScreenTab::PortalBuy:
		return LOCTEXT("TabBuy", "Buy");
	case EVendorScreenTab::Sell:
		return WoRGameNames::GetVendorServiceName(EVendorService::Sell);
	case EVendorScreenTab::Dismantle:
		return WoRGameNames::GetVendorServiceName(EVendorService::Dismantle);
	case EVendorScreenTab::ItemSlots:
		return LOCTEXT("TabItemSlots", "Item slots");
	case EVendorScreenTab::Repair:
		return LOCTEXT("TabRepair", "Repair");
	case EVendorScreenTab::Curses:
		return LOCTEXT("TabCurses", "Cleanse");  // D-296.1
	case EVendorScreenTab::Merge:
		return LOCTEXT("TabMerge", "Merge");
	case EVendorScreenTab::Release:
		return LOCTEXT("TabRelease", "Release");
	case EVendorScreenTab::Upgrade:
		return LOCTEXT("TabUpgrade", "Upgrade");
	case EVendorScreenTab::SkillUpgrade:
		return LOCTEXT("TabSkillUpgrade", "Skill upgrade");  // S-69: told apart from gear's Upgrade where both show
	}
	return FText::GetEmpty();
}

bool WoRVendorScreen::GetService(EVendorScreenTab Tab, EVendorService &OutService)
{
	if (Tab != EVendorScreenTab::Sell && Tab != EVendorScreenTab::Dismantle)
	{
		return false;
	}
	OutService = Tab == EVendorScreenTab::Sell ? EVendorService::Sell : EVendorService::Dismantle;
	return true;
}

bool WoRVendorScreen::IsBuilt(EVendorScreenTab Tab)
{
	return true;  // D-193
}

FText WoRVendorScreen::GetVendorLine(EMerchantType Vendor)
{
	switch (Vendor)
	{
	case EMerchantType::Blacksmith:
		return LOCTEXT("LineBlacksmith", "weapons, augment stones");
	case EMerchantType::Jeweler:
		return LOCTEXT("LineJeweler", "adapters, item slots");
	case EMerchantType::Spiritualist:
		return LOCTEXT("LineSpiritualist", "evolutions, crystals, repairs");
	case EMerchantType::CombatMaster:
		return LOCTEXT("LineCombatMaster", "skills, skill upgrades");
	case EMerchantType::PortalShop:
		return LOCTEXT("LinePortalShop", "Entrance rest spot · for this run · goes to the inventory");
	case EMerchantType::RunUpgrades:
		return LOCTEXT("LineRunUpgrades", "Entrance rest spot · upgrade gear and skills, merge crystals");
	default:
		return FText::GetEmpty();
	}
}

FVendorScreenPage WoRVendorScreen::BuildPage(UWorld *World, EMerchantType Vendor, EVendorScreenTab Tab, FName Member)
{
	FVendorScreenPage Page;
	EVendorService Service;
	if (Tab == EVendorScreenTab::Buy)
	{
		return BuildBuyPage(World, nullptr, nullptr, Member, {});
	}
	if (Tab == EVendorScreenTab::PortalBuy)
	{
		return BuildPortalShopPage(World, nullptr);
	}
	if (Tab == EVendorScreenTab::ItemSlots)
	{
		return BuildItemSlotsPage(World, nullptr);
	}
	if (Tab == EVendorScreenTab::Repair)
	{
		return BuildRepairPage(World, nullptr);
	}
	if (Tab == EVendorScreenTab::Curses)
	{
		return BuildCursesPage(World, nullptr);
	}
	if (Tab == EVendorScreenTab::Release)
	{
		return BuildReleasePage(World, nullptr);
	}
	if (Tab == EVendorScreenTab::Merge)
	{
		return BuildMergePage(World, Member, {});
	}
	if (Tab == EVendorScreenTab::Upgrade)
	{
		return BuildUpgradePage(World, Member, {});
	}
	if (Tab == EVendorScreenTab::SkillUpgrade)
	{
		return BuildSkillUpgradePage(World, Member);
	}
	if (!GetService(Tab, Service))
	{
		Page.EmptyNote = LOCTEXT("NotBuilt", "This service isn't on this screen yet.");
		return Page;
	}
	TArray<FInventoryScreenTile> Tiles = WoRInventoryScreen::BuildPage(World, Member, EInventoryScreenTab::Gear).Tiles;
	Tiles.Append(WoRInventoryScreen::BuildPage(World, Member, EInventoryScreenTab::Pouch).Tiles);
	for (const WoRVendorServices::FVendorRow &Row : WoRVendorServices::GatherRows(World, Vendor, Service, Member))
	{
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.Row = Row;
		Line.Name = Row.Label;
		Line.KindLine = Row.IsEvolution() ? LOCTEXT("KindEvolution", "Evolution") : FText::GetEmpty();
		if (const FInventoryScreenTile *Tile = Row.IsEvolution() ? nullptr : VendorScreenBuild::FindTile(Tiles, Row))
		{
			Line.Name = Tile->Name;
			Line.Tier = Tile->Tier;
			Line.KindLine = Tile->KindLine;
			Line.Element = Tile->Element;
			VendorScreenBuild::CopyIcons(*Tile, Line);
		}
		Line.Pay = WoRVendorServices::GetPayText(World, Service, Row);
		Line.Refusal = WoRVendorServices::GetRefusal(World, Vendor, Service, Member, Row);
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = Service == EVendorService::Sell ? LOCTEXT("EmptySell", "Nothing of theirs to sell.")
														 : LOCTEXT("EmptyDismantle", "Nothing of theirs to dismantle.");
	}
	if (Service == EVendorService::Dismantle)
	{
		Page.Rule = LOCTEXT("RuleDismantle", "Dismantling is done in the hub, not during a run. What is dismantled is gone until you find it again.");
	}
	return Page;
}

FVendorScreenPage WoRVendorScreen::BuildBuyPage(UWorld *World, const UMerchantData *Merchant, AActor *Payer, FName Member, const TArray<FVendorCartLine> &Cart)
{
	using namespace VendorScreenBuild;

	FVendorScreenPage Page;
	UEconomyService *Economy = EconomyOf(World);
	if (Merchant && Economy)
	{
		const ECurrencyType Place = UEconomyService::GetPlaceCurrency(World);
		const UTrialRunSubsystem *Run = World->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>();
		const TArray<FMerchantStockEntry> Stock = Run ? Run->GetMerchantStock(Merchant) : Merchant->Stock;
		for (const FMerchantStockEntry &Entry : Stock)
		{
			if (!Entry.IsAssetEntry() && !Entry.IsCrystalEntry())
			{
				continue;
			}
			FVendorScreenRow &Line = Page.Rows.Add_GetRef(MakeStockRow(World, Entry, Member));
			const FPurchaseCost Cost = Economy->PreviewCartCost({Entry});
			Line.Pay = CostText(Cost, Place);
			const FText Money = CostText(Cost, Place, /*bMoneyOnly=*/true);
			Line.PayMoney = Money.EqualTo(Line.Pay) ? FText::GetEmpty() : Money;
			for (const FVendorCartLine &InCart : Cart)
			{
				Line.Row.Count += SameStockLine(InCart.Stock, Entry) ? InCart.Stock.Count : 0;
			}
			Line.Refusal = BuyRefusal(*Economy, Payer, Entry, Member, Cart);
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyBuy", "Nothing for sale.");
	}
	return Page;
}

namespace VendorScreenPortal
{
	/** Copies of a stock line now: gear in the party's shared store; an item where a buy puts it (the payer's crystal inventory). */
	int32 CountOwned(const UWorld *World, const AActor *Payer, const FMerchantStockEntry &Entry)
	{
		if (Entry.IsCrystalEntry())
		{
			const UCrystalInventoryComponent *Items = Payer ? Payer->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
			return Items ? Items->GetCount(Entry.Crystal) : 0;
		}
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
		if (!Pool)
		{
			return 0;
		}
		const UObject *Asset = Entry.Asset;
		return Pool->GetOwnedWeapons().FilterByPredicate([Asset](const FWeaponInventoryEntry &Owned) { return Owned.Weapon == Asset; }).Num() +
			   Pool->GetOwnedRings().FilterByPredicate([Asset](const FRingInventoryEntry &Owned) { return Owned.Ring == Asset; }).Num();
	}
}

FVendorScreenPage WoRVendorScreen::BuildPortalShopPage(UWorld *World, AActor *Payer)
{
	using namespace VendorScreenBuild;

	FVendorScreenPage Page;
	UEconomyService *Economy = EconomyOf(World);
	const UTrialRunSubsystem *Run = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	if (Economy && Run)
	{
		const FText Closed = WoRPortalShop::GetRunRefusal(Run);
		const ECurrencyType Place = UEconomyService::GetPlaceCurrency(World);
		const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
		const int32 Balance = Wallet ? Wallet->GetBalance(Place) : 0;
		for (const FMerchantStockEntry &Entry : WoRPortalShop::GetRunStock(*Run))
		{
			FVendorScreenRow &Line = Page.Rows.Add_GetRef(MakeStockRow(World, Entry, NAME_None, /*bGearStats=*/true));
			const FPurchaseCost Cost = Economy->PreviewCartCost({Entry});
			Line.Pay = CostText(Cost, Place);
			Line.Refusal = !Closed.IsEmpty() ? Closed : BuyRefusal(*Economy, Payer, Entry, NAME_None, {});
			const int32 Owned = VendorScreenPortal::CountOwned(World, Payer, Entry);
			Line.Changes.Add({LOCTEXT("ChangeInInventory", "In the inventory"), FText::AsNumber(Owned), FText::AsNumber(Owned + FMath::Max(1, Entry.Count))});
			// S-31b: too few reads the shortfall (no arrow, the screen shows it orange), not a balance below 0
			const int32 Short = Cost.Prisms - Balance;
			Line.Changes.Add(Short > 0 ? FVendorScreenChange{WoRGameNames::GetCurrencyName(Place), FText::Format(LOCTEXT("ChangeShort", "{0} short"), FText::AsNumber(Short)),
															 FText::GetEmpty(), false}
									   : FVendorScreenChange{WoRGameNames::GetCurrencyName(Place), FText::AsNumber(Balance), FText::AsNumber(Balance - Cost.Prisms),
															 Line.Refusal.IsEmpty()});
			if (Entry.IsCrystalEntry())
			{
				// ER-15b (D-297.5): an item bought in the run comes home unless used up; gear bought here goes at the run's end (S-19)
				Line.Rule = LOCTEXT("RulePortalShopItem", "Goes to the party inventory; give it to anyone from there. Comes home at the run's end unless it's used up.");
			}
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyBuy", "Nothing for sale.");
	}
	// Q-S31: the economy marks gear bought in a run to go at its end (S-19); an item row carries its own rule (above)
	Page.Rule = LOCTEXT("RulePortalShop", "Goes to the party inventory; give it to anyone from there. Gear bought here leaves when the run ends.");
	return Page;
}

FVendorScreenPage WoRVendorScreen::BuildItemSlotsPage(UWorld *World, AActor *Payer)
{
	FVendorScreenPage Page;
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
	const auto PriceText = [](int32 SlotCount)
	{
		return FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber(ItemSlotUpgrade::GetPrice(SlotCount)),
							 WoRGameNames::GetCurrencyName(ItemSlotUpgrade::GetCurrency()));
	};
	for (const FLoadoutScreenMember &Member : Pool ? WoRLoadoutScreen::BuildMembers(World) : TArray<FLoadoutScreenMember>())
	{
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.Member = Member.Key;
		Line.Name = Member.Name;
		Line.Slots = Pool->GetItemSlotCount(Member.Key);
		Line.SlotsMax = InventoryConstants::ITEM_SLOTS_MAX;
		Line.KindLine = FText::Format(LOCTEXT("SlotsOf", "{0} of {1}"), FText::AsNumber(Line.Slots), FText::AsNumber(Line.SlotsMax));
		Line.Refusal = ItemSlotUpgrade::GetRefusal(World, *Pool, Member.Key, Wallet);
		if (!ItemSlotUpgrade::CanGrow(Line.Slots))
		{
			Line.Pay = LOCTEXT("SlotsFull", "full");
			continue;
		}
		Line.Pay = PriceText(Line.Slots);
		Line.Note = FText::Format(LOCTEXT("SlotsAfter", "{0} will take {1} kinds of item into a fight."), Member.Name, FText::AsNumber(Line.Slots + 1));
		if (ItemSlotUpgrade::CanGrow(Line.Slots + 1))
		{
			Line.Details.Add({LOCTEXT("DetailNextSlot", "Next slot after this"), PriceText(Line.Slots + 1)});
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyItemSlots", "No one in the party to buy a slot for.");
	}
	Page.Intro = FText::Format(LOCTEXT("IntroItemSlots", "Each slot lets a character's pouch hold one more kind of item ({0} to start, {1} at most)."),
							   FText::AsNumber(InventoryConstants::ITEM_SLOTS_START), FText::AsNumber(InventoryConstants::ITEM_SLOTS_MAX));
	Page.Rule = LOCTEXT("RuleItemSlots", "Item slots are sold in the hub, not during a run.");
	return Page;
}

FText WoRVendorScreen::GetItemSlotConfirmText(const FVendorScreenRow &Row)
{
	return FText::Format(LOCTEXT("ConfirmItemSlot", "Buy an item slot for {0} for {1}?"), Row.Name, Row.Pay);
}

FText WoRVendorScreen::BuyItemSlot(UWorld *World, AActor *Payer, const FVendorScreenRow &Row)
{
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	FText Refusal = LOCTEXT("PurchaseFailed", "Couldn't buy that.");
	return Pool && ItemSlotUpgrade::TryBuy(World, *Pool, Row.Member, CurrencyWallet::FindFor(Payer), Refusal) ? FText::GetEmpty() : Refusal;
}

namespace VendorScreenSpiritualist
{
	UParty *PartyOf(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UPartySessionSubsystem *PartySession = GI ? GI->GetSubsystem<UPartySessionSubsystem>() : nullptr;
		return PartySession ? PartySession->GetLocalParty() : nullptr;
	}

	UCurseSubsystem *CursesOf(const UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UCurseSubsystem>() : nullptr;
	}

	/** S-47 (D-296.1): one line per field a brand changes, a gain with "+", a loss with "−" (BUILD_cleanse.md). */
	TArray<FLoadoutScreenDetail> GetBrandLines(const UCurseData &Brand)
	{
		TArray<FLoadoutScreenDetail> Lines;
		const auto Add = [&Lines](const FText &Label, float Value, bool bPercent = false)
		{
			if (!FMath::IsNearlyZero(Value))
			{
				const FText Sign = FText::FromString(Value > 0.0f ? TEXT("+") : TEXT("−"));
				Lines.Add({Label, FText::Format(bPercent ? LOCTEXT("BrandPercent", "{0}{1}%") : LOCTEXT("BrandAmount", "{0}{1}"), Sign,
												FText::AsNumber(FMath::Abs(Value)))});
			}
		};
		const FEquipmentStatBonus &Stat = Brand.StatPenalty;
		Add(LOCTEXT("BrandMaxHP", "Max HP"), Stat.BonusMaxHP);
		Add(LOCTEXT("BrandMaxEP", "Max EP"), Stat.BonusMaxEnergy);
		Add(LOCTEXT("BrandDefence", "Defence"), Stat.BonusDefense);
		Add(LOCTEXT("BrandRawDamage", "Raw Damage"), Stat.BonusRawDamage);
		Add(LOCTEXT("BrandSpellDamage", "Spell Damage"), Stat.BonusSpellDamage);
		Add(LOCTEXT("BrandEfficiency", "Efficiency"), Stat.BonusEfficiency);
		Add(LOCTEXT("BrandStatusMultiplier", "Status Multiplier"), Stat.BonusStatusMultiplier);
		Add(LOCTEXT("BrandCritDamage", "Crit Damage"), Stat.BonusCritDamage);
		Add(LOCTEXT("BrandSpellSpeed", "Spell Speed"), Stat.BonusSpellSpeed);
		Add(LOCTEXT("BrandActionSpeed", "Action Speed"), Stat.BonusActionSpeed);
		Add(LOCTEXT("BrandReflex", "Reflex"), Stat.BonusReflex);
		Add(LOCTEXT("BrandResistance", "Resistance"), Stat.BonusResistance);
		Add(LOCTEXT("BrandTurnSpeed", "Turn Speed"), Stat.BonusTurnSpeed);
		Add(LOCTEXT("BrandLuck", "Luck"), Stat.BonusLuck);
		Add(LOCTEXT("BrandMind", "Mind"), Stat.BonusMindModifierPercent, true);
		Add(LOCTEXT("BrandBody", "Body"), Stat.BonusBodyModifierPercent, true);
		Add(LOCTEXT("BrandSpirit", "Spirit"), Stat.BonusSpiritModifierPercent, true);
		const FResistanceBonus &Resist = Brand.ResistancePenalty;
		const auto AddResist = [&Add](const FText &Name, float Value) { Add(FText::Format(LOCTEXT("BrandResist", "{0} resistance"), Name), Value, true); };
		const TPair<ESpellElement, float> Elements[] = {{ESpellElement::Fire, Resist.Fire}, {ESpellElement::Water, Resist.Water},
														 {ESpellElement::Earth, Resist.Earth}, {ESpellElement::Wind, Resist.Wind},
														 {ESpellElement::Light, Resist.Light}, {ESpellElement::Darkness, Resist.Darkness},
														 {ESpellElement::Lightning, Resist.Lightning}, {ESpellElement::Void, Resist.Void},
														 {ESpellElement::Reality, Resist.Reality}};
		for (const TPair<ESpellElement, float> &Element : Elements)
		{
			AddResist(WoRGameNames::GetElementName(Element.Key), Element.Value);
		}
		AddResist(WoRGameNames::GetIceName(), Resist.Ice);
		AddResist(LOCTEXT("BrandSlash", "Slash"), Resist.Slash);
		AddResist(LOCTEXT("BrandPierce", "Pierce"), Resist.Pierce);
		AddResist(LOCTEXT("BrandImpact", "Impact"), Resist.Impact);
		AddResist(LOCTEXT("BrandPhysical", "Physical damage"), Resist.PhysicalDamage);
		AddResist(LOCTEXT("BrandSpell", "Spell damage"), Resist.SpellDamage);
		return Lines;
	}

	FText MoneyText(int32 Amount, const UObject *Context)
	{
		return FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber(Amount), WoRGameNames::GetCurrencyName(UEconomyService::GetPlaceCurrency(Context)));
	}

	FText MemberName(const UWorld *World, const FPartyMember &Member)
	{
		const FName Key = UPoolSubsystem::GetCharacterKey(Member);
		for (const FLoadoutScreenMember &Shown : WoRLoadoutScreen::BuildMembers(World))
		{
			if (Shown.Key == Key)
			{
				return Shown.Name;
			}
		}
		return FText::FromName(Key);
	}

	void DescribePiece(const FCarriedGearState &Gear, const GearRepair::FWornPiece &Piece, FVendorScreenRow &Line, int32 &OutCurrent, int32 &OutMax)
	{
		if (Piece.AttachmentIndex == INDEX_NONE)
		{
			const FEvolutionAttachment &Evolution = Gear.PrimaryEvolution;
			// TODO: evolution names are FString assets; FText with B-127 (D-061).
			Line.Name = FText::FromString(Evolution.Item ? Evolution.Item->ItemName : FString());
			Line.Tier = WoRGameNames::GetTierLetter(Evolution.Tier);
			Line.Element = Evolution.Item ? Evolution.Item->GetAssociatedElement() : ESpellElement::None;
			OutCurrent = Evolution.CurrentDurability;
			OutMax = Evolution.Item ? Evolution.Item->MaxDurability : 0;
			return;
		}
		const FCarriedAttachment &Carried = Gear.Attachments[Piece.AttachmentIndex];
		const FRuntimeAttachedItem &Attached = Carried.Attached;
		if (Attached.IsEvolution())
		{
			Line.Name = FText::FromString(Attached.Evolution.Item ? Attached.Evolution.Item->ItemName : FString());
			Line.Tier = WoRGameNames::GetTierLetter(Attached.Evolution.Tier);
		}
		else if (Attached.IsFusion())
		{
			const FCrystalId &A = Attached.Fusion.Id.HalfA;
			const FCrystalId &B = Attached.Fusion.Id.HalfB;
			Line.Name = FText::Format(LOCTEXT("FusionName", "{0} + {1}"), WoRGameNames::GetCrystalTypeName(A.Type), WoRGameNames::GetCrystalTypeName(B.Type));
			Line.Tier = WoRGameNames::GetTierLetter(FMath::Max(A.Tier, B.Tier));
		}
		else
		{
			Line.Name = WoRGameNames::GetCrystalTypeName(Attached.Crystal.Id.Type);
			Line.Tier = WoRGameNames::GetTierLetter(Attached.Crystal.Id.Tier);
		}
		Line.Element = Attached.GetElement();
		OutCurrent = Attached.GetCurrentDurability();
		OutMax = Attached.GetMaxDurability();
	}

	FText HoldingsText(const UCrystalInventoryComponent &Inventory, ECrystalType Type)
	{
		TArray<FText> Parts;
		for (int32 Tier = 0; Tier < FCrystalMergePlan::TIER_COUNT; ++Tier)
		{
			if (const int32 Count = Inventory.GetCount(FCrystalId(Type, TierHelpers::GetTierFromValue(Tier))))
			{
				Parts.Add(FText::Format(LOCTEXT("TierCount", "{0} x{1}"), WoRGameNames::GetTierLetter(TierHelpers::GetTierFromValue(Tier)), FText::AsNumber(Count)));
			}
		}
		return FText::Join(LOCTEXT("HoldingsSeparator", " · "), Parts);
	}

	FText TiersText(const TArray<EItemTier> &Tiers)
	{
		TMap<EItemTier, int32> Counts;
		for (const EItemTier Tier : Tiers)
		{
			++Counts.FindOrAdd(Tier);
		}
		Counts.KeySort([](EItemTier A, EItemTier B) { return A < B; });
		TArray<FText> Parts;
		for (const TPair<EItemTier, int32> &Count : Counts)
		{
			Parts.Add(FText::Format(LOCTEXT("TierCount", "{0} x{1}"), WoRGameNames::GetTierLetter(Count.Key), FText::AsNumber(Count.Value)));
		}
		return Parts.IsEmpty() ? LOCTEXT("Nothing", "nothing") : FText::Join(LOCTEXT("TiersSeparator", ", "), Parts);
	}

	TArray<EItemTier> UsesOf(const FCrystalMergePlan &Plan)
	{
		TArray<EItemTier> Uses;
		for (int32 Tier = 0; Tier < FCrystalMergePlan::TIER_COUNT; ++Tier)
		{
			for (int32 Count = 0; Count < Plan.Uses[Tier]; ++Count)
			{
				Uses.Add(TierHelpers::GetTierFromValue(Tier));
			}
		}
		return Uses;
	}

	EItemTier DefaultMergeTarget(AActor *Owner, ECrystalType Type)
	{
		EItemTier Best = EItemTier::E_Tier;
		for (int32 Tier = TierHelpers::GetTierValue(EItemTier::E_Tier); Tier < FCrystalMergePlan::TIER_COUNT; ++Tier)
		{
			FCrystalMergePlan Plan;
			UEconomyService::GetMergeRefusal(Owner, Type, TierHelpers::GetTierFromValue(Tier), &Plan);
			if (!UsesOf(Plan).IsEmpty())
			{
				Best = TierHelpers::GetTierFromValue(Tier);
			}
		}
		return Best;
	}

	AActor *MemberOwner(UWorld *World, FName Member)
	{
		const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		return Inventory ? Inventory->GetOwner() : nullptr;
	}
}

FVendorScreenPage WoRVendorScreen::BuildRepairPage(UWorld *World, AActor *Payer)
{
	using namespace VendorScreenSpiritualist;

	FVendorScreenPage Page;
	const UParty *Party = PartyOf(World);
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
	for (const GearRepair::FWornPiece &Piece : Party ? GearRepair::GatherWornPieces(*Party) : TArray<GearRepair::FWornPiece>())
	{
		const FCarriedGearState &Gear = Party->Members[Piece.MemberIndex].CarriedGear;
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.Piece = Piece;
		int32 Current = 0;
		int32 Max = 0;
		DescribePiece(Gear, Piece, Line, Current, Max);
		const UEquipmentDataBase *Holder = Piece.AttachmentIndex == INDEX_NONE ? nullptr : Cast<UEquipmentDataBase>(Gear.Attachments[Piece.AttachmentIndex].Holder);
		const FText Where = Holder ? FText::FromString(Holder->GetDisplayName()) : LOCTEXT("PrimarySeat", "Evolution seat");
		Line.KindLine = FText::Format(LOCTEXT("OwnerAndHolder", "{0} · {1}"), MemberName(World, Party->Members[Piece.MemberIndex]), Where);
		Line.bStateIsBad = Current <= 0;
		Line.State = Line.bStateIsBad ? LOCTEXT("Broken", "broken") : FText::AsPercent(Max > 0 ? static_cast<double>(Current) / Max : 0.0);
		Line.Pay = MoneyText(Piece.Cost, World);
		Line.Details.Add({LOCTEXT("DetailDurability", "Wear"), FText::Format(LOCTEXT("DurabilityOf", "{0} of {1}"), FText::AsNumber(Current), FText::AsNumber(Max))});
		Line.Refusal = GearRepair::GetRefusal(Wallet, Piece.Cost);
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyRepair", "Nothing needs repair.");
	}
	const int32 AllCost = Party ? GearRepair::GetPartyRepairCost(*Party) : 0;
	Page.AllPay = MoneyText(AllCost, World);
	Page.AllRefusal = GearRepair::GetRefusal(Wallet, AllCost);
	Page.Rule = LOCTEXT("RuleRepair", "Gear wears in fights. Repair restores it; it's restored anyway when the run ends.");
	return Page;
}

FVendorScreenPage WoRVendorScreen::BuildCursesPage(UWorld *World, AActor *Payer)
{
	using namespace VendorScreenSpiritualist;

	FVendorScreenPage Page;
	const UCurseSubsystem *Curses = CursesOf(World);
	TArray<FName> Held = Curses ? Curses->GetHeldCurses().Array() : TArray<FName>();
	Held.Sort([](const FName &A, const FName &B) { return A.LexicalLess(B); });
	const bool bHere = UCurseClearWidget::CanClearHere(World);
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
	for (const FName CurseId : Held)
	{
		const UCurseData *Curse = Curses->FindCurseAsset(CurseId);
		const UCurseData *Priced = Curse ? Curse : GetDefault<UCurseData>();  // Q-390
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.CurseId = CurseId;
		Line.Name = Curse && !Curse->Title.IsEmpty() ? Curse->Title : FText::FromName(CurseId);
		Line.Tier = WoRGameNames::GetTierLetter(Priced->Tier);
		Line.TierValue = Priced->Tier;
		// S-47 (D-296.1, BUILD_cleanse.md): the brand's lines, how long it lasts, then its text.
		Line.KindLine = LOCTEXT("CurseHeld", "Brand · on every character you own");
		Line.Details = GetBrandLines(*Priced);
		Line.Details.Add({LOCTEXT("BrandLasts", "Lasts"), Curses->GetLastsText(CurseId)});
		if (Curse && !Curse->Description.IsEmpty())
		{
			Line.Details.Add({FText::GetEmpty(), Curse->Description});
		}
		const int32 Price = Priced->GetClearPrice();
		Line.Pay = FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber(Price), WoRGameNames::GetCurrencyName(Priced->GetClearCurrency()));
		Line.Note = LOCTEXT("CurseNote", "Cleansed, it may come back.");
		Line.Refusal = bHere ? Curses->GetClearRefusal(CurseId, Wallet) : LOCTEXT("CursesInRun", "Brands can be cleansed in the hub, not during a run.");
		Line.Changes.Add({LOCTEXT("ChangeBrands", "Brands held"), FText::AsNumber(Held.Num()), FText::AsNumber(Held.Num() - 1)});
		if (Wallet)
		{
			const int32 Have = Wallet->GetBalance(Priced->GetClearCurrency());
			Line.Changes.Add({WoRGameNames::GetCurrencyName(Priced->GetClearCurrency()), FText::AsNumber(Have), FText::AsNumber(Have - Price), false});
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyCurses", "You hold no brands.");
	}
	Page.Rule = LOCTEXT("RuleCurses", "Brands can be cleansed in the hub, not during a run.");
	return Page;
}

int32 WoRVendorScreen::GetReleasePrice(EItemTier Tier)
{
	return EconomyYield::GetPrismsBaseForTier(Tier);
}

namespace VendorScreenRelease
{
	FText GetRefusal(const UCurrencyComponent *Wallet, const UObject *Context, int32 Price)
	{
		const ECurrencyType Currency = UEconomyService::GetPlaceCurrency(Context);
		if (!Wallet)
		{
			return LOCTEXT("ReleaseNoWallet", "Can't pay right now.");
		}
		return Wallet->CanAfford(Currency, Price) ? FText::GetEmpty()
												  : FText::Format(LOCTEXT("ReleaseShort", "Not enough {0}."), WoRGameNames::GetCurrencyName(Currency));
	}

	const FEvolutionInventoryEntry *FindEvolution(const UWorld *World, const FGuid &ID)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
		return Pool && ID.IsValid() ? Pool->FindEvolutionInPool(ID) : nullptr;
	}

	FText GetMissing() { return LOCTEXT("ReleaseMissing", "That evolution can't be found."); }
}

FVendorScreenPage WoRVendorScreen::BuildReleasePage(UWorld *World, AActor *Payer)
{
	using namespace VendorScreenSpiritualist;

	FVendorScreenPage Page;
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
	for (const FLoadoutScreenMember &Member : WoRLoadoutScreen::BuildMembers(World))
	{
		const FGuid Bonded = WoRLoadoutScreen::FindBondedEvolution(World, Member);
		const FEvolutionInventoryEntry *Evolution = VendorScreenRelease::FindEvolution(World, Bonded);
		if (!Bonded.IsValid())
		{
			continue;
		}
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.Member = Member.Key;
		Line.Row.EvolutionID = Bonded;
		Line.Name = Evolution && Evolution->Item ? FText::FromString(Evolution->Item->ItemName) : LOCTEXT("ReleaseEvolution", "Evolution");
		Line.Tier = Evolution ? WoRGameNames::GetTierLetter(Evolution->Tier) : FText::GetEmpty();
		Line.KindLine = FText::Format(LOCTEXT("ReleaseKind", "Bonded to {0}"), Member.Name);
		Line.Pay = Evolution ? MoneyText(GetReleasePrice(Evolution->Tier), World) : FText::GetEmpty();
		Line.Note = LOCTEXT("ReleaseNote", "The bond ends and the evolution comes off, with some wear.");
		Line.Refusal = Evolution ? VendorScreenRelease::GetRefusal(Wallet, World, GetReleasePrice(Evolution->Tier)) : VendorScreenRelease::GetMissing();
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyRelease", "No evolution is bonded.");
	}
	Page.Rule = LOCTEXT("RuleRelease", "An evolution in a character's own place is bonded to them. Only a Spiritualist can release it; a new run ends every bond.");
	return Page;
}

EItemTier WoRVendorScreen::StepMergeTarget(EItemTier Current, int32 Delta)
{
	const int32 First = TierHelpers::GetTierValue(EItemTier::E_Tier);
	const int32 Count = FCrystalMergePlan::TIER_COUNT - First;
	const int32 Index = FMath::Clamp(TierHelpers::GetTierValue(Current), First, FCrystalMergePlan::TIER_COUNT - 1) - First;
	return TierHelpers::GetTierFromValue(First + ((Index + Delta) % Count + Count) % Count);
}

FVendorScreenPage WoRVendorScreen::BuildMergePage(UWorld *World, FName Member, const TMap<ECrystalType, EItemTier> &Targets)
{
	using namespace VendorScreenSpiritualist;

	FVendorScreenPage Page;
	AActor *Owner = MemberOwner(World, Member);
	const UCrystalInventoryComponent *Crystals = Owner ? Owner->FindComponentByClass<UCrystalInventoryComponent>() : nullptr;
	TArray<ECrystalType> Kinds;
	for (const WoRInventoryVerbs::FInventoryRow &Owned : Crystals ? WoRInventoryVerbs::GatherRows(World, Member) : TArray<WoRInventoryVerbs::FInventoryRow>())
	{
		if (!Owned.IsGear() && !Owned.bInChest && Owned.Item.Type != ECrystalType::None && !CrystalTypeHelpers::IsStatStone(Owned.Item.Type) &&
			!CrystalTypeHelpers::IsPotionType(Owned.Item.Type))
		{
			Kinds.AddUnique(Owned.Item.Type);
		}
	}
	for (const ECrystalType Type : Kinds)
	{
		const EItemTier *Chosen = Targets.Find(Type);
		const EItemTier Target = Chosen ? *Chosen : DefaultMergeTarget(Owner, Type);
		FCrystalMergePlan Plan;
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.Refusal = UEconomyService::GetMergeRefusal(Owner, Type, Target, &Plan);
		Line.Row.Item = FCrystalId(Type, Target);
		Line.Name = WoRGameNames::GetCrystalTypeName(Type);
		Line.Tier = WoRGameNames::GetTierLetter(Target);
		Line.KindLine = HoldingsText(*Crystals, Type);
		Line.Element = ItemIdentity::GetElement(Line.Row.Item);
		Line.Pay = FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber(Plan.Price), WoRGameNames::GetCurrencyName(Plan.Pays));
		const TArray<EItemTier> Uses = UsesOf(Plan);
		if (!Uses.IsEmpty())
		{
			Line.Details.Add({LOCTEXT("DetailUses", "Uses"), TiersText(Uses)});
			Line.Details.Add({LOCTEXT("DetailMakes", "Makes"), TiersText({Target})});
			Line.Details.Add({LOCTEXT("DetailChange", "Change back"), TiersText(Plan.Change)});
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyMerge", "No crystals of theirs to merge.");
	}
	Page.Rule = LOCTEXT("RuleMerge", "Anything over the target comes back as the fewest crystals of the same kind.");
	return Page;
}

namespace VendorScreenUpgrade
{
	enum class EUpgradeKind : uint8
	{
		Weapon,
		Adapter,
		Apparel
	};

	EItemTier OwnedTier(const UInventoryComponent *Inventory, const FGuid &GearID, EUpgradeKind &OutKind)
	{
		const FWeaponInventoryEntry *Weapon = Inventory ? Inventory->FindOwnedWeapon(GearID) : nullptr;
		const FRingInventoryEntry *Adapter = Inventory && !Weapon ? Inventory->FindOwnedRing(GearID) : nullptr;
		// S-71 (S-69 PIE check 6): a home piece in a run isn't in the run's inventory; its owner record is the pool's (as UEconomyService::LevelUpOwnedGear)
		const UGameInstance *GI = Inventory && Inventory->GetWorld() ? Inventory->GetWorld()->GetGameInstance() : nullptr;
		const UPoolSubsystem *Pool = !Weapon && !Adapter && GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
		Weapon = Pool ? Pool->FindWeaponInPool(GearID) : Weapon;
		Adapter = Pool && !Weapon ? Pool->FindRingInPool(GearID) : Adapter;
		// S-33i: apparel lives only in the pool
		const FApparelEntry *Apparel = Pool && !Weapon && !Adapter ? Pool->FindApparelInPool(GearID) : nullptr;
		OutKind = Apparel ? EUpgradeKind::Apparel : Adapter ? EUpgradeKind::Adapter : EUpgradeKind::Weapon;
		return Weapon ? Weapon->Tier : Adapter ? Adapter->Tier : Apparel ? Apparel->Tier : EItemTier::F_Tier;
	}

	bool LevelUp(UEconomyService &Economy, AActor *Owner, EUpgradeKind Kind, const FGuid &GearID)
	{
		switch (Kind)
		{
		case EUpgradeKind::Adapter:
			return Economy.LevelUpRing(Owner, GearID);
		case EUpgradeKind::Apparel:
			return Economy.LevelUpApparel(Owner, GearID);
		default:
			return Economy.LevelUpWeapon(Owner, GearID);
		}
	}

	// S-33i (Q-S69 point 1): the Upgrade page lists the member's apparel after its weapons and adapters; apparel isn't sold or
	// dismantled, so it isn't in WoRVendorServices::GatherRows
	TArray<WoRVendorServices::FVendorRow> GatherUpgradeRows(UWorld *World, FName Member)
	{
		TArray<WoRVendorServices::FVendorRow> Rows = WoRVendorServices::GatherRows(World, EMerchantType::Blacksmith, EVendorService::Dismantle, Member);
		const UPoolSubsystem *Pool = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr;
		if (!Pool || Member.IsNone())
		{
			return Rows;
		}
		for (const FApparelEntry &Apparel : Pool->GetOwnedApparel())
		{
			if (Apparel.Apparel && Pool->GetGearOwner(Apparel.PersistentID) == Member)
			{
				WoRVendorServices::FVendorRow &Row = Rows.AddDefaulted_GetRef();
				Row.GearID = Apparel.PersistentID;
				Row.Count = 1;
				Row.Tier = Apparel.Tier;
				Row.Label = FText::FromString(Apparel.Apparel->GetDisplayName());
			}
		}
		return Rows;
	}

	FText AffordRefusal(const UCurrencyComponent *Wallet, EItemTier From, EItemTier To)
	{
		return Wallet && Wallet->CanAfford(ECurrencyType::GearEssence, WoRVendorScreen::GetUpgradeCost(From, To))
				   ? FText::GetEmpty()
				   : FText::Format(LOCTEXT("UpgradeShort", "Not enough {0}."), WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence));
	}

	FText EssenceText(int32 Amount)
	{
		return FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber(Amount), WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence));
	}
}

int32 WoRVendorScreen::GetUpgradeCost(EItemTier From, EItemTier To)
{
	int32 Cost = 0;
	for (int32 Tier = TierHelpers::GetTierValue(From); Tier < TierHelpers::GetTierValue(To); ++Tier)
	{
		Cost += EconomyYield::GetTierUpCostForTier(TierHelpers::GetTierFromValue(Tier));
	}
	return Cost;
}

EItemTier WoRVendorScreen::StepUpgradeTarget(EItemTier From, EItemTier Current, int32 Delta)
{
	const int32 First = TierHelpers::GetTierValue(From) + 1;
	const int32 Last = TierHelpers::GetTierValue(EItemTier::S_Tier);
	if (First > Last)
	{
		return EItemTier::S_Tier;
	}
	const int32 Count = Last - First + 1;
	const int32 Index = FMath::Clamp(TierHelpers::GetTierValue(Current), First, Last) - First;
	return TierHelpers::GetTierFromValue(First + ((Index + Delta) % Count + Count) % Count);
}

FVendorScreenPage WoRVendorScreen::BuildUpgradePage(UWorld *World, FName Member, const TMap<FGuid, EItemTier> &Targets)
{
	using namespace VendorScreenUpgrade;

	FVendorScreenPage Page;
	const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
	AActor *Owner = Inventory ? Inventory->GetOwner() : nullptr;
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Owner);
	const TArray<FInventoryScreenTile> Tiles = WoRInventoryScreen::BuildPage(World, Member, EInventoryScreenTab::Gear).Tiles;
	for (const WoRVendorServices::FVendorRow &Row : GatherUpgradeRows(World, Member))
	{
		if (!Row.IsGear())
		{
			continue;
		}
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		EUpgradeKind Kind = EUpgradeKind::Weapon;
		Line.Row = Row;
		Line.Row.Tier = OwnedTier(Inventory, Row.GearID, Kind);
		const EItemTier *Chosen = Targets.Find(Row.GearID);
		Line.UpgradeTo = StepUpgradeTarget(Line.Row.Tier, Chosen ? *Chosen : Line.Row.Tier, 0);
		Line.Name = Row.Label;
		if (const FInventoryScreenTile *Tile = VendorScreenBuild::FindTile(Tiles, Row))
		{
			Line.Name = Tile->Name;
			Line.KindLine = Tile->KindLine;
			Line.Element = Tile->Element;
			VendorScreenBuild::CopyIcons(*Tile, Line);
		}
		const UPoolSubsystem *Pool = Kind == EUpgradeKind::Apparel && World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UPoolSubsystem>() : nullptr;
		if (const FApparelEntry *Apparel = Pool && Inventory ? Pool->FindApparelInPool(Row.GearID) : nullptr)
		{
			// S-33i-b (S-33i PIE check 2): apparel has no Gear-tab tile row to match, so its line is the inventory's apparel tile
			const FInventoryScreenTile Tile = WoRInventoryScreen::BuildApparelTile(*Apparel, *Inventory);
			Line.Name = Tile.Name;
			Line.KindLine = Tile.KindLine;
			Line.Element = Tile.Element;
			VendorScreenBuild::CopyIcons(Tile, Line);
			Line.bTierBadge = true;  // gear's hex badge, as the weapon and adapter rows (S-31c)
			Line.Icon.Kind = EWoRIconKind::Apparel;
			Line.Icon.Element = Tile.Element;
			Line.Icon.Name = Tile.Name;
		}
		if (Line.Row.Tier == EItemTier::S_Tier)
		{
			Line.Tier = WoRGameNames::GetTierLetter(EItemTier::S_Tier);
			Line.Refusal = LOCTEXT("UpgradeAtS", "Already at S, the highest tier.");
			continue;
		}
		Line.Tier = FText::Format(LOCTEXT("TierJump", "{0} → {1}"), WoRGameNames::GetTierLetter(Line.Row.Tier), WoRGameNames::GetTierLetter(Line.UpgradeTo));
		Line.Pay = EssenceText(GetUpgradeCost(Line.Row.Tier, Line.UpgradeTo));
		Line.Refusal = AffordRefusal(Wallet, Line.Row.Tier, Line.UpgradeTo);
		Line.Changes.Add({LOCTEXT("ChangeTier", "Tier"), WoRGameNames::GetTierLetter(Line.Row.Tier), WoRGameNames::GetTierLetter(Line.UpgradeTo)});
		if (Kind != EUpgradeKind::Apparel)  // apparel isn't dismantled
		{
			Line.Changes.Add({LOCTEXT("ChangeDismantle", "Dismantles for"), EssenceText(EconomyYield::GetLevelingEssenceYieldForTier(Line.Row.Tier)),
							  EssenceText(EconomyYield::GetLevelingEssenceYieldForTier(Line.UpgradeTo))});
		}
		if (Line.Refusal.IsEmpty())
		{
			const int32 Have = Wallet ? Wallet->GetBalance(ECurrencyType::GearEssence) : 0;
			Line.Changes.Add({WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence), FText::AsNumber(Have),
							  FText::AsNumber(Have - GetUpgradeCost(Line.Row.Tier, Line.UpgradeTo)), false});
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptyUpgrade", "No weapons, adapters or apparel of theirs to upgrade.");
	}
	Page.Rule = LOCTEXT("RuleUpgrade", "Each tier costs Dormant Essence; a jump costs every step on the way. Upgraded gear dismantles for more.");
	return Page;
}

namespace VendorScreenSkillUpgrade
{
	FWoRIcon MakeSkillIcon(const USkillDataBase &Skill, const FText &Name)
	{
		FWoRIcon Icon;
		Icon.Name = Name;
		const FSkillGearRequirement Need = Skill.GetGearRequirement();
		Icon.Element = Need.Element;
		if (Need.Kind == ESkillGearKind::Weapon && Need.bNeedsWeaponType)
		{
			Icon.Kind = EWoRIconKind::WeaponType;
			Icon.WeaponType = Need.WeaponType;
		}
		else if (Need.Kind == ESkillGearKind::Adapter)
		{
			Icon.Kind = EWoRIconKind::Adapter;
		}
		else if (Need.Kind == ESkillGearKind::Evolution && Need.Element != ESpellElement::None)
		{
			Icon.Kind = EWoRIconKind::Element;
		}
		return Icon;
	}

	void GetCost(const USkillDataBase &Skill, EItemTier From, int32 &OutEssence, int32 &OutElemental)
	{
		const USpellData *Spell = Cast<USpellData>(&Skill);
		OutEssence = EconomyYield::GetTierUpCostForTier(From);
		OutElemental = Spell && EconomyYield::SpellHasElement(Spell->Element) ? EconomyYield::GetElementalCoCost(OutEssence) : 0;
	}

	// D-235
	FText AffordRefusal(const UCurrencyComponent *Wallet, int32 Essence, int32 Elemental)
	{
		if (!Wallet || !Wallet->CanAfford(ECurrencyType::GearEssence, Essence))
		{
			return FText::Format(LOCTEXT("UpgradeShort", "Not enough {0}."), WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence));
		}
		if (Elemental > 0 && !Wallet->CanAfford(ECurrencyType::ElementalEssence, Elemental))
		{
			return FText::Format(LOCTEXT("UpgradeShort", "Not enough {0}."), WoRGameNames::GetCurrencyName(ECurrencyType::ElementalEssence));
		}
		return FText::GetEmpty();
	}
}

FVendorScreenPage WoRVendorScreen::BuildSkillUpgradePage(UWorld *World, FName Member)
{
	using namespace VendorScreenSkillUpgrade;

	FVendorScreenPage Page;
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	const UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	const FPoolSkills *Skills = Pool ? Pool->FindSkills(Member) : nullptr;
	const UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Inventory ? Inventory->GetOwner() : nullptr);
	TArray<TPair<const USkillDataBase *, EItemTier>> Learned;
	if (Skills)
	{
		for (const FSpellInstance &Entry : Skills->Spells)
		{
			if (Entry.Spell)
			{
				Learned.Emplace(Entry.Spell, Entry.Tier);
			}
		}
		for (const FAbilityInstance &Entry : Skills->Abilities)
		{
			if (Entry.Ability)
			{
				Learned.Emplace(Entry.Ability, Entry.Tier);
			}
		}
	}
	for (const TPair<const USkillDataBase *, EItemTier> &Each : Learned)
	{
		const USkillDataBase &Skill = *Each.Key;
		const USpellData *Spell = Cast<USpellData>(&Skill);
		FVendorScreenRow &Line = Page.Rows.AddDefaulted_GetRef();
		Line.Skill = &Skill;
		Line.Row.Tier = Each.Value;
		Line.UpgradeTo = StepUpgradeTarget(Line.Row.Tier, Line.Row.Tier, 0);
		// TODO: skill names are FString assets; FText with B-127 (D-061).
		Line.Name = FText::FromString(Skill.Name);
		Line.Element = Spell ? Spell->Element : ESpellElement::None;
		Line.KindLine = Spell ? VendorScreenBuild::KindWithElement(LOCTEXT("KindSpell", "Spell"), Line.Element) : LOCTEXT("KindAbility", "Ability");
		Line.Note = FText::FromString(Skill.Description);
		Line.Icon = MakeSkillIcon(Skill, Line.Name);
		Line.bTierBadge = true;
		Line.TierValue = Line.Row.Tier;
		if (Line.Row.Tier == EItemTier::S_Tier)
		{
			Line.Tier = WoRGameNames::GetTierLetter(EItemTier::S_Tier);
			Line.Refusal = LOCTEXT("UpgradeAtS", "Already at S, the highest tier.");
			continue;
		}
		int32 Essence = 0;
		int32 Elemental = 0;
		GetCost(Skill, Line.Row.Tier, Essence, Elemental);
		const FText EssencePay = VendorScreenUpgrade::EssenceText(Essence);
		Line.Tier = FText::Format(LOCTEXT("TierJump", "{0} → {1}"), WoRGameNames::GetTierLetter(Line.Row.Tier), WoRGameNames::GetTierLetter(Line.UpgradeTo));
		Line.Pay = Elemental > 0 ? FText::Format(LOCTEXT("SkillPayElemental", "{0} + {1} {2}"), EssencePay, FText::AsNumber(Elemental),
												 WoRGameNames::GetCurrencyName(ECurrencyType::ElementalEssence))
								 : EssencePay;
		Line.Refusal = AffordRefusal(Wallet, Essence, Elemental);
		Line.Changes.Add({LOCTEXT("ChangeTier", "Tier"), WoRGameNames::GetTierLetter(Line.Row.Tier), WoRGameNames::GetTierLetter(Line.UpgradeTo)});
		if (Line.Refusal.IsEmpty())
		{
			const int32 Have = Wallet->GetBalance(ECurrencyType::GearEssence);
			Line.Changes.Add({WoRGameNames::GetCurrencyName(ECurrencyType::GearEssence), FText::AsNumber(Have), FText::AsNumber(Have - Essence), false});
		}
	}
	if (Page.Rows.IsEmpty())
	{
		Page.EmptyNote = LOCTEXT("EmptySkillUpgrade", "No learned skills of theirs to upgrade.");
	}
	Page.Rule = LOCTEXT("RuleSkillUpgrade", "Each confirm raises the skill one tier, wherever it is slotted.");
	return Page;
}

FText WoRVendorScreen::GetConfirmText(EVendorScreenTab Tab, const FVendorScreenRow &Row)
{
	switch (Tab)
	{
	case EVendorScreenTab::Repair:
		return FText::Format(LOCTEXT("ConfirmRepair", "Repair {0} for {1}?"), Row.Name, Row.Pay);
	case EVendorScreenTab::Curses:
		return FText::Format(LOCTEXT("ConfirmCurse", "Cleanse {0} for {1}? It may come back."), Row.Name, Row.Pay);
	case EVendorScreenTab::Release:
		return FText::Format(LOCTEXT("ConfirmRelease", "Release {0} for {1}? It comes off with some wear."), Row.Name, Row.Pay);
	case EVendorScreenTab::Merge:
		return FText::Format(LOCTEXT("ConfirmMerge", "Merge into {0} ({1}) for {2}?"), Row.Name, Row.Tier, Row.Pay);
	case EVendorScreenTab::Upgrade:
	case EVendorScreenTab::SkillUpgrade:
		return FText::Format(LOCTEXT("ConfirmUpgrade", "Upgrade {0} from {1} to {2} for {3}?"), Row.Name, WoRGameNames::GetTierLetter(Row.Row.Tier),
							 WoRGameNames::GetTierLetter(Row.UpgradeTo), Row.Pay);
	case EVendorScreenTab::PortalBuy:
		return FText::Format(LOCTEXT("ConfirmPortalBuy", "Buy {0} for {1}?"), Row.Name, Row.Pay);
	default:
		return FText::GetEmpty();
	}
}

FText WoRVendorScreen::RunService(UWorld *World, AActor *Payer, FName Member, EVendorScreenTab Tab, const FVendorScreenRow &Row)
{
	using namespace VendorScreenSpiritualist;

	if (!Row.Refusal.IsEmpty())
	{
		return Row.Refusal;
	}
	const FText Failed = LOCTEXT("ServiceDidntGoThrough", "Couldn't do that.");
	if (Tab == EVendorScreenTab::PortalBuy)
	{
		UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
		return Economy && Economy->Purchase(Payer, {Row.Stock}) ? FText::GetEmpty() : Failed;  // S-31: the payer's inventory, the run's Prisms
	}
	if (Tab == EVendorScreenTab::Repair)
	{
		UParty *Party = PartyOf(World);
		UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
		int32 Spent = 0;
		return Party && Wallet && GearRepair::RepairPiece(*Party, Row.Piece, *Wallet, Spent) ? FText::GetEmpty() : Failed;
	}
	if (Tab == EVendorScreenTab::Release)
	{
		const TArray<FLoadoutScreenMember> Members = WoRLoadoutScreen::BuildMembers(World);
		const FLoadoutScreenMember *Whose = Members.FindByPredicate([&Row](const FLoadoutScreenMember &Each) { return Each.Key == Row.Member; });
		if (!Whose)
		{
			return Failed;
		}
		const FEvolutionInventoryEntry *Evolution = VendorScreenRelease::FindEvolution(World, WoRLoadoutScreen::FindBondedEvolution(World, *Whose));
		if (!Evolution)
		{
			return VendorScreenRelease::GetMissing();
		}
		const int32 Price = GetReleasePrice(Evolution->Tier);
		UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
		const FText Refusal = VendorScreenRelease::GetRefusal(Wallet, World, Price);
		if (!Refusal.IsEmpty())
		{
			return Refusal;
		}
		const ECurrencyType Currency = UEconomyService::GetPlaceCurrency(World);
		if (!Wallet->Spend(Currency, Price))
		{
			return Failed;
		}
		const FText Failure = WoRLoadoutScreen::ReleaseEvolution(World, *Whose);
		if (!Failure.IsEmpty())
		{
			Wallet->Add(Currency, Price);
		}
		return Failure;
	}
	if (Tab == EVendorScreenTab::Curses)
	{
		UCurseSubsystem *Curses = CursesOf(World);
		if (!Curses || !UCurseClearWidget::CanClearHere(World))
		{
			return LOCTEXT("CursesInRun", "Brands can be cleansed in the hub, not during a run.");
		}
		FText Refusal;
		return Curses->PayToClearCurse(Row.CurseId, CurrencyWallet::FindFor(Payer), Refusal) ? FText::GetEmpty() : Refusal;
	}
	if (Tab == EVendorScreenTab::Merge)
	{
		AActor *Owner = MemberOwner(World, Member);
		UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
		const FText Refusal = UEconomyService::GetMergeRefusal(Owner, Row.Row.Item.Type, Row.Row.Item.Tier);
		if (!Refusal.IsEmpty())
		{
			return Refusal;
		}
		return Economy && Economy->MergeCrystals(Owner, Row.Row.Item.Type, Row.Row.Item.Tier) ? FText::GetEmpty() : Failed;
	}
	if (Tab == EVendorScreenTab::Upgrade)
	{
		// Q-616
		UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		AActor *Owner = Inventory ? Inventory->GetOwner() : nullptr;
		UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
		VendorScreenUpgrade::EUpgradeKind Kind = VendorScreenUpgrade::EUpgradeKind::Weapon;
		const EItemTier From = VendorScreenUpgrade::OwnedTier(Inventory, Row.Row.GearID, Kind);
		if (TierHelpers::GetTierValue(Row.UpgradeTo) <= TierHelpers::GetTierValue(From))
		{
			return FText::Format(LOCTEXT("UpgradeAlreadyThere", "It is already {0}."), WoRGameNames::GetTierLetter(From));
		}
		const FText Refusal = VendorScreenUpgrade::AffordRefusal(CurrencyWallet::FindFor(Owner), From, Row.UpgradeTo);
		if (!Refusal.IsEmpty())
		{
			return Refusal;
		}
		EItemTier Tier = From;
		while (Economy && TierHelpers::GetTierValue(Tier) < TierHelpers::GetTierValue(Row.UpgradeTo) &&
			   VendorScreenUpgrade::LevelUp(*Economy, Owner, Kind, Row.Row.GearID))
		{
			Tier = VendorScreenUpgrade::OwnedTier(Inventory, Row.Row.GearID, Kind);
		}
		if (Tier == Row.UpgradeTo)
		{
			return FText::GetEmpty();
		}
		return Tier == From ? Failed : FText::Format(LOCTEXT("UpgradeStopped", "Raised to {0}; it couldn't go further."), WoRGameNames::GetTierLetter(Tier));
	}
	if (Tab == EVendorScreenTab::SkillUpgrade)
	{
		UInventoryComponent *Inventory = WoRGive::FindMemberInventory(World, Member);
		UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
		return Economy && Row.Skill.IsValid() && Economy->LevelUpPoolSkill(Inventory ? Inventory->GetOwner() : nullptr, Member, Row.Skill.Get()) ? FText::GetEmpty()
																																			 : Failed;
	}
	return Failed;
}

FText WoRVendorScreen::GetDoneText(EVendorScreenTab Tab, const FVendorScreenRow &Row)
{
	switch (Tab)
	{
	case EVendorScreenTab::Repair:
		return FText::Format(LOCTEXT("DoneRepair", "{0} is repaired."), Row.Name);
	case EVendorScreenTab::Curses:
		return FText::Format(LOCTEXT("DoneCurse", "{0} is cleansed. It may come back."), Row.Name);
	case EVendorScreenTab::Release:
		return FText::Format(LOCTEXT("DoneRelease", "{0} is released and back in the inventory."), Row.Name);
	case EVendorScreenTab::Merge:
		return FText::Format(LOCTEXT("DoneMerge", "Made {0} ({1})."), Row.Name, Row.Tier);
	case EVendorScreenTab::Upgrade:
	case EVendorScreenTab::SkillUpgrade:
		return FText::Format(LOCTEXT("DoneUpgrade", "{0} is now {1}."), Row.Name, WoRGameNames::GetTierLetter(Row.UpgradeTo));
	case EVendorScreenTab::PortalBuy:
		return LOCTEXT("DonePortalBuy", "Bought. It's in the inventory.");
	default:
		return FText::GetEmpty();
	}
}

FText WoRVendorScreen::GetRepairAllConfirmText(const FVendorScreenPage &Page)
{
	return FText::Format(LOCTEXT("ConfirmRepairAll", "Repair everything for {0}?"), Page.AllPay);
}

FText WoRVendorScreen::RepairAll(UWorld *World, AActor *Payer)
{
	UParty *Party = VendorScreenSpiritualist::PartyOf(World);
	UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
	const FText Refusal = GearRepair::GetRefusal(Wallet, Party ? GearRepair::GetPartyRepairCost(*Party) : 0);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	int32 Spent = 0;
	return GearRepair::RepairParty(*Party, *Wallet, Spent) ? FText::GetEmpty() : LOCTEXT("ServiceDidntGoThrough", "Couldn't do that.");
}

FText WoRVendorScreen::AddToCart(AActor *Payer, const FVendorScreenRow &Row, const FLoadoutScreenMember &Member, TArray<FVendorCartLine> &Cart)
{
	if (!Row.Refusal.IsEmpty())
	{
		return Row.Refusal;
	}
	const UObject *Asset = Row.Stock.Asset;
	const bool bStacks = Row.Stock.IsCrystalEntry() || (Asset && (Asset->IsA<UWeaponData>() || Asset->IsA<URingData>()));
	const int32 Units = bStacks ? FMath::Max(1, Row.Stock.Count) : 1;
	FVendorCartLine *Line = !bStacks ? nullptr : Cart.FindByPredicate([&Row, &Member](const FVendorCartLine &InCart)
	{
		return InCart.For == Member.Key && VendorScreenBuild::SameStockLine(InCart.Stock, Row.Stock);
	});
	if (Line)
	{
		Line->Stock.Count += Units;
		return FText::GetEmpty();
	}
	const FName PayerKey = UPoolSubsystem::GetCharacterKey(Payer ? Payer->FindComponentByClass<UCharacterDataComponent>() : nullptr);
	FVendorCartLine &Added = Cart.AddDefaulted_GetRef();
	Added.Stock = Row.Stock;
	Added.Stock.Count = Units;
	Added.For = Member.Key;
	Added.ForName = Member.Key == PayerKey ? WoRGameNames::GetYourselfWord() : Member.Name;
	Added.Name = Row.Name;
	return FText::GetEmpty();
}

bool WoRVendorScreen::RemoveFromCart(const FVendorScreenRow &Row, FName Member, TArray<FVendorCartLine> &Cart)
{
	const auto IsLine = [&Row](const FVendorCartLine &InCart) { return VendorScreenBuild::SameStockLine(InCart.Stock, Row.Stock); };
	int32 Index = Cart.IndexOfByPredicate([&IsLine, Member](const FVendorCartLine &InCart) { return InCart.For == Member && IsLine(InCart); });
	if (Index == INDEX_NONE)
	{
		Index = Cart.FindLastByPredicate(IsLine);
	}
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Cart[Index].Stock.Count -= FMath::Max(1, Row.Stock.Count);
	if (Cart[Index].Stock.Count <= 0)
	{
		Cart.RemoveAt(Index);
	}
	return true;
}

FVendorCartSummary WoRVendorScreen::BuildCartSummary(UWorld *World, AActor *Payer, const TArray<FVendorCartLine> &Cart)
{
	FVendorCartSummary Summary;
	const UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
	if (!Economy || Cart.IsEmpty())
	{
		return Summary;
	}
	const ECurrencyType Place = UEconomyService::GetPlaceCurrency(World);
	const FPurchaseCost Cost = Economy->PreviewCartCost(VendorScreenBuild::AllStock(Cart));
	const UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Payer);
	Summary.Total = VendorScreenBuild::CostText(Cost, Place);
	Summary.After = FText::Format(LOCTEXT("Amount", "{0} {1}"), FText::AsNumber((Wallet ? Wallet->GetBalance(Place) : 0) - Cost.Prisms),
								  WoRGameNames::GetCurrencyName(Place));
	Summary.Refusal = UEconomyService::GetAffordRefusal(Payer, Cost);
	return Summary;
}

FText WoRVendorScreen::GetCartLineText(UWorld *World, const FVendorCartLine &Line)
{
	const UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
	const FText Price = Economy ? VendorScreenBuild::CostText(Economy->PreviewCartCost({Line.Stock}), UEconomyService::GetPlaceCurrency(World)) : FText::GetEmpty();
	const FText What = Line.Stock.Count > 1 ? FText::Format(LOCTEXT("CartCount", "{0} x{1}"), Line.Name, FText::AsNumber(Line.Stock.Count)) : Line.Name;
	return FText::Format(LOCTEXT("CartLine", "{0}, for {1}: {2}"), What, Line.ForName, Price);
}

FText WoRVendorScreen::PurchaseCart(UWorld *World, AActor *Payer, TArray<FVendorCartLine> &Cart)
{
	UEconomyService *Economy = VendorScreenBuild::EconomyOf(World);
	if (!Economy || Cart.IsEmpty())
	{
		return LOCTEXT("CartEmpty", "The cart is empty.");
	}
	const FText Short = BuildCartSummary(World, Payer, Cart).Refusal;
	if (!Short.IsEmpty())
	{
		return Short;
	}
	// shortcut: one receiver's lines are one all-or-nothing purchase, not the whole cart: a later receiver's refusal leaves the earlier ones bought (their lines have left the cart).
	while (!Cart.IsEmpty())
	{
		const FName For = Cart[0].For;
		const FText ForName = Cart[0].ForName;
		const TArray<FMerchantStockEntry> Theirs = VendorScreenBuild::StockFor(Cart, For);
		FText Refusal = Economy->GetPurchaseRefusal(Payer, For, Theirs);
		if (Refusal.IsEmpty() && !Economy->PurchaseFor(Payer, For, Theirs))
		{
			Refusal = LOCTEXT("PurchaseFailed", "Couldn't buy that.");
		}
		if (!Refusal.IsEmpty())
		{
			return FText::Format(LOCTEXT("PurchaseRefusedFor", "For {0}: {1}"), ForName, Refusal);
		}
		Cart.RemoveAll([For](const FVendorCartLine &Line) { return Line.For == For; });
	}
	return FText::GetEmpty();
}

const UMerchantData *WoRVendorScreen::FindMerchant(const UWorld *World, EMerchantType Vendor)
{
	if (World)
	{
		for (TActorIterator<AMerchantInteractable> It(World); It; ++It)
		{
			if (It->Merchant && It->Merchant->MerchantType == Vendor)
			{
				return It->Merchant;
			}
		}
	}
	return nullptr;
}

int32 WoRVendorScreen::GetTakeCount(const FVendorScreenRow &Row, bool bWholeStack)
{
	return Row.Row.IsGear() || Row.Row.IsEvolution() || !bWholeStack ? 1 : FMath::Max(1, Row.Row.Count);
}

TArray<FPauseMenuChip> WoRVendorScreen::BuildChips(const UWorld *World, EMerchantType Vendor)
{
	TArray<FPauseMenuChip> Chips = WoRPauseMenu::BuildHeader(World).Chips;
	Chips.SetNum(FMath::Min(Chips.Num(), VendorScreenBuild::ChipCount));
	if (Vendor == EMerchantType::PortalShop)
	{
		const FText Place = WoRGameNames::GetCurrencyName(UEconomyService::GetPlaceCurrency(World));
		Chips.RemoveAll([&Place](const FPauseMenuChip &Chip) { return !Chip.Label.EqualTo(Place); });
		for (FPauseMenuChip &Chip : Chips)
		{
			// the diamond is a glyph, not a word (culture-invariant, as v6's cell diamonds, D-061)
			Chip.Value = FText::Format(LOCTEXT("ChipDiamond", "{0} {1}"), FText::AsCultureInvariant(TEXT("◆")), Chip.Value);
		}
	}
	return Chips;
}

EVendorStockGroup WoRVendorScreen::GetStockGroup(const FVendorScreenRow &Row)
{
	return Row.Stock.IsCrystalEntry()								? EVendorStockGroup::Item
		   : Row.Icon.Kind == EWoRIconKind::WeaponType				? EVendorStockGroup::Weapon
		   : Row.Icon.Kind == EWoRIconKind::Adapter || Row.Icon.Kind == EWoRIconKind::Ring ? EVendorStockGroup::Adapter
		   : Cast<UApparelData>(Row.Stock.Asset) != nullptr			? EVendorStockGroup::Apparel
																	: EVendorStockGroup::None;
}

bool WoRVendorScreen::HasTileGrid(EVendorScreenTab Tab)
{
	return Tab == EVendorScreenTab::Buy || Tab == EVendorScreenTab::Sell || Tab == EVendorScreenTab::Dismantle || Tab == EVendorScreenTab::Upgrade ||
		   Tab == EVendorScreenTab::SkillUpgrade || Tab == EVendorScreenTab::PortalBuy;
}

TArray<FVendorGridFilter> WoRVendorScreen::GetGridFilters(const TArray<FVendorScreenRow> &Rows, EVendorScreenTab Tab)
{
	TArray<FVendorGridFilter> Kinds;
	if (Tab == EVendorScreenTab::PortalBuy)
	{
		// S-31b: the mockup's chips, always the same five
		for (const EVendorStockGroup Group : {EVendorStockGroup::None, EVendorStockGroup::Weapon, EVendorStockGroup::Adapter, EVendorStockGroup::Item,
											  EVendorStockGroup::Apparel})
		{
			Kinds.AddDefaulted_GetRef().Group = Group;
		}
		return Kinds;
	}
	for (const FVendorScreenRow &Row : Rows)
	{
		if (Row.Icon.Kind == EWoRIconKind::None)
		{
			continue;
		}
		FVendorGridFilter Kind;
		Kind.Kind = Row.Icon.Kind;
		Kind.WeaponType = Row.Icon.WeaponType;
		Kinds.AddUnique(Kind);
	}
	Kinds.Sort([](const FVendorGridFilter &A, const FVendorGridFilter &B)
			   { return A.Kind != B.Kind ? static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind) : static_cast<uint8>(A.WeaponType) < static_cast<uint8>(B.WeaponType); });
	Kinds.Insert(FVendorGridFilter(), 0);
	return Kinds;
}

bool WoRVendorScreen::PassesFilter(const FVendorScreenRow &Row, const FVendorGridFilter &Filter)
{
	if (Filter.Group != EVendorStockGroup::None)
	{
		return GetStockGroup(Row) == Filter.Group;
	}
	return Filter.IsAll() || (Row.Icon.Kind == Filter.Kind && (Filter.Kind != EWoRIconKind::WeaponType || Row.Icon.WeaponType == Filter.WeaponType));
}

FWoRIcon WoRVendorScreen::GetFilterIcon(const FVendorGridFilter &Filter)
{
	FWoRIcon Icon;
	Icon.Kind = Filter.Kind;
	Icon.WeaponType = Filter.WeaponType;
	switch (Filter.Group)
	{
	case EVendorStockGroup::Weapon:
		Icon.Kind = EWoRIconKind::WeaponType;
		Icon.Name = LOCTEXT("FilterWeapon", "Weapon");
		return Icon;
	case EVendorStockGroup::Adapter:
		Icon.Kind = EWoRIconKind::Ring;
		Icon.Name = LOCTEXT("FilterAdapter", "Adapter");
		return Icon;
	case EVendorStockGroup::Item:
		// shortcut: no "item" picture yet (an item's tile uses its effect's), so the word shows; add one with the icon table
		Icon.Kind = EWoRIconKind::None;
		Icon.Name = LOCTEXT("FilterItem", "Item");
		return Icon;
	case EVendorStockGroup::Apparel:
		Icon.Kind = EWoRIconKind::None;  // no apparel picture yet: the word shows
		Icon.Name = LOCTEXT("FilterApparel", "Apparel");
		return Icon;
	default:
		break;
	}
	switch (Filter.Kind)
	{
	case EWoRIconKind::None:
		Icon.Name = LOCTEXT("FilterAll", "All");
		break;
	case EWoRIconKind::WeaponType:
		Icon.Name = WoRGameNames::GetWeaponTypeName(Filter.WeaponType);
		break;
	case EWoRIconKind::Adapter:
	case EWoRIconKind::Ring:
		Icon.Name = LOCTEXT("FilterAdapter", "Adapter");
		break;
	case EWoRIconKind::Stone:
		Icon.Name = LOCTEXT("FilterStone", "Stone");
		break;
	case EWoRIconKind::Element:
	case EWoRIconKind::LooseGem:
		Icon.Name = LOCTEXT("FilterGem", "Gem");
		break;
	default:
		Icon.Name = LOCTEXT("FilterOther", "Other");
		break;
	}
	return Icon;
}

FText WoRVendorScreen::GetGridTitle(EVendorScreenTab Tab)
{
	return Tab == EVendorScreenTab::Buy || Tab == EVendorScreenTab::PortalBuy ? LOCTEXT("GridTitleStock", "Stock")
		   : Tab == EVendorScreenTab::SkillUpgrade ? LOCTEXT("GridTitleSkills", "Learned skills")
												   : LOCTEXT("GridTitleGear", "Your gear");
}

FText WoRVendorScreen::GetGridCount(EMerchantType Vendor, EVendorScreenTab Tab, int32 Count)
{
	if (Tab == EVendorScreenTab::PortalBuy)
	{
		return FText::Format(LOCTEXT("GridCountForSale", "{0} for sale"), Count);
	}
	const bool bSkills = Tab == EVendorScreenTab::SkillUpgrade || (Tab == EVendorScreenTab::Buy && (Vendor == EMerchantType::CombatMaster || Vendor == EMerchantType::SpellShop));
	return bSkills ? FText::Format(LOCTEXT("GridCountSkills", "{0} {0}|plural(one=skill,other=skills)"), Count)
				   : FText::Format(LOCTEXT("GridCountPieces", "{0} {0}|plural(one=piece,other=pieces)"), Count);
}

FString WoRVendorScreen::GetVendorScreenString(UWorld *World, EMerchantType Vendor, AActor *Payer)
{
	const UMerchantData *Merchant = FindMerchant(World, Vendor);
	FString Out = FString::Printf(TEXT("[VendorScreen] %s (%s)"), *WoRGameNames::GetMerchantTypeName(Vendor).ToString(), *GetVendorLine(Vendor).ToString());
	for (const FPauseMenuChip &Chip : BuildChips(World, Vendor))
	{
		Out += FString::Printf(TEXT("  %s %s"), *Chip.Value.ToString(), *Chip.Label.ToString());
	}
	for (const EVendorScreenTab Tab : GetTabs(Vendor))
	{
		if (!IsBuilt(Tab))
		{
			Out += FString::Printf(TEXT("\n  %s: not built yet"), *GetTabName(Tab).ToString());
			continue;
		}
		const auto AddRows = [&Out, Tab](const FText &Whose, const FVendorScreenPage &Page)
		{
			Out += FString::Printf(TEXT("\n  %s, %s: %s"), *GetTabName(Tab).ToString(), *Whose.ToString(), *Page.EmptyNote.ToString());
			for (const FVendorScreenRow &Row : Page.Rows)
			{
				Out += FString::Printf(TEXT("\n    %s (%s) x%d, %s: %s"), *Row.Name.ToString(), *Row.Tier.ToString(), Row.Row.Count, *Row.KindLine.ToString(),
									   Row.Refusal.IsEmpty() ? *Row.Pay.ToString() : *FString::Printf(TEXT("no: %s"), *Row.Refusal.ToString()));
			}
		};
		if (Tab == EVendorScreenTab::ItemSlots || Tab == EVendorScreenTab::Repair || Tab == EVendorScreenTab::Curses || Tab == EVendorScreenTab::Release ||
			Tab == EVendorScreenTab::PortalBuy)
		{
			AddRows(LOCTEXT("WholeParty", "the party"), Tab == EVendorScreenTab::ItemSlots ? BuildItemSlotsPage(World, Payer)
														: Tab == EVendorScreenTab::Repair  ? BuildRepairPage(World, Payer)
														: Tab == EVendorScreenTab::Release ? BuildReleasePage(World, Payer)
														: Tab == EVendorScreenTab::PortalBuy ? BuildPortalShopPage(World, Payer)
																						   : BuildCursesPage(World, Payer));
			continue;
		}
		for (const FLoadoutScreenMember &Member : WoRLoadoutScreen::BuildMembers(World))
		{
			AddRows(Member.Name, Tab == EVendorScreenTab::Buy ? BuildBuyPage(World, Merchant, Payer, Member.Key, {}) : BuildPage(World, Vendor, Tab, Member.Key));
		}
	}
	return Out;
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GVendorScreenPrintCommand(
	TEXT("wor.UI.PrintVendor"),
	TEXT("DEBUG (B-456a to B-456d): what the vendor screen would show for the Blacksmith, the Jeweler, the Spiritualist, the portal shop and the run-start Upgrade (S-69): tabs, rows (Buy: the stock of the vendor in this level; Item slots: each member's pouch; Repair: each worn piece; Curses: each held curse; Merge: each crystal kind at its default tier), pay or refusal."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
		for (const EMerchantType Vendor : {EMerchantType::Blacksmith, EMerchantType::Jeweler, EMerchantType::Spiritualist, EMerchantType::PortalShop,
										   EMerchantType::RunUpgrades})
		{
			UE_LOG(LogWoRUI, Display, TEXT("%s"), *WoRVendorScreen::GetVendorScreenString(World, Vendor, PC ? PC->GetPawn() : nullptr));
		}
	}));
#endif

#undef LOCTEXT_NAMESPACE
