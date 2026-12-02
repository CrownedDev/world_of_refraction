// D-181, D-177, D-195

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Blueprint/UserWidget.h"
#include "CommonInputBaseTypes.h"
#include "CommonInputSettings.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Currency/CurrencyComponent.h"
#include "Currency/EconomyService.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/LoadoutConstants.h"
#include "Party/Party.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Trial/TrialRunSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "UI/Menus/InventoryScreenModel.h"
#include "UI/Menus/InventoryScreenWidget.h"
#include "UI/Menus/LoadoutV2GridModel.h"
#include "UI/Menus/LoadoutV2Model.h"
#include "UI/Menus/LoadoutV2ScreenWidget.h"
#include "UI/Menus/LoadoutV6GearModel.h"
#include "UI/Menus/LoadoutV6ScreenWidget.h"
#include "UI/Menus/VendorScreenModel.h"
#include "UI/Menus/YesNoBox.h"
#include "UI/WoRIconTable.h"

namespace
{
	constexpr int32 SCREEN_PARTY_SIZE = 2;
	constexpr int32 SCREEN_MEMBER = 0;
	constexpr int32 SCREEN_RECEIVER = 1;
	constexpr int32 SCREEN_GEM_COUNT = 3;
	const FCrystalId SCREEN_GEM(ECrystalType::Quartz, EItemTier::F_Tier);
	// S-58 step 5: the gem kinds from Garnet on, as OneInventorySpec's
	constexpr int32 SCREEN_GEM_KINDS = 10;
	const FCrystalId SCREEN_DURABILITY_STONE(ECrystalType::DurabilityStone, EItemTier::F_Tier);
	// S-58 step 5b: a half-worn gem, so D-231's Restore is offered
	constexpr int32 SCREEN_RESTORE_HALF_DIVISOR = 2;
	const TArray<ECrystalType> SCREEN_FILLER_KINDS = {ECrystalType::Garnet, ECrystalType::Sapphire};
	const TArray<EItemTier> SCREEN_TIERS = {EItemTier::F_Tier, EItemTier::E_Tier, EItemTier::D_Tier, EItemTier::C_Tier,
											EItemTier::B_Tier, EItemTier::A_Tier, EItemTier::S_Tier};

	FString AskOf(const ULoadoutV2ScreenWidget *Screen)
	{
		const UWoRYesNoBox *Box = Screen->GetYesNoBox();
		return Box && Box->IsOpen() ? Box->GetQuestion().ToString() : FString();
	}

	void AnswerYes(ULoadoutV2ScreenWidget *Screen)
	{
		if (UWoRYesNoBox *Box = Screen->GetYesNoBox())
		{
			Box->Move();
		}
		Screen->PressA();
	}
}

BEGIN_DEFINE_SPEC(FInventoryScreenSpec, "WoR.UI.InventoryScreen", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UPoolSubsystem *Pool = nullptr;
	UWeaponData *Sword = nullptr;
	UWeaponData *Dagger = nullptr;
	TArray<UCharacterData *> Members;
	TArray<UInventoryComponent *> Inventories;

	FName KeyOf(int32 Index) const { return UPoolSubsystem::GetCharacterKey(Members[Index]); }
	UWorld *World() const { return TestWorld->GetWorld(); }
	bool IsReady() const { return Pool && Inventories.Num() == SCREEN_PARTY_SIZE && !Inventories.Contains(nullptr); }

	UInventoryComponent *SpawnMember(int32 Index)
	{
		AActor *Actor = TestWorld->SpawnCombatant(Members[Index]);
		if (!Actor)
		{
			return nullptr;
		}
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UCurrencyComponent>(Actor);
		UInventoryComponent *Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		Inventory->AddWeapon(Sword);
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		Inventory->SavedLoadouts = {Loadout};
		Inventory->ActiveLoadoutIndex = 0;
		Inventory->LinkLoadoutsToOwned();
		Inventory->DrawSharedGear();
		return Inventory;
	}

	FGuid IDOf(const UWeaponData *Weapon) const
	{
		const FWeaponInventoryEntry *Entry =
			Inventories[SCREEN_MEMBER]->Weapons.FindByPredicate([Weapon](const FWeaponInventoryEntry &E) { return E.Weapon == Weapon; });
		return Entry ? Entry->PersistentID : FGuid();
	}

	void MakeMemberGeneric()
	{
		Members[SCREEN_MEMBER]->CharacterClass = ECharacterClass::Generic;
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].BuildSlotsFromOldFields(ECharacterClass::Generic);
	}

	FGuid AddDagger()
	{
		Inventories[SCREEN_MEMBER]->AddWeapon(Dagger);
		return IDOf(Dagger);
	}

	FInventoryScreenPage PageOf(EInventoryScreenTab Tab) const { return WoRInventoryScreen::BuildPage(World(), KeyOf(SCREEN_MEMBER), Tab); }

	static int32 FindGear(const FInventoryScreenPage &Page, const FGuid &GearID)
	{
		return Page.Tiles.IndexOfByPredicate([&GearID](const FInventoryScreenTile &Tile) { return Tile.Row.GearID == GearID; });
	}

	static const FInventoryScreenTile *FindKind(const FInventoryScreenPage &Page, EInventoryScreenKind Kind)
	{
		return Page.Tiles.FindByPredicate([Kind](const FInventoryScreenTile &Tile) { return Tile.Kind == Kind; });
	}

	TArray<FInventoryScreenVerb> VerbsOf(EInventoryScreenTab Tab, const FInventoryScreenTile &Tile) const
	{
		return WoRInventoryScreen::BuildVerbs(World(), KeyOf(SCREEN_MEMBER), Tab, Tile);
	}

	static const FInventoryScreenVerb *FindVerb(const TArray<FInventoryScreenVerb> &Verbs, EInventoryVerb Verb)
	{
		return Verbs.FindByPredicate([Verb](const FInventoryScreenVerb &Line) { return Line.Verb == Verb; });
	}
END_DEFINE_SPEC(FInventoryScreenSpec)

void FInventoryScreenSpec::Define()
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
		UPartySessionSubsystem *PartySession = TestWorld->GetSubsystem<UPartySessionSubsystem>();
		UParty *Party = PartySession ? PartySession->CreateSoloParty(nullptr, TSoftClassPtr<ACombatCharacter>()) : nullptr;
		if (!TestNotNull(TEXT("Party"), Party) || !TestNotNull(TEXT("Pool"), Pool)) return;
		Party->Members.Empty();
		for (int32 Index = 0; Index < SCREEN_PARTY_SIZE; ++Index)
		{
			UCharacterData *Data = FWoRTestWorld::NewCharacterData();
			Data->Name = FString::Printf(TEXT("Screen member %d"), Index);
			FPartyMember &Member = Party->Members.AddDefaulted_GetRef();
			Member.PawnClass = ACombatCharacter::StaticClass();
			Member.CharacterData = Data;
			Members.Add(Data);
		}
		for (int32 Index = 0; Index < SCREEN_PARTY_SIZE; ++Index)
		{
			Inventories.Add(SpawnMember(Index));
		}
	});

	AfterEach([this]()
	{
		Pool = nullptr;
		Sword = nullptr;
		Dagger = nullptr;
		Members.Empty();
		Inventories.Empty();
		TestWorld.Reset();
	});

	It("on the merged screen (B-598c) the Inventory is a page: the bag fills the grid, the pages turn in a ring, Up reaches the filters then the Gear / Pouch selector", [this]()
	{
		if (!IsReady()) return;
		AddDagger();
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		TestTrue(TEXT("opens on the Inventory page"), Screen->IsOnInventoryPage() && Screen->IsOnInventorySide() && Screen->GetPageIndex() == ULoadoutV2ScreenWidget::INVENTORY_PAGE);
		TestTrue(TEXT("on the Gear tab"), Screen->GetInventoryTab() == EInventoryScreenTab::Gear);
		TestEqual(TEXT("the Gear tab's tiles are the inventory screen's"), Screen->GetInventorySide().Tiles.Num(), PageOf(EInventoryScreenTab::Gear).Tiles.Num());
		TestTrue(TEXT("at least the sword and the dagger"), Screen->GetInventorySide().Tiles.Num() >= 2);
		TestEqual(TEXT("the left column's five to a row"), Screen->GetGridColumns(), WoRLoadoutV2Grid::COLUMNS);
		TestFalse(TEXT("the middle column has the lit tile's details"), Screen->GetDetails().IsEmpty());
		TestFalse(TEXT("no slot is being filled"), Screen->IsGridOpen());

		const int32 FullBefore = Screen->GetFullRefreshCount();
		const int32 LightBefore = Screen->GetLightRefreshCount();
		Screen->MoveInventoryTile(1, 0);
		TestEqual(TEXT("Right: the next tile"), Screen->GetInventoryTile(), 1);
		TestTrue(TEXT("a tile move takes the light view only"), Screen->GetFullRefreshCount() == FullBefore && Screen->GetLightRefreshCount() == LightBefore + 1);
		Screen->MoveInventoryTile(-1, 0);
		Screen->MoveInventoryTile(-1, 0);
		TestTrue(TEXT("Left off the first column: stays on the first tile"), Screen->IsOnInventoryPage() && Screen->GetInventoryTile() == 0);

		Screen->ToggleLoadout();
		TestTrue(TEXT("to the Equipment page: the keys are the loadout's"), Screen->IsLoadoutOpen() && !Screen->IsOnInventorySide() && Screen->GetPageIndex() == ULoadoutV2ScreenWidget::EQUIPMENT_PAGE);
		TestTrue(TEXT("the loadout lists the member's weapon set"), Screen->GetPage().Entries.Num() > 0);
		const int32 ListFullBefore = Screen->GetFullRefreshCount();
		const int32 ListLightBefore = Screen->GetLightRefreshCount();
		Screen->MoveSelection(1);
		TestTrue(TEXT("a move down the loadout's list takes the light view too"), Screen->GetFullRefreshCount() == ListFullBefore && Screen->GetLightRefreshCount() == ListLightBefore + 1);
		Screen->MoveSelection(-1);
		TestFalse(TEXT("no inventory side to cross to (D-249's sides are gone)"), Screen->FocusInventorySide());
		Screen->SwitchTab(-1);
		TestTrue(TEXT("Q from Equipment: back to the Inventory page"), Screen->IsOnInventoryPage());

		Screen->MoveInventoryTile(0, -1);
		TestTrue(TEXT("Up off the top row: the filter row"), Screen->IsOnInventoryFilters() && !Screen->IsOnInventoryKinds());
		Screen->MoveInventoryTile(0, -1);
		TestTrue(TEXT("Up again: the Gear / Pouch selector"), Screen->IsOnInventoryKinds() && !Screen->IsOnInventoryFilters());
		Screen->MoveInventoryTile(1, 0);
		TestTrue(TEXT("Right on the selector: the Pouch, the keys stay on it"), Screen->GetInventoryTab() == EInventoryScreenTab::Pouch && Screen->IsOnInventoryKinds());
		Screen->MoveInventoryTile(0, 1);
		TestTrue(TEXT("Down: the Pouch has no filters, so the tiles"), !Screen->IsOnInventoryKinds() && !Screen->IsOnInventoryFilters());
		Screen->MoveInventoryTile(0, -1);
		TestTrue(TEXT("Up from the Pouch's top row: straight to the selector"), Screen->IsOnInventoryKinds());
		Screen->MoveInventoryTile(1, 0);
		TestTrue(TEXT("no Chest (B-575c): in a ring, straight back to Gear"), Screen->GetInventoryTab() == EInventoryScreenTab::Gear);
		Screen->MoveInventoryTile(0, 1);
		TestTrue(TEXT("Down from the selector on Gear: its filter row"), Screen->IsOnInventoryFilters());
		Screen->MoveInventoryTile(0, -1);
		Screen->PressBack();
		TestTrue(TEXT("Back from the selector: the tiles, the screen stays"), !Screen->IsOnInventoryKinds() && Screen->IsActivated());
		const EInventoryScreenSort SortBefore = Screen->GetInventorySort();
		Screen->CycleInventorySort();
		TestTrue(TEXT("the sort steps on"), Screen->GetInventorySort() == WoRInventoryScreen::GetNextSort(SortBefore));

		Screen->ToggleLoadout();
		Screen->PressA();
		if (TestTrue(TEXT("A on the weapon set opens its window"), Screen->IsAdding()))
		{
			Screen->ToggleLoadout();
			TestTrue(TEXT("the page can't change under a window"), Screen->IsLoadoutOpen() && !Screen->GetMessage().IsEmpty());
			TestTrue(TEXT("and that is the Refused cue (UI_Theme 5a)"), Screen->GetLastCue() == EWoRMenuCue::Refused);
			Screen->PressBack();
			TestTrue(TEXT("Back from the grid: the slots (B-633: the window opens on the grid)"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots);
			Screen->PressBack();
			TestFalse(TEXT("Back again leaves the window"), Screen->IsAdding());
		}
		Screen->ToggleLoadout();
		TestTrue(TEXT("and then back to the Inventory page"), Screen->IsOnInventoryPage() && Screen->IsOnInventorySide());
		TestFalse(TEXT("FocusLoadoutSide is gone (OBSOLETE)"), Screen->FocusLoadoutSide());
	});

	It("B-598c piece 2: the Details column's facts (worn in, owned, sells for) and buttons (Equip on…, Give to…, Sell greyed)", [this]()
	{
		if (!IsReady()) return;
		const FGuid DaggerID = AddDagger();
		const FInventoryScreenPage Gear = PageOf(EInventoryScreenTab::Gear);
		const int32 SwordTile = FindGear(Gear, IDOf(Sword));
		const int32 DaggerTile = FindGear(Gear, DaggerID);
		if (!TestTrue(TEXT("both tiles"), SwordTile != INDEX_NONE && DaggerTile != INDEX_NONE)) return;
		const auto FactOf = [](const TArray<FLoadoutScreenDetail> &Facts, const TCHAR *Label) -> const FLoadoutScreenDetail *
		{ return Facts.FindByPredicate([Label](const FLoadoutScreenDetail &Fact) { return Fact.Label.ToString() == Label; }); };
		const TArray<FLoadoutScreenDetail> SwordFacts = WoRInventoryScreen::BuildFacts(World(), KeyOf(SCREEN_MEMBER), Gear.Tiles[SwordTile]);
		const FLoadoutScreenDetail *SwordWorn = FactOf(SwordFacts, TEXT("Worn in"));
		TestTrue(TEXT("the sword is worn in the active loadout"), SwordWorn && SwordWorn->Value.ToString() != TEXT("Not worn"));
		const FLoadoutScreenDetail *SwordOwned = FactOf(SwordFacts, TEXT("Owned"));
		TestTrue(TEXT("one sword owned"), SwordOwned && SwordOwned->Value.ToString() == TEXT("1"));
		TestNotNull(TEXT("a price by tier"), FactOf(SwordFacts, TEXT("Sells for")));
		const FLoadoutScreenDetail *DaggerWorn = FactOf(WoRInventoryScreen::BuildFacts(World(), KeyOf(SCREEN_MEMBER), Gear.Tiles[DaggerTile]), TEXT("Worn in"));
		TestTrue(TEXT("the dagger is not worn"), DaggerWorn && DaggerWorn->Value.ToString() == TEXT("Not worn"));

		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		const int32 ScreenSword = FindGear(Screen->GetInventorySide(), IDOf(Sword));
		const int32 ScreenDagger = FindGear(Screen->GetInventorySide(), DaggerID);
		const auto LightTile = [Screen](int32 Tile)
		{
			while (Screen->GetInventoryTile() < Tile) Screen->MoveInventoryTile(1, 0);
			while (Screen->GetInventoryTile() > Tile) Screen->MoveInventoryTile(-1, 0);
		};
		LightTile(ScreenSword);
		TestFalse(TEXT("the lit tile's facts are in the Details column"), Screen->GetInventoryFacts().IsEmpty());
		if (!TestEqual(TEXT("three buttons: Equip on, Give to, Sell"), Screen->GetInventoryActions().Num(), 3)) return;
		TestTrue(TEXT("Equip on is open for a weapon"), Screen->GetInventoryActions()[0].Refusal.IsEmpty());
		TestFalse(TEXT("the worn sword can't be given (D-116), with the reason"), Screen->GetInventoryActions()[1].Refusal.IsEmpty());
		TestFalse(TEXT("Sell is greyed: the Blacksmith's"), Screen->GetInventoryActions()[2].Refusal.IsEmpty());
		Screen->PressGive();
		TestFalse(TEXT("a refused Give opens no list, it says why"), Screen->IsGiving() || Screen->GetMessage().IsEmpty());

		LightTile(ScreenDagger);
		TestTrue(TEXT("the spare dagger can be given"), Screen->GetInventoryActions().IsValidIndex(1) && Screen->GetInventoryActions()[1].Refusal.IsEmpty());
		Screen->PressGive();
		TestTrue(TEXT("X: the other members are the buttons"), Screen->IsGiving() && Screen->GetInventoryActions().Num() == SCREEN_PARTY_SIZE - 1);
		Screen->PressBack();
		TestTrue(TEXT("Back: out of the list, the screen stays"), !Screen->IsGiving() && Screen->IsActivated() && Screen->GetInventoryActions().Num() == 3);
		Screen->PressEquipOn();
		TestTrue(TEXT("A, Equip on: the Equipment page, saying what to pick"), Screen->GetPageIndex() == ULoadoutV2ScreenWidget::EQUIPMENT_PAGE && !Screen->GetMessage().IsEmpty());
	});

	It("B-614: a slot's grid has the kind selector: Up reaches it, a refused kind says why, a turn changes the entry's kind and keeps each kind's draft", [this]()
	{
		if (!IsReady()) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		if (!TestTrue(TEXT("the main hand's grid is open"), Screen->IsGridOpen() && Screen->GetSlots().IsValidIndex(0) && Screen->GetSlots()[0] == ELoadoutV2Slot::MainHand)) return;
		const TArray<ELoadoutV2PieceKind> Kinds = Screen->GetGridKinds();
		if (!TestTrue(TEXT("Weapon, Adapter, Evolution, on Weapon"), Kinds == ULoadoutV2ScreenWidget::GetSlotKinds(ELoadoutV2Slot::MainHand) && Screen->GetGridKind() == ELoadoutV2PieceKind::Weapon)) return;
		TestFalse(TEXT("not on the selector yet"), Screen->IsOnGridKinds());
		Screen->MoveInDirection(0, -1);
		TestTrue(TEXT("Up off the top row: the selector"), Screen->IsOnGridKinds());
		TestEqual(TEXT("with the Move cue"), Screen->GetLastCue(), EWoRMenuCue::Move);

		int32 Open = INDEX_NONE;
		for (int32 Index = 1; Index < Kinds.Num(); ++Index)
		{
			const FText Refusal = Screen->GetGridKindRefusal(Kinds[Index]);
			if (Refusal.IsEmpty())
			{
				Open = Open == INDEX_NONE ? Index : Open;
				continue;
			}
			Screen->PickGridKind(Index);
			TestTrue(TEXT("a refused kind: stays on Weapon, says why"), Screen->GetGridKind() == ELoadoutV2PieceKind::Weapon && Screen->GetMessage().EqualTo(Refusal));
		}
		if (Open == INDEX_NONE)
		{
			Screen->TurnGridKind(1);
			TestTrue(TEXT("nothing to turn to: stays, with the reason"), Screen->GetGridKind() == ELoadoutV2PieceKind::Weapon && !Screen->GetMessage().IsEmpty());
			return;
		}
		Screen->TurnGridKind(1);
		TestTrue(TEXT("Right: the first kind that can be turned to (refused ones skipped)"), Screen->GetGridKind() == Kinds[Open]);
		TestTrue(TEXT("the entry is that kind now, its first slot's grid open, the keys still on the selector"),
				 Screen->GetDraft().Kind != ELoadoutV2DraftKind::Weapon && Screen->IsGridOpen() && Screen->IsOnGridKinds());
		Screen->PickGridKind(0);
		TestTrue(TEXT("back to Weapon: the main hand again"), Screen->GetGridKind() == ELoadoutV2PieceKind::Weapon && Screen->GetSlots()[0] == ELoadoutV2Slot::MainHand);
		TestEqual(TEXT("with the weapon draft as it was left: the sword in hand"), Screen->GetDraft().MainHand.PersistentID, IDOf(Sword));
		Screen->MoveInDirection(0, 1);
		TestFalse(TEXT("Down: back to the tiles"), Screen->IsOnGridKinds());
		Screen->PressBack();
		TestTrue(TEXT("Back: the slots, the screen stays"), !Screen->IsGridOpen() && Screen->IsActivated());
	});

	It("B-633 (Q-633): A equips at once: a weapon picked in an entry's grid is in the loadout, and stays after Back, Back", [this]()
	{
		if (!IsReady()) return;
		const FGuid DaggerID = AddDagger();
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		const auto MainHandID = [Inventory]() { return Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.PersistentID; };
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		if (!TestTrue(TEXT("its main hand's grid, no kind rows"), Screen->IsGridOpen() && Screen->GetSlots()[0] == ELoadoutV2Slot::MainHand)) return;
		const int32 DaggerItem = Screen->GetItems().IndexOfByPredicate([&DaggerID](const FLoadoutV2WindowItem &Item) { return Item.Weapon.PersistentID == DaggerID; });
		if (!TestTrue(TEXT("the dagger is a tile"), DaggerItem != INDEX_NONE)) return;
		for (int32 Step = 0; Step < DaggerItem; ++Step)
		{
			Screen->MoveInGrid(1, 0);
		}
		if (!TestEqual(TEXT("the dagger lit"), Screen->GetSelected(), DaggerItem)) return;
		Screen->PressA();
		TestEqual(TEXT("A: the dagger is in the loadout's main hand at once"), MainHandID(), DaggerID);
		TestTrue(TEXT("the window stays open on the slots, editing that entry"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots && Screen->GetDraft().MainHand.PersistentID == DaggerID);
		Screen->PressConfirm();
		TestTrue(TEXT("Y does nothing in the window now"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots);
		Screen->PressBack();
		TestFalse(TEXT("Back closes the window"), Screen->IsAdding());
		Screen->PressBack();
		TestEqual(TEXT("and the dagger stayed (Crown's lost pick)"), MainHandID(), DaggerID);
	});

	It("B-642: an entry's stone row names its stone and tier (Damage Stone (S)), as the crystal row does; Stone only when empty", [this]()
	{
		if (!IsReady()) return;
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		FRuntimeAttachedItem Stone;
		Stone.Kind = EAttachedItemKind::AugmentStone;
		Stone.Crystal = FCrystalAttachment(FCrystalId(ECrystalType::DamageStone, EItemTier::S_Tier), 0);
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.StoneSocket = Stone;
		if (FWeaponInventoryEntry *Owned = Inventory->FindOwnedWeapon(IDOf(Sword)))
		{
			Owned->StoneSocket = Stone;
		}
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		Screen->PressBack();
		const int32 StoneLine = Screen->GetSlots().IndexOfByKey(ELoadoutV2Slot::Socket2);
		if (!TestTrue(TEXT("the entry's slots with a stone row"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots && StoneLine != INDEX_NONE)) return;
		const FString Name = Screen->GetLineName(StoneLine).ToString();
		TestTrue(FString::Printf(TEXT("the stone row names it (%s)"), *Name), Name.Contains(TEXT("Damage Stone")) && Name.Contains(TEXT("(S)")));
	});

	It("B-640 (Q-640): an evolution picked in the grid goes in at once, the grid stays, the old cells list never opens", [this]()
	{
		if (!IsReady()) return;
		MakeMemberGeneric();
		UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
		Evolution->ItemName = TEXT("Screen evolution");
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		if (!TestTrue(TEXT("the evolution is owned"), Inventory->AddEvolutionInstance(Evolution))) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		const int32 EvolutionKind = Screen->GetGridKinds().IndexOfByKey(ELoadoutV2PieceKind::Evolution);
		if (!TestTrue(TEXT("the grid with an Evolution kind"), Screen->IsGridOpen() && EvolutionKind != INDEX_NONE)) return;
		const FText KindRefusal = Screen->GetGridKindRefusal(ELoadoutV2PieceKind::Evolution);
		if (!TestTrue(FString::Printf(TEXT("Evolution can be turned to (%s)"), *KindRefusal.ToString()), KindRefusal.IsEmpty())) return;
		Screen->PickGridKind(EvolutionKind);
		Screen->MoveInDirection(0, 1);
		if (!TestTrue(TEXT("the evolution's grid, keys on its tiles"), Screen->IsGridOpen() && !Screen->IsOnGridKinds() && Screen->GetSlots()[0] == ELoadoutV2Slot::Evolution)) return;
		const int32 Tile = Screen->GetItems().IndexOfByPredicate([Evolution](const FLoadoutV2WindowItem &Item) { return Item.Evolution.Item == Evolution; });
		if (!TestEqual(TEXT("its tile is the lit one"), Screen->GetSelected(), Tile)) return;
		const FString CellsLine = FString::Printf(TEXT("Uses %d cells · %d of %d used"), LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST, Screen->GetPage().CellsUsed, Screen->GetPage().CellsBudget);
		TestTrue(FString::Printf(TEXT("the tile's line says its cells (%s)"), *Screen->GetItems()[Tile].Line.ToString()), Screen->GetItems()[Tile].Line.ToString().EndsWith(CellsLine));
		const FGuid EvolutionID = Screen->GetItems()[Tile].Evolution.InstanceID;
		Screen->PressA();
		TestTrue(TEXT("B-656: the bond is asked first"), Screen->IsSwapAsked());
		AnswerYes(Screen);
		TestNotEqual(TEXT("no ask, no old cells list"), Screen->GetMode(), ELoadoutV2Mode::WindowAsk);
		TestTrue(TEXT("the evolution is in the loadout at once"), Inventory->IsEvolutionInUse(EvolutionID));
		TestTrue(TEXT("the window stays on the evolution's grid"), Screen->IsGridOpen() && Screen->GetSlots()[0] == ELoadoutV2Slot::Evolution);
		TestTrue(TEXT("... its tile lit, the equipped one"), Screen->GetItems().IsValidIndex(Screen->GetSelected()) &&
																 Screen->GetItems()[Screen->GetSelected()].Evolution.InstanceID == EvolutionID &&
																 Screen->GetItems()[Screen->GetSelected()].bEquipped);
		Screen->PressBack();
		Screen->PressBack();
		TestTrue(TEXT("and it stayed after Back, Back"), Inventory->IsEvolutionInUse(EvolutionID));

		UEvolutionItemData *Spare = NewObject<UEvolutionItemData>(GetTransientPackage());
		Spare->ItemName = TEXT("Screen spare evolution");
		if (!TestTrue(TEXT("a spare evolution owned"), Inventory->AddEvolutionInstance(Spare))) return;
		if (!TestTrue(TEXT("the list can add an entry"), Screen->GetMode() == ELoadoutV2Mode::List && Screen->GetPage().bCanAdd)) return;
		Screen->MoveSelection(Screen->FindListLine(ELoadoutV2ListRowKind::AddFrame) - Screen->GetSelected());
		Screen->PressA();
		const int32 NewEvolutionKind = Screen->GetGridKinds().IndexOfByKey(ELoadoutV2PieceKind::Evolution);
		if (!TestTrue(TEXT("a new entry's grid"), Screen->IsGridOpen() && NewEvolutionKind != INDEX_NONE)) return;
		TestTrue(TEXT("Evolution isn't refused for having one"), Screen->GetGridKindRefusal(ELoadoutV2PieceKind::Evolution).IsEmpty());
		Screen->PickGridKind(NewEvolutionKind);
		Screen->MoveInDirection(0, 1);
		const int32 WornTile = Screen->GetItems().IndexOfByPredicate([&EvolutionID](const FLoadoutV2WindowItem &Item) { return Item.Evolution.InstanceID == EvolutionID; });
		const int32 SpareTile = Screen->GetItems().IndexOfByPredicate([Spare](const FLoadoutV2WindowItem &Item) { return Item.Evolution.Item == Spare; });
		if (!TestTrue(TEXT("both evolutions are tiles"), WornTile != INDEX_NONE && SpareTile != INDEX_NONE)) return;
		TestTrue(TEXT("the worn one ticked"), Screen->GetItems()[WornTile].bEquipped);
		TestTrue(FString::Printf(TEXT("the spare one pickable (%s)"), *Screen->GetItems()[SpareTile].Refusal.ToString()), Screen->GetItems()[SpareTile].Refusal.IsEmpty());
		const FGuid SpareID = Screen->GetItems()[SpareTile].Evolution.InstanceID;
		Screen->MoveInGrid(SpareTile - Screen->GetSelected(), 0);
		if (!TestEqual(TEXT("the spare lit"), Screen->GetSelected(), SpareTile)) return;
		TestTrue(TEXT("B-656: a Spiritualist releases the bond first"), Pool->ReleaseEvolutionBond(EvolutionID));
		Screen->PressA();
		AnswerYes(Screen);
		TestTrue(TEXT("A swaps them: the spare is in, the other out"), Inventory->IsEvolutionInUse(SpareID) && !Inventory->IsEvolutionInUse(EvolutionID));
		TestTrue(TEXT("the grid stays"), Screen->IsGridOpen() && Screen->GetSlots()[0] == ELoadoutV2Slot::Evolution);
	});

	It("B-660 (#6): a Resonator's bond ask names the weapon its evolution pushes back to the inventory", [this]()
	{
		if (!IsReady()) return;
		Members[SCREEN_MEMBER]->CharacterClass = ECharacterClass::Resonator;
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].BuildSlotsFromOldFields(ECharacterClass::Resonator);
		UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
		Evolution->ItemName = TEXT("Gale Force");
		if (!TestTrue(TEXT("the evolution is owned"), Inventory->AddEvolutionInstance(Evolution))) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		const int32 EvolutionKind = Screen->GetGridKinds().IndexOfByKey(ELoadoutV2PieceKind::Evolution);
		if (!TestTrue(TEXT("the grid with an Evolution kind"), Screen->IsGridOpen() && EvolutionKind != INDEX_NONE)) return;
		Screen->PickGridKind(EvolutionKind);
		Screen->MoveInDirection(0, 1);
		Screen->PressA();
		const FString Ask = AskOf(Screen);
		TestEqual(TEXT("the ask names the sword going back"), Ask, FString(TEXT("Bond Gale Force? Screen sword goes back to the inventory. Only a Spiritualist can undo this.")));
		Screen->PressA();
		TestTrue(TEXT("A on No: the sword still in its place"), Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.IsValid() && Pool->GetBondedEvolutions().IsEmpty());
	});

	It("B-656 (D-285): an evolution put in the primary place asks first, B changes nothing, A bonds it, and bonded it stays", [this]()
	{
		if (!IsReady()) return;
		MakeMemberGeneric();
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
		Evolution->ItemName = TEXT("Gale Force");
		UEvolutionItemData *Spare = NewObject<UEvolutionItemData>(GetTransientPackage());
		Spare->ItemName = TEXT("Screen spare evolution");
		if (!TestTrue(TEXT("two evolutions owned"), Inventory->AddEvolutionInstance(Evolution) && Inventory->AddEvolutionInstance(Spare))) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		const int32 EvolutionKind = Screen->GetGridKinds().IndexOfByKey(ELoadoutV2PieceKind::Evolution);
		if (!TestTrue(TEXT("the grid with an Evolution kind"), Screen->IsGridOpen() && EvolutionKind != INDEX_NONE)) return;
		Screen->PickGridKind(EvolutionKind);
		Screen->MoveInDirection(0, 1);
		const int32 Tile = Screen->GetItems().IndexOfByPredicate([Evolution](const FLoadoutV2WindowItem &Item) { return Item.Evolution.Item == Evolution; });
		if (!TestTrue(TEXT("its tile"), Tile != INDEX_NONE)) return;
		Screen->MoveInGrid(Tile - Screen->GetSelected(), 0);
		if (!TestEqual(TEXT("its tile lit"), Screen->GetSelected(), Tile)) return;
		const FGuid EvolutionID = Screen->GetItems()[Tile].Evolution.InstanceID;

		Screen->PressA();
		const FString Ask = AskOf(Screen);
		TestTrue(FString::Printf(TEXT("A asks in the Yes / No box (%s)"), *Ask), Screen->IsSwapAsked() && Ask.Contains(TEXT("Bond Gale Force? Screen sword goes back to the inventory. Only a Spiritualist can undo this.")));
		TestFalse(TEXT("B-660: No is lit first"), Screen->GetYesNoBox()->IsYesLit());
		TestFalse(TEXT("nothing in yet"), Inventory->IsEvolutionInUse(EvolutionID) || Pool->IsEvolutionBonded(EvolutionID));
		Screen->PressBack();
		TestTrue(TEXT("B cancels: the grid stays, nothing in, no bond"), !Screen->IsSwapAsked() && Screen->IsGridOpen() &&
																		  !Inventory->IsEvolutionInUse(EvolutionID) && !Pool->IsEvolutionBonded(EvolutionID));
		Screen->PressA();
		Screen->PressA();
		TestTrue(TEXT("B-660: A on No answers No: nothing in, no bond, the box closed"), !Screen->IsSwapAsked() && AskOf(Screen).IsEmpty() &&
																						 !Inventory->IsEvolutionInUse(EvolutionID) && !Pool->IsEvolutionBonded(EvolutionID));
		Screen->PressA();
		AnswerYes(Screen);
		TestTrue(TEXT("A, Yes: in and bonded"), Inventory->IsEvolutionInUse(EvolutionID) && Pool->IsEvolutionBonded(EvolutionID));
		TestTrue(FString::Printf(TEXT("B-660: the notice after names what the ask named (%s)"), *Screen->GetMessage().ToString()),
				 Screen->GetMessage().ToString().Contains(TEXT("Screen sword moved to your inventory.")));

		const FText Bonded = FText::FromString(TEXT("Bonded: a Spiritualist can release it."));
		ULoadoutComponent *Loadout = Inventory->GetOwner()->FindComponentByClass<ULoadoutComponent>();
		if (!TestNotNull(TEXT("loadout"), Loadout)) return;
		FText Refusal;
		const bool bOff = Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [](FCombatLoadout &Changed)
												 {
													 Changed.PrimarySlotType = EPrimarySlotType::None;
													 Changed.PrimaryEvolutionInstance = FGuid();
												 },
												 Refusal);
		TestFalse(TEXT("taking it off is refused"), bOff);
		TestEqual(TEXT("... saying why"), Refusal.ToString(), Bonded.ToString());

		const int32 SpareTile = Screen->GetItems().IndexOfByPredicate([Spare](const FLoadoutV2WindowItem &Item) { return Item.Evolution.Item == Spare; });
		if (!TestTrue(TEXT("the spare's tile"), SpareTile != INDEX_NONE)) return;
		const FGuid SpareID = Screen->GetItems()[SpareTile].Evolution.InstanceID;
		Screen->MoveInGrid(SpareTile - Screen->GetSelected(), 0);
		Screen->PressA();
		Screen->PressA();
		TestTrue(TEXT("swapping it out is refused"), Inventory->IsEvolutionInUse(EvolutionID) && !Inventory->IsEvolutionInUse(SpareID) && Pool->IsEvolutionBonded(EvolutionID));
		TestTrue(FString::Printf(TEXT("... the screen says why (%s)"), *Screen->GetMessage().ToString()), Screen->GetMessage().ToString().Contains(Bonded.ToString()));

		Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryEvolution.CurrentDurability = 0;
		TestTrue(TEXT("worn to nothing, it leaves its place"), Loadout->ClearBrokenPrimaryEvolution());
		TestFalse(TEXT("... and its bond ends, no Spiritualist needed"), Pool->IsEvolutionBonded(EvolutionID));
	});

	It("B-665 (D-287, D-285): a Refractor's bonded evolution is never swapped out by a new weapon", [this]()
	{
		if (!IsReady()) return;
		const FGuid DaggerID = AddDagger();
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
		Evolution->ItemName = TEXT("Gale Force");
		if (!TestTrue(TEXT("the evolution is owned"), Inventory->AddEvolutionInstance(Evolution))) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		const int32 EvolutionKind = Screen->GetGridKinds().IndexOfByKey(ELoadoutV2PieceKind::Evolution);
		if (!TestTrue(TEXT("the grid with an Evolution kind"), Screen->IsGridOpen() && EvolutionKind != INDEX_NONE)) return;
		Screen->PickGridKind(EvolutionKind);
		Screen->MoveInDirection(0, 1);
		Screen->PressA();
		AnswerYes(Screen);
		const FGuid EvolutionID = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryEvolutionInstance;
		if (!TestTrue(TEXT("in its one place and bonded"), EvolutionID.IsValid() && Pool->IsEvolutionBonded(EvolutionID))) return;

		ULoadoutComponent *Loadout = Inventory->GetOwner()->FindComponentByClass<ULoadoutComponent>();
		const FWeaponInventoryEntry *Dagger = Inventory->FindOwnedWeapon(DaggerID);
		if (!TestNotNull(TEXT("loadout"), Loadout) || !TestNotNull(TEXT("the dagger"), Dagger)) return;
		FLoadoutV2Draft Pick;
		Pick.Kind = ELoadoutV2DraftKind::Weapon;
		Pick.MainHand = *Dagger;
		FText Refusal;
		const bool bSwapped = Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [&Pick](FCombatLoadout &Changed)
													 {
														 FText Ignored;
														 WoRLoadoutV2::ApplyDraft(Changed, ECharacterClass::Caster, Pick, Ignored);
													 },
													 Refusal);
		TestFalse(TEXT("the dagger doesn't swap it out"), bSwapped);
		TestEqual(TEXT("... saying why"), Refusal.ToString(), FString(TEXT("Bonded: a Spiritualist can release it.")));
		const FCombatLoadout &After = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		TestTrue(TEXT("the evolution stays, the dagger isn't worn"), After.PrimaryEvolutionInstance == EvolutionID && !After.PrimaryWeapon.IsValid());
	});

	It("B-656 (D-285, Q-656): the Spiritualist's Release, paid in the place's currency, frees the bonded evolution with wear", [this]()
	{
		if (!IsReady()) return;
		MakeMemberGeneric();
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		AActor *Payer = Inventory->GetOwner();
		UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
		Evolution->ItemName = TEXT("Gale Force");
		if (!TestTrue(TEXT("the evolution is owned"), Inventory->AddEvolutionInstance(Evolution))) return;
		UEvolutionInventoryComponent *Owned = Payer->FindComponentByClass<UEvolutionInventoryComponent>();
		UCurrencyComponent *Wallet = Payer->FindComponentByClass<UCurrencyComponent>();
		ULoadoutComponent *Loadout = Payer->FindComponentByClass<ULoadoutComponent>();
		if (!TestTrue(TEXT("its components"), Owned && Wallet && Loadout && Owned->Entries.Num() == 1)) return;
		const FGuid EvolutionID = Owned->Entries[0].InstanceID;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		Screen->PickGridKind(Screen->GetGridKinds().IndexOfByKey(ELoadoutV2PieceKind::Evolution));
		Screen->MoveInDirection(0, 1);
		Screen->PressA();
		AnswerYes(Screen);
		if (!TestTrue(TEXT("in the primary place, bonded"), Inventory->IsEvolutionInUse(EvolutionID) && Pool->IsEvolutionBonded(EvolutionID))) return;
		const int32 WornDurability = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryEvolution.CurrentDurability;

		const ECurrencyType Currency = UEconomyService::GetPlaceCurrency(World());
		Wallet->Spend(Currency, Wallet->GetBalance(Currency));
		FVendorScreenPage Page = WoRVendorScreen::BuildReleasePage(World(), Payer);
		if (!TestEqual(TEXT("one row: the bonded member"), Page.Rows.Num(), 1)) return;
		TestEqual(TEXT("the member's row"), Page.Rows[0].Member, KeyOf(SCREEN_MEMBER));
		TestFalse(TEXT("greyed with no money"), Page.Rows[0].Refusal.IsEmpty());
		TestFalse(TEXT("Release refused with no money"), WoRVendorScreen::RunService(World(), Payer, KeyOf(SCREEN_MEMBER), EVendorScreenTab::Release, Page.Rows[0]).IsEmpty());
		TestTrue(TEXT("... the bond stays"), Pool->IsEvolutionBonded(EvolutionID));

		TestTrue(TEXT("B-656b: an S release costs more than an F one (by tier)"),
				 WoRVendorScreen::GetReleasePrice(EItemTier::S_Tier) > WoRVendorScreen::GetReleasePrice(EItemTier::F_Tier));
		Wallet->Add(Currency, WoRVendorScreen::GetReleasePrice(Owned->Entries[0].Tier) - 1);
		Page = WoRVendorScreen::BuildReleasePage(World(), Payer);
		TestFalse(TEXT("B-656b: one short of its tier's price, still greyed"), Page.Rows[0].Refusal.IsEmpty());
		Wallet->Add(Currency, 1);
		Page = WoRVendorScreen::BuildReleasePage(World(), Payer);
		TestTrue(TEXT("B-656b: its tier's price pays"), Page.Rows[0].Refusal.IsEmpty());
		const FText Done = WoRVendorScreen::RunService(World(), Payer, KeyOf(SCREEN_MEMBER), EVendorScreenTab::Release, Page.Rows[0]);
		TestTrue(FString::Printf(TEXT("released (%s)"), *Done.ToString()), Done.IsEmpty());
		TestFalse(TEXT("no bond"), Pool->IsEvolutionBonded(EvolutionID));
		TestFalse(TEXT("off the loadout"), Inventory->IsEvolutionInUse(EvolutionID));
		TestNotEqual(TEXT("the place is no evolution's: switching is free"), Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimarySlotType, EPrimarySlotType::Evolution);
		TestTrue(FString::Printf(TEXT("it wore (%d < %d)"), Owned->Entries[0].CurrentDurability, WornDurability), Owned->Entries[0].CurrentDurability < WornDurability);
		TestEqual(TEXT("paid"), Wallet->GetBalance(Currency), 0);
		TestTrue(TEXT("the Release tab is empty now"), WoRVendorScreen::BuildReleasePage(World(), Payer).Rows.IsEmpty());
	});

	It("B-656 (D-285): a new run ends every bond; the bond is saved and a bond whose evolution is gone is left out (D-059)", [this]()
	{
		if (!IsReady()) return;
		FEvolutionInventoryEntry Entry;
		Entry.InstanceID = FGuid::NewGuid();
		Entry.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
		Pool->AddEvolutionToPool(Entry);
		Pool->BondEvolution(Entry.InstanceID);
		FSavedPool Saved = USaveSubsystem::CapturePool(*Pool);
		TestTrue(TEXT("the bond is saved"), Saved.BondedEvolutions.Contains(Entry.InstanceID));
		Saved.BondedEvolutions.Add(FGuid::NewGuid());

		FWoRTestWorld After;
		if (!TestTrue(TEXT("second world"), After.Create())) return;
		UPoolSubsystem *Loaded = After.GetSubsystem<UPoolSubsystem>();
		if (!TestNotNull(TEXT("second pool"), Loaded)) return;
		USaveSubsystem::RestorePool(Saved, *Loaded);
		TestTrue(TEXT("the bond is back"), Loaded->IsEvolutionBonded(Entry.InstanceID));
		TestEqual(TEXT("... the gone one left out"), Loaded->GetBondedEvolutions().Num(), 1);

		UTrialRunSubsystem *TrialRun = TestWorld->GetSubsystem<UTrialRunSubsystem>();
		if (!TestNotNull(TEXT("trial run"), TrialRun)) return;
		TrialRun->StartRunGearAndGold();
		TestFalse(TEXT("a new run: no bond"), Pool->IsEvolutionBonded(Entry.InstanceID));
	});

	It("B-640b (Crown): a new entry shows no socket rows before the main hand, the off hand dimmed; a picked weapon brings its sockets", [this]()
	{
		if (!IsReady()) return;
		MakeMemberGeneric();
		const FGuid DaggerID = AddDagger();
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		if (!TestTrue(TEXT("the list can add an entry"), Screen->GetPage().bCanAdd)) return;
		Screen->MoveSelection(Screen->FindListLine(ELoadoutV2ListRowKind::AddFrame) - Screen->GetSelected());
		Screen->PressA();
		if (!TestTrue(TEXT("a new weapon entry"), Screen->IsGridOpen() && !Screen->GetDraft().MainHand.IsValid())) return;
		TestTrue(TEXT("only Main hand and Off hand"), Screen->GetSlots() == TArray<ELoadoutV2Slot>{ELoadoutV2Slot::MainHand, ELoadoutV2Slot::OffHand});
		const int32 DaggerTile = Screen->GetItems().IndexOfByPredicate([&DaggerID](const FLoadoutV2WindowItem &Item) { return Item.Weapon.PersistentID == DaggerID; });
		Screen->PressBack();
		const int32 OffHand = Screen->GetSlots().IndexOfByKey(ELoadoutV2Slot::OffHand);
		TestTrue(TEXT("Off hand is dimmed"), Screen->IsLineRefused(OffHand));
		TestTrue(FString::Printf(TEXT("its middle column says to pick the main hand first (%s)"), *Screen->GetLineDetail(OffHand).ToString()),
				 Screen->GetLineDetail(OffHand).ToString().Contains(TEXT("main hand")));
		TestFalse(TEXT("Main hand is not dimmed"), Screen->IsLineRefused(Screen->GetSlots().IndexOfByKey(ELoadoutV2Slot::MainHand)));
		Screen->MoveSelection(1);
		if (!TestEqual(TEXT("Off hand lit"), Screen->GetSelected(), OffHand)) return;
		Screen->PressA();
		TestTrue(TEXT("A keeps the slots"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots);
		TestTrue(FString::Printf(TEXT("the message line says why (%s)"), *Screen->GetMessage().ToString()), Screen->GetMessage().ToString().Contains(TEXT("main hand")));

		Screen->MoveSelection(-1);
		Screen->PressA();
		if (!TestTrue(TEXT("the dagger is a free tile"), Screen->IsGridOpen() && Screen->GetItems().IsValidIndex(DaggerTile))) return;
		Screen->DoubleClickTile(DaggerTile);
		if (!TestEqual(TEXT("the dagger in the main hand"), Screen->GetDraft().MainHand.PersistentID, DaggerID)) return;
		TestTrue(TEXT("its sockets now show"), Screen->GetSlots().Contains(ELoadoutV2Slot::Socket1) && Screen->GetSlots().Contains(ELoadoutV2Slot::Socket2));
		TestFalse(TEXT("Off hand no longer dimmed"), Screen->IsLineRefused(Screen->GetSlots().IndexOfByKey(ELoadoutV2Slot::OffHand)));
	});

	It("B-640b (Q-640b): in a new entry's main hand grid a click lights a weapon, a double-click puts it in; a refused one is locked and Enter keeps the grid", [this]()
	{
		if (!IsReady()) return;
		MakeMemberGeneric();
		const FGuid DaggerID = AddDagger();
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		if (!TestTrue(TEXT("the list can add an entry"), Screen->GetPage().bCanAdd)) return;
		Screen->MoveSelection(Screen->FindListLine(ELoadoutV2ListRowKind::AddFrame) - Screen->GetSelected());
		Screen->PressA();
		if (!TestTrue(TEXT("a new weapon entry's main hand grid"), Screen->IsGridOpen() && !Screen->GetDraft().MainHand.IsValid())) return;
		const auto TileOf = [Screen](const FGuid &ID)
		{ return Screen->GetItems().IndexOfByPredicate([&ID](const FLoadoutV2WindowItem &Item) { return Item.Weapon.PersistentID == ID; }); };

		const int32 SwordTile = TileOf(IDOf(Sword));
		if (!TestTrue(TEXT("the worn sword is a tile"), SwordTile != INDEX_NONE)) return;
		TestTrue(TEXT("locked (the lock mark)"), Screen->GetGridTiles()[SwordTile].bLocked);
		TestFalse(TEXT("its reason"), Screen->GetItems()[SwordTile].Refusal.IsEmpty());
		Screen->ClickTile(SwordTile);
		Screen->PressA();
		TestTrue(TEXT("Enter on it: still the grid"), Screen->IsGridOpen());
		TestEqual(TEXT("the same tile lit"), Screen->GetSelected(), SwordTile);
		TestEqual(TEXT("the reason on the message line"), Screen->GetMessage().ToString(), Screen->GetItems()[SwordTile].Refusal.ToString());

		const int32 DaggerTile = TileOf(DaggerID);
		if (!TestTrue(TEXT("the spare dagger is a tile, free"), DaggerTile != INDEX_NONE && Screen->GetItems()[DaggerTile].Refusal.IsEmpty())) return;
		Screen->ClickTile(DaggerTile);
		TestEqual(TEXT("a click lights it"), Screen->GetSelected(), DaggerTile);
		TestFalse(TEXT("... and puts nothing in"), Screen->GetDraft().MainHand.IsValid());
		Screen->DoubleClickTile(DaggerTile);
		TestEqual(TEXT("a double-click fills Main hand"), Screen->GetDraft().MainHand.PersistentID, DaggerID);
		TestTrue(TEXT("... in the loadout: the window edits the new entry"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots);
	});

	It("B-660b: Remove on a filled crystal socket asks in the Yes / No box; No keeps the gem, Yes destroys it", [this]()
	{
		if (!IsReady()) return;
		const FCrystalId Worn(ECrystalType::Garnet, EItemTier::F_Tier);
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		const UCrystalInventoryComponent *Pouch = Inventory->GetOwner()->FindComponentByClass<UCrystalInventoryComponent>();
		if (!TestNotNull(TEXT("the pouch"), Pouch)) return;
		Inventory->AddCrystal(Worn);
		if (!TestTrue(TEXT("the Garnet in the sword"), Inventory->AttachCrystalToWeapon(IDOf(Sword), Worn))) return;
		const auto SwordHasGem = [Inventory, this]()
		{
			const FWeaponInventoryEntry *Owned = Inventory->FindOwnedWeapon(IDOf(Sword));
			return Owned && !Owned->AttachedItem.IsEmpty();
		};
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		Screen->PressBack();
		const int32 SocketLine = Screen->GetSlots().IndexOfByKey(ELoadoutV2Slot::Socket1);
		if (!TestTrue(TEXT("the sword's slots, with the crystal socket"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots && SocketLine != INDEX_NONE)) return;
		Screen->MoveSelection(SocketLine - Screen->GetSelected());
		Screen->PressA();
		const int32 WornTile = Screen->GetItems().IndexOfByPredicate([](const FLoadoutV2WindowItem &Item) { return Item.bEquipped; });
		if (!TestTrue(TEXT("the worn Garnet's tile"), WornTile != INDEX_NONE)) return;
		Screen->ClickTile(WornTile);

		Screen->PressA();
		TestTrue(FString::Printf(TEXT("A on the worn gem asks in the box, No lit (%s)"), *AskOf(Screen)),
				 AskOf(Screen).Contains(TEXT("comes out and is destroyed")) && !Screen->GetYesNoBox()->IsYesLit());
		TestTrue(TEXT("... the Garnet still in"), SwordHasGem());
		Screen->PressA();
		TestTrue(TEXT("A on No answers No: the box closed, the Garnet still in"), AskOf(Screen).IsEmpty() && SwordHasGem());
		Screen->PressA();
		Screen->PressBack();
		TestTrue(TEXT("B is No too"), AskOf(Screen).IsEmpty() && SwordHasGem() && Screen->GetMode() == ELoadoutV2Mode::WindowItems);
		Screen->PressA();
		AnswerYes(Screen);
		TestFalse(TEXT("Yes takes it off"), SwordHasGem());
		TestEqual(TEXT("the Garnet is destroyed, not back in the pouch"), Pouch->GetCount(Worn), 0);
	});

	It("B-648 (Q-648): a filled crystal socket lists the other crystals beside the worn one; A asks first, B cancels, A again swaps and the worn gem is gone", [this]()
	{
		if (!IsReady()) return;
		const FCrystalId Worn(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Spare(ECrystalType::Sapphire, EItemTier::F_Tier);
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		const UCrystalInventoryComponent *Pouch = Inventory->GetOwner()->FindComponentByClass<UCrystalInventoryComponent>();
		if (!TestNotNull(TEXT("the pouch"), Pouch)) return;
		Inventory->AddCrystal(Worn);
		if (!TestTrue(TEXT("the Garnet in the sword"), Inventory->AttachCrystalToWeapon(IDOf(Sword), Worn))) return;
		Inventory->AddCrystal(Spare);
		const auto SwordGem = [Inventory, this]()
		{
			const FWeaponInventoryEntry *Owned = Inventory->FindOwnedWeapon(IDOf(Sword));
			return Owned ? Owned->AttachedItem.Crystal.Id : FCrystalId();
		};
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->PressA();
		Screen->PressBack();
		const int32 SocketLine = Screen->GetSlots().IndexOfByKey(ELoadoutV2Slot::Socket1);
		if (!TestTrue(TEXT("the sword's slots, with the crystal socket"), Screen->GetMode() == ELoadoutV2Mode::WindowSlots && SocketLine != INDEX_NONE)) return;
		Screen->MoveSelection(SocketLine - Screen->GetSelected());
		Screen->PressA();
		const int32 SpareTile = Screen->GetItems().IndexOfByPredicate([&Spare](const FLoadoutV2WindowItem &Item) { return !Item.bEquipped && Item.Socket.Crystal == Spare; });
		if (!TestTrue(TEXT("the worn Garnet ticked, the Sapphire beside it"),
					  Screen->GetItems().ContainsByPredicate([](const FLoadoutV2WindowItem &Item) { return Item.bEquipped; }) && SpareTile != INDEX_NONE)) return;
		TestTrue(TEXT("the Sapphire can be picked"), Screen->GetItems()[SpareTile].Refusal.IsEmpty());

		Screen->ClickTile(SpareTile);
		Screen->PressA();
		TestTrue(FString::Printf(TEXT("A asks first (%s)"), *AskOf(Screen)), Screen->IsSwapAsked() && AskOf(Screen).Contains(TEXT("will be destroyed")));
		TestTrue(TEXT("... the Garnet still in"), SwordGem() == Worn);
		Screen->PressBack();
		TestTrue(TEXT("B cancels; the grid stays"), !Screen->IsSwapAsked() && Screen->GetMode() == ELoadoutV2Mode::WindowItems && SwordGem() == Worn);
		Screen->PressA();
		Screen->PressA();
		TestTrue(TEXT("B-660: A on No answers No; the Garnet still in"), !Screen->IsSwapAsked() && SwordGem() == Worn);
		Screen->PressA();
		AnswerYes(Screen);
		TestTrue(TEXT("A again swaps: the Sapphire in the sword"), SwordGem() == Spare);
		TestEqual(TEXT("the Garnet is destroyed, not back in the pouch"), Pouch->GetCount(Worn), 0);
		TestEqual(TEXT("the Sapphire left the pouch"), Pouch->GetCount(Spare), 0);
	});

	Describe("B-655 (Q-655): a set kept in the inventory, and Y Options on a grid tile", [this]()
	{
		const auto MakeSet = [this](FGuid &OutMain, FGuid &OutOff)
		{
			MakeMemberGeneric();
			Dagger->WeaponType = EWeaponType::Sword;
			Dagger->Handling = EWeaponHandling::SingleOrDual;
			UWeaponData *Shield = NewObject<UWeaponData>(GetTransientPackage());
			Shield->Name = TEXT("Screen shield");
			Shield->WeaponType = EWeaponType::Shield;
			Shield->Handling = EWeaponHandling::DualOnly;
			OutMain = AddDagger();
			Inventories[SCREEN_MEMBER]->AddWeapon(Shield);
			OutOff = IDOf(Shield);
			Pool->LinkGearSet(OutMain, OutOff);
		};
		const auto OpenMainHandGrid = [this]()
		{
			ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
			if (!Screen)
			{
				return Screen;
			}
			Screen->ActivateWidget();
			Screen->ToggleLoadout();
			Screen->MoveSelection(Screen->FindListLine(ELoadoutV2ListRowKind::AddFrame) - Screen->GetSelected());
			Screen->PressA();
			return Screen;
		};
		const auto TileOf = [](const ULoadoutV2ScreenWidget *Screen, const FGuid &ID, bool bSet)
		{
			return Screen->GetItems().IndexOfByPredicate([&ID, bSet](const FLoadoutV2WindowItem &Item) { return Item.Weapon.PersistentID == ID && Item.IsSet() == bSet; });
		};

		It("shows the set as one tile; Y opens Swap and Break down, B closes them, and Swap puts both hands in", [this, MakeSet, OpenMainHandGrid, TileOf]()
		{
			if (!IsReady()) return;
			FGuid Main, Off;
			MakeSet(Main, Off);
			ULoadoutV2ScreenWidget *Screen = OpenMainHandGrid();
			if (!TestTrue(TEXT("a new entry's main hand grid"), Screen && Screen->IsGridOpen())) return;
			const int32 SetTile = TileOf(Screen, Main, true);
			if (!TestTrue(TEXT("the set is one tile"), SetTile != INDEX_NONE && Screen->GetItems()[SetTile].SetOffHand.PersistentID == Off)) return;
			TestTrue(TEXT("its pieces have no tile alone"), TileOf(Screen, Main, false) == INDEX_NONE && TileOf(Screen, Off, false) == INDEX_NONE);
			TestTrue(TEXT("named for both"), Screen->GetItems()[SetTile].Name.ToString().Contains(TEXT("+")));

			Screen->ClickTile(SetTile);
			Screen->PressConfirm();
			TestTrue(TEXT("Y opens its options"), Screen->IsPieceOptionsOpen());
			TestTrue(TEXT("Swap, then Break down"),
					 Screen->GetPieceOptions() == TArray<ELoadoutV2PieceOption>({ELoadoutV2PieceOption::Swap, ELoadoutV2PieceOption::BreakDown}));
			Screen->PressBack();
			TestTrue(TEXT("B closes them; the grid stays"), !Screen->IsPieceOptionsOpen() && Screen->IsGridOpen() && Pool->GetSetPartner(Main) == Off);

			Screen->PressConfirm();
			Screen->PressA();
			TestEqual(FString::Printf(TEXT("the main hand in (%s)"), *Screen->GetMessage().ToString()), Screen->GetDraft().MainHand.PersistentID, Main);
			TestEqual(TEXT("the off hand with it"), Screen->GetDraft().OffHand.PersistentID, Off);
		});

		It("Break down asks first, B cancels, A again splits the set and destroys both hands' crystal and stone (D-231)", [this, MakeSet, OpenMainHandGrid, TileOf]()
		{
			if (!IsReady()) return;
			FGuid Main, Off;
			MakeSet(Main, Off);
			UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
			const UCrystalInventoryComponent *Pouch = Inventory->GetOwner()->FindComponentByClass<UCrystalInventoryComponent>();
			const FCrystalId Gem(ECrystalType::Garnet, EItemTier::F_Tier);
			Inventory->AddCrystal(Gem);
			if (!TestTrue(TEXT("the Garnet in the main hand"), Pouch && Inventory->AttachCrystalToWeapon(Main, Gem))) return;
			FRuntimeAttachedItem Stone;
			Stone.Kind = EAttachedItemKind::AugmentStone;
			Stone.Crystal = FCrystalAttachment(FCrystalId(ECrystalType::DamageStone, EItemTier::F_Tier), 0);
			Inventory->FindOwnedWeapon(Off)->StoneSocket = Stone;

			ULoadoutV2ScreenWidget *Screen = OpenMainHandGrid();
			if (!TestTrue(TEXT("the grid"), Screen && Screen->IsGridOpen())) return;
			Screen->ClickTile(TileOf(Screen, Main, true));
			Screen->PressConfirm();
			Screen->MoveInDirection(1, 0);
			TestEqual(TEXT("Right lights Break down"), Screen->GetPieceOptionIndex(), 1);
			Screen->PressA();
			TestTrue(FString::Printf(TEXT("A asks first (%s)"), *Screen->GetMessage().ToString()), Screen->IsPieceOptionAsked());
			TestTrue(TEXT("... nothing changed yet"), Pool->GetSetPartner(Main) == Off && !Inventory->FindOwnedWeapon(Main)->AttachedItem.IsEmpty());
			Screen->PressBack();
			TestTrue(TEXT("B cancels: still a set, the Garnet in"), !Screen->IsPieceOptionsOpen() && Pool->GetSetPartner(Main) == Off &&
																	 !Inventory->FindOwnedWeapon(Main)->AttachedItem.IsEmpty());

			Screen->PressConfirm();
			Screen->MoveInDirection(1, 0);
			Screen->PressA();
			TestTrue(TEXT("B-660: asked in the Yes / No box"), AskOf(Screen).Contains(TEXT("will be destroyed")));
			AnswerYes(Screen);
			TestTrue(TEXT("the set is split"), Pool->GetGearSets().IsEmpty());
			TestTrue(TEXT("the main hand's crystal is gone"), Inventory->FindOwnedWeapon(Main)->AttachedItem.IsEmpty());
			TestTrue(TEXT("the off hand's stone is gone"), Inventory->FindOwnedWeapon(Off)->StoneSocket.IsEmpty());
			TestEqual(TEXT("destroyed, not back in the pouch"), Pouch->GetCount(Gem), 0);
			TestTrue(TEXT("the main hand is a tile alone again"), TileOf(Screen, Main, false) != INDEX_NONE);
		});

		It("Strip sockets empties one piece; a prebuilt's fixed crystal stays and only its stone comes off (B-532)", [this, OpenMainHandGrid, TileOf]()
		{
			if (!IsReady()) return;
			MakeMemberGeneric();
			const FGuid DaggerID = AddDagger();
			UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
			const UCrystalInventoryComponent *Pouch = Inventory->GetOwner()->FindComponentByClass<UCrystalInventoryComponent>();
			const FCrystalId Gem(ECrystalType::Garnet, EItemTier::F_Tier);
			Inventory->AddCrystal(Gem);
			if (!TestTrue(TEXT("the Garnet in the dagger"), Pouch && Inventory->AttachCrystalToWeapon(DaggerID, Gem))) return;

			ULoadoutV2ScreenWidget *Screen = OpenMainHandGrid();
			if (!TestTrue(TEXT("the grid"), Screen && Screen->IsGridOpen())) return;
			Screen->ClickTile(TileOf(Screen, DaggerID, false));
			TestTrue(TEXT("Swap, then Strip sockets"),
					 Screen->GetPieceOptions() == TArray<ELoadoutV2PieceOption>({ELoadoutV2PieceOption::Swap, ELoadoutV2PieceOption::StripSockets}));
			Screen->PressConfirm();
			Screen->MoveInDirection(1, 0);
			Screen->PressA();
			TestTrue(TEXT("A asks first"), Screen->IsPieceOptionAsked() && !Inventory->FindOwnedWeapon(DaggerID)->AttachedItem.IsEmpty());
			Screen->PressA();
			TestTrue(TEXT("B-660: A on No answers No: still socketed"), !Screen->IsPieceOptionAsked() && !Inventory->FindOwnedWeapon(DaggerID)->AttachedItem.IsEmpty());
			Screen->PressConfirm();
			Screen->MoveInDirection(1, 0);
			Screen->PressA();
			AnswerYes(Screen);
			TestTrue(TEXT("A again empties it"), Inventory->FindOwnedWeapon(DaggerID)->AttachedItem.IsEmpty());
			TestEqual(TEXT("the Garnet is destroyed"), Pouch->GetCount(Gem), 0);
			Screen->ClickTile(TileOf(Screen, DaggerID, false));
			TestTrue(TEXT("empty: no Strip sockets"), Screen->GetPieceOptions() == TArray<ELoadoutV2PieceOption>({ELoadoutV2PieceOption::Swap}));

			Inventory->AddCrystal(Gem);
			if (!TestTrue(TEXT("the Garnet back in"), Inventory->AttachCrystalToWeapon(DaggerID, Gem))) return;
			FWeaponInventoryEntry *Prebuilt = Inventory->FindOwnedWeapon(DaggerID);
			Prebuilt->bPrebuilt = true;
			Prebuilt->bCrystalRemovable = false;
			Prebuilt->StoneSocket.Kind = EAttachedItemKind::AugmentStone;
			Prebuilt->StoneSocket.Crystal = FCrystalAttachment(FCrystalId(ECrystalType::DamageStone, EItemTier::F_Tier), 0);
			FLoadoutScreenMember Member;
			Member.Key = KeyOf(SCREEN_MEMBER);
			FText Note;
			TestTrue(TEXT("stripped"), WoRLoadoutScreen::StripSockets(World(), Member, DaggerID, Note).IsEmpty());
			TestTrue(TEXT("the stone came off"), Inventory->FindOwnedWeapon(DaggerID)->StoneSocket.IsEmpty());
			TestTrue(TEXT("the fixed crystal stays"), Inventory->FindOwnedWeapon(DaggerID)->AttachedItem.Crystal.Id == Gem);
			TestFalse(TEXT("the note says why"), Note.IsEmpty());
			TestFalse(TEXT("a worn piece is refused"), WoRLoadoutScreen::StripSockets(World(), Member, IDOf(Sword), Note).IsEmpty());
		});

		It("on the Inventory page: the set is one tile; Break down beside Sell asks, B cancels, again splits it; Strip sockets on a socketed piece", [this, MakeSet]()
		{
			if (!IsReady()) return;
			FGuid Main, Off;
			MakeSet(Main, Off);
			UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
			UWeaponData *Spare = NewObject<UWeaponData>(GetTransientPackage());
			Spare->Name = TEXT("Screen spare");
			Inventory->AddWeapon(Spare);
			const FGuid SpareID = IDOf(Spare);
			const FCrystalId Gem(ECrystalType::Garnet, EItemTier::F_Tier);
			Inventory->AddCrystal(Gem);
			if (!TestTrue(TEXT("the Garnet in the spare"), Inventory->AttachCrystalToWeapon(SpareID, Gem))) return;

			const FInventoryScreenPage Gear = PageOf(EInventoryScreenTab::Gear);
			const int32 SetTile = FindGear(Gear, Main);
			if (!TestTrue(TEXT("the set is one tile"), SetTile != INDEX_NONE && Gear.Tiles[SetTile].SetOffHandID == Off)) return;
			TestEqual(TEXT("its off hand has no tile alone"), FindGear(Gear, Off), INDEX_NONE);

			ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
			if (!TestNotNull(TEXT("screen"), Screen)) return;
			Screen->ActivateWidget();
			const auto LightTile = [Screen](const FGuid &ID)
			{
				const int32 Tile = FindGear(Screen->GetInventorySide(), ID);
				while (Tile != INDEX_NONE && Screen->GetInventoryTile() < Tile) Screen->MoveInventoryTile(1, 0);
				while (Tile != INDEX_NONE && Screen->GetInventoryTile() > Tile) Screen->MoveInventoryTile(-1, 0);
				return Tile != INDEX_NONE;
			};
			const auto PieceButton = [Screen]()
			{
				const TArray<ULoadoutV2ScreenWidget::FInventoryAction> &Actions = Screen->GetInventoryActions();
				return Actions.IsValidIndex(ULoadoutV2ScreenWidget::ACTION_PIECE) ? Actions[ULoadoutV2ScreenWidget::ACTION_PIECE].Label.ToString() : FString();
			};
			if (!TestTrue(TEXT("the set lit"), LightTile(Main))) return;
			TestEqual(TEXT("Break down beside Sell"), PieceButton(), FString(TEXT("Break down")));
			Screen->PressInventoryButton(ULoadoutV2ScreenWidget::ACTION_PIECE);
			TestTrue(FString::Printf(TEXT("it asks first (%s)"), *AskOf(Screen)),
					 Screen->IsInventoryPieceAsked() && AskOf(Screen).Contains(TEXT("will be destroyed")) && Pool->GetSetPartner(Main) == Off);
			Screen->PressBack();
			TestTrue(TEXT("B cancels; still a set, the screen stays"), !Screen->IsInventoryPieceAsked() && Pool->GetSetPartner(Main) == Off && Screen->IsActivated());
			Screen->PressInventoryButton(ULoadoutV2ScreenWidget::ACTION_PIECE);
			Screen->PressInventoryButton(ULoadoutV2ScreenWidget::ACTION_PIECE);
			TestTrue(TEXT("B-660: the button again on No answers No; still a set"), !Screen->IsInventoryPieceAsked() && Pool->GetSetPartner(Main) == Off);
			Screen->PressInventoryButton(ULoadoutV2ScreenWidget::ACTION_PIECE);
			AnswerYes(Screen);
			TestTrue(TEXT("again: the set is split"), Pool->GetGearSets().IsEmpty());
			TestTrue(TEXT("both hands are tiles again"), FindGear(Screen->GetInventorySide(), Main) != INDEX_NONE && FindGear(Screen->GetInventorySide(), Off) != INDEX_NONE);
			TestTrue(TEXT("an empty piece: no fourth button"), LightTile(Main) && PieceButton().IsEmpty());

			if (!TestTrue(TEXT("the spare lit"), LightTile(SpareID))) return;
			TestEqual(TEXT("Strip sockets beside Sell"), PieceButton(), FString(TEXT("Strip sockets")));
			Screen->PressInventoryButton(ULoadoutV2ScreenWidget::ACTION_PIECE);
			TestFalse(TEXT("asked, not done"), Inventory->FindOwnedWeapon(SpareID)->AttachedItem.IsEmpty());
			AnswerYes(Screen);
			TestTrue(TEXT("again: its sockets are empty"), Inventory->FindOwnedWeapon(SpareID)->AttachedItem.IsEmpty());
		});

		It("Equip on… a set from the Inventory page lights its tile on the main hand grid", [this, MakeSet]()
		{
			if (!IsReady()) return;
			FGuid Main, Off;
			MakeSet(Main, Off);
			ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
			if (!TestNotNull(TEXT("screen"), Screen)) return;
			Screen->ActivateWidget();
			const int32 Tile = FindGear(Screen->GetInventorySide(), Main);
			if (!TestTrue(TEXT("the set's tile"), Tile != INDEX_NONE)) return;
			while (Screen->GetInventoryTile() < Tile) Screen->MoveInventoryTile(1, 0);
			Screen->PressEquipOn();
			if (!TestEqual(TEXT("the Equipment page"), Screen->GetPageIndex(), ULoadoutV2ScreenWidget::EQUIPMENT_PAGE)) return;
			Screen->MoveSelection(Screen->FindListLine(ELoadoutV2ListRowKind::AddFrame) - Screen->GetSelected());
			Screen->PressA();
			const TArray<FLoadoutV2WindowItem> &Items = Screen->GetItems();
			TestTrue(TEXT("the set's tile is lit"), Screen->IsGridOpen() && Items.IsValidIndex(Screen->GetSelected()) && Items[Screen->GetSelected()].IsSet() &&
														Items[Screen->GetSelected()].Weapon.PersistentID == Main);
		});
	});

	It("B-641 (Q-641): the Equipment list has a Gear and an Items section; A or a click on a header closes and opens it", [this]()
	{
		if (!IsReady()) return;
		const FName Member = KeyOf(SCREEN_MEMBER);
		Pool->CarryOrStore(Member, SCREEN_GEM, SCREEN_GEM_COUNT);
		if (!Pool->IsFightItem(Member, SCREEN_GEM))
		{
			Pool->SetFightItem(Member, SCREEN_GEM, true);
		}
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		const TArray<FLoadoutV2ListRow> &Rows = Screen->GetListRows();
		if (!TestTrue(TEXT("Gear's header first"), !Rows.IsEmpty() && Rows[0].Kind == ELoadoutV2ListRowKind::GearHeader)) return;
		TestEqual(TEXT("it opens on the first piece, not the header"), Screen->GetSelected(), Screen->FindListLine(ELoadoutV2ListRowKind::Entry, 0));
		const int32 ItemsHeader = Screen->FindListLine(ELoadoutV2ListRowKind::ItemsHeader);
		if (!TestTrue(TEXT("Items' header after Gear's lines"), ItemsHeader > Screen->FindListLine(ELoadoutV2ListRowKind::Entry, 0))) return;
		TestEqual(TEXT("Gear's count and budget"), Screen->GetLineName(0).ToString(),
				  FString::Printf(TEXT("Gear  %d/%d"), Screen->GetPage().CellsUsed, Screen->GetPage().CellsBudget));
		TestEqual(TEXT("Items' count and budget"), Screen->GetLineName(ItemsHeader).ToString(),
				  FString::Printf(TEXT("Items  %d/%d slots"), Pool->GetUsedItemSlots(Member), Pool->GetItemSlotCount(Member)));
		TestTrue(TEXT("the picked gem is a line under Items"), Screen->FindListLine(ELoadoutV2ListRowKind::Item, 0) > ItemsHeader);

		Screen->MoveSelection(-Screen->GetSelected());
		if (!TestEqual(TEXT("the Gear header lit"), Screen->GetSelected(), 0)) return;
		Screen->PressA();
		TestFalse(TEXT("A closes Gear"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::GearHeader));
		TestEqual(TEXT("... its lines are gone, Apparel's header is next (B-647)"), Screen->FindListLine(ELoadoutV2ListRowKind::ApparelHeader), 1);
		TestEqual(TEXT("... the header stays lit"), Screen->GetSelected(), 0);
		Screen->PressA();
		TestTrue(TEXT("A opens it again"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::GearHeader) && Screen->FindListLine(ELoadoutV2ListRowKind::Entry, 0) > 0);
		Screen->ClickLine(Screen->FindListLine(ELoadoutV2ListRowKind::ItemsHeader));
		TestFalse(TEXT("one click closes Items"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::ItemsHeader));
		TestEqual(TEXT("... and its fight items"), Screen->FindListLine(ELoadoutV2ListRowKind::Item), INDEX_NONE);

		const int32 FirstPiece = Screen->FindListLine(ELoadoutV2ListRowKind::Entry, 0);
		Screen->MoveSelection(FirstPiece - Screen->GetSelected());
		if (!TestTrue(TEXT("the first piece has skill slots"), Screen->JumpToEntrySkills())) return;
		TestEqual(TEXT("... its own Skills entry (the first piece's)"), Screen->GetSkillEntry(), WoRLoadoutV2Skills::FindEntryFor(Screen->GetSkillsPage(), 0));
		TestEqual(TEXT("... Back returns to its line"), Screen->GetSkillsReturnLine(), FirstPiece);
	});

	It("B-647 (Q-647): Apparel is a section between Gear and Items; + Add apparel puts a piece on; each header ends with its arrow and opens and closes", [this]()
	{
		if (!IsReady()) return;
		UApparelData *Coat = NewObject<UApparelData>(GetTransientPackage());
		Pool->AddApparelToPool(FApparelEntry::CreateFromApparel(Coat), KeyOf(SCREEN_MEMBER));
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		const int32 ApparelHeader = Screen->FindListLine(ELoadoutV2ListRowKind::ApparelHeader);
		const int32 ItemsHeader = Screen->FindListLine(ELoadoutV2ListRowKind::ItemsHeader);
		if (!TestTrue(TEXT("Apparel's header after Gear's lines, before Items'"),
					  ApparelHeader > Screen->FindListLine(ELoadoutV2ListRowKind::Entry, 0) && ItemsHeader > ApparelHeader)) return;
		const int32 WornBefore = Screen->GetPage().ApparelWorn;
		const int32 Places = Screen->GetApparelRows().Num();
		if (!TestTrue(TEXT("a free apparel place"), WornBefore < Places)) return;
		TestEqual(TEXT("its header: worn of places"), Screen->GetLineName(ApparelHeader).ToString(), FString::Printf(TEXT("Apparel  %d/%d"), WornBefore, Places));
		TestEqual(TEXT("open: the down arrow ends the row"), Screen->GetLineDetail(ApparelHeader).ToString(), FString(TEXT("▾")));
		TestEqual(TEXT("Gear's too"), Screen->GetLineDetail(0).ToString(), FString(TEXT("▾")));

		const int32 Add = Screen->FindListLine(ELoadoutV2ListRowKind::AddApparel);
		if (!TestTrue(TEXT("+ Add apparel in the section"), Add > ApparelHeader && Add < ItemsHeader)) return;
		TestEqual(TEXT("its name"), Screen->GetLineName(Add).ToString(), FString(TEXT("+ Add apparel")));
		Screen->MoveSelection(Add - Screen->GetSelected());
		Screen->PressA();
		if (!TestTrue(TEXT("A: the apparel pick, the coat in it"), Screen->GetMode() == ELoadoutV2Mode::ApparelItems && !Screen->GetItems().IsEmpty())) return;
		Screen->PressA();
		TestTrue(TEXT("put on: back to the list"), Screen->GetMode() == ELoadoutV2Mode::List);
		TestEqual(TEXT("one more worn"), Screen->GetPage().ApparelWorn, WornBefore + 1);
		TestTrue(TEXT("its line in the section"), Screen->FindListLine(ELoadoutV2ListRowKind::Apparel, WornBefore) > ApparelHeader);

		Screen->ClickLine(Screen->FindListLine(ELoadoutV2ListRowKind::ApparelHeader));
		TestFalse(TEXT("a click on the header closes Apparel"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::ApparelHeader));
		TestEqual(TEXT("... its lines are gone"), Screen->FindListLine(ELoadoutV2ListRowKind::Apparel), INDEX_NONE);
		TestEqual(TEXT("closed: the right arrow"), Screen->GetLineDetail(Screen->FindListLine(ELoadoutV2ListRowKind::ApparelHeader)).ToString(), FString(TEXT("▸")));
		Screen->PressA();
		TestTrue(TEXT("A opens it again"), Screen->IsSectionOpen(ELoadoutV2ListRowKind::ApparelHeader) &&
											   Screen->FindListLine(ELoadoutV2ListRowKind::Apparel, WornBefore) != INDEX_NONE);
	});

	It("B-641 (Q-641): Details says what a lit piece changes, as the stats read once it is in; the innate row its resistances", [this]()
	{
		if (!IsReady()) return;
		constexpr int32 DAGGER_SPELL_DAMAGE = 10;
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		const FGuid DaggerID = AddDagger();
		FWeaponInventoryEntry *Owned = Inventory->Weapons.FindByPredicate([&DaggerID](const FWeaponInventoryEntry &Entry) { return Entry.PersistentID == DaggerID; });
		if (!TestNotNull(TEXT("the dagger owned"), Owned)) return;
		Owned->StatBonus.BonusSpellDamage = DAGGER_SPELL_DAMAGE;
		Members[SCREEN_MEMBER]->InnateElement = ESpellElement::Fire;
		AActor *Actor = Inventory->GetOwner();
		const UCharacterDataComponent *Character = Actor->FindComponentByClass<UCharacterDataComponent>();
		if (!TestNotNull(TEXT("character"), Character)) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();

		const int32 Innate = Screen->FindListLine(ELoadoutV2ListRowKind::Innate);
		if (!TestEqual(TEXT("the innate row is Gear's first"), Innate, 1)) return;
		Screen->MoveSelection(Innate - Screen->GetSelected());
		const TArray<FCharacterSheetChange> InnateChanges = Screen->GetLitStatChanges();
		TestFalse(TEXT("the innate row lists what it gives"), InnateChanges.IsEmpty());
		TestEqual(TEXT("... its row's resistances"), InnateChanges.Num(), WoRCharacterSheet::BuildInnateChanges(*Members[SCREEN_MEMBER]).Num());

		Screen->MoveSelection(Screen->FindListLine(ELoadoutV2ListRowKind::Entry, 0) - Screen->GetSelected());
		Screen->PressA();
		const int32 DaggerItem = Screen->GetItems().IndexOfByPredicate([&DaggerID](const FLoadoutV2WindowItem &Item) { return Item.Weapon.PersistentID == DaggerID; });
		if (!TestTrue(TEXT("the dagger is a tile"), Screen->IsGridOpen() && DaggerItem != INDEX_NONE)) return;
		Screen->MoveInGrid(DaggerItem - Screen->GetSelected(), 0);
		if (!TestEqual(TEXT("the dagger lit"), Screen->GetSelected(), DaggerItem)) return;
		int32 ScopeLines = 0;
		const TArray<FCharacterSheetPillar> Before = WoRCharacterSheet::BuildPillars(*Character);
		const TArray<FCharacterSheetResistance> LinesBefore = WoRCharacterSheet::BuildResistances(Actor, ScopeLines);
		const TArray<FCharacterSheetChange> Predicted = Screen->GetLitStatChanges();
		TestFalse(TEXT("the dagger's spell damage shows"), Predicted.IsEmpty());
		TestEqual(TEXT("the lit piece isn't put in to read it"), Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.PersistentID, IDOf(Sword));
		Screen->PressA();
		if (!TestEqual(TEXT("A: the dagger is in"), Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex].PrimaryWeapon.WeaponEntry.PersistentID, DaggerID)) return;
		const TArray<FCharacterSheetChange> Real = WoRCharacterSheet::CompareSheets(Before, WoRCharacterSheet::BuildPillars(*Character), LinesBefore,
																					 WoRCharacterSheet::BuildResistances(Actor, ScopeLines));
		if (!TestEqual(TEXT("as many lines as really moved"), Predicted.Num(), Real.Num())) return;
		for (int32 Index = 0; Index < Real.Num(); ++Index)
		{
			TestEqual(TEXT("each line as it reads once in"), Predicted[Index].Text.ToString(), Real[Index].Text.ToString());
			TestEqual(TEXT("... green or red as it is"), Predicted[Index].bBetter, Real[Index].bBetter);
		}
	});

	It("lists the member's gear on the Gear tab and marks the worn piece", [this]()
	{
		if (!IsReady()) return;
		const FGuid DaggerID = AddDagger();
		const FInventoryScreenPage Gear = PageOf(EInventoryScreenTab::Gear);
		const int32 SwordTile = FindGear(Gear, IDOf(Sword));
		const int32 DaggerTile = FindGear(Gear, DaggerID);
		if (!TestTrue(TEXT("both weapons are tiles"), SwordTile != INDEX_NONE && DaggerTile != INDEX_NONE)) return;
		TestTrue(TEXT("the loadout's sword is marked worn"), Gear.Tiles[SwordTile].bWorn);
		TestFalse(TEXT("the spare dagger is not"), Gear.Tiles[DaggerTile].bWorn);
		TestEqual(TEXT("named"), Gear.Tiles[DaggerTile].Name.ToString(), FString(TEXT("Screen dagger")));
		TestFalse(TEXT("a kind line"), Gear.Tiles[DaggerTile].KindLine.IsEmpty());
		TestTrue(TEXT("a weapon tile asks for its weapon-type icon, and no tier badge (B-487)"),
				 Gear.Tiles[DaggerTile].Icon.Kind == EWoRIconKind::WeaponType && !Gear.Tiles[DaggerTile].Icon.Name.IsEmpty() && !Gear.Tiles[DaggerTile].bTierBadge);
		TestTrue(TEXT("the pouch tab holds no gear"), PageOf(EInventoryScreenTab::Pouch).Tiles.IsEmpty());

		Inventories[SCREEN_MEMBER]->AddRing(NewObject<URingData>(GetTransientPackage()));
		const FInventoryScreenPage WithAdapter = PageOf(EInventoryScreenTab::Gear);
		const FInventoryScreenTile *Adapter = WithAdapter.Tiles.FindByPredicate([](const FInventoryScreenTile &Tile) { return Tile.Kind == EInventoryScreenKind::Adapter; });
		TestTrue(TEXT("an adapter tile uses the adapter icon"), Adapter && Adapter->Icon.Kind == EWoRIconKind::Adapter && Adapter->Icon.Element == Adapter->Element);
		TestFalse(TEXT("an empty tab says so"), PageOf(EInventoryScreenTab::Pouch).EmptyNote.IsEmpty());
	});

	It("lists Give only on a tile, and has no Chest tab (B-575c, D-250: the chest is off)", [this]()
	{
		if (!IsReady()) return;
		TestFalse(TEXT("no Chest tab"), WoRInventoryScreen::GetTabs().Contains(EInventoryScreenTab::Chest));
		TestEqual(TEXT("Gear and Pouch"), WoRInventoryScreen::GetTabs().Num(), 2);
		const FGuid DaggerID = AddDagger();
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		const FInventoryScreenPage Gear = PageOf(EInventoryScreenTab::Gear);
		const int32 DaggerTile = FindGear(Gear, DaggerID);
		if (!TestTrue(TEXT("the dagger is a tile"), DaggerTile != INDEX_NONE)) return;
		const FInventoryScreenPage Pouch = PageOf(EInventoryScreenTab::Pouch);
		if (!TestEqual(TEXT("one stack carried"), Pouch.Tiles.Num(), 1)) return;
		const TArray<FInventoryScreenVerb> Own = VerbsOf(EInventoryScreenTab::Gear, Gear.Tiles[DaggerTile]);
		const TArray<FInventoryScreenVerb> Stack = VerbsOf(EInventoryScreenTab::Pouch, Pouch.Tiles[0]);
		for (const TArray<FInventoryScreenVerb> *Verbs : {&Own, &Stack})
		{
			TestEqual(TEXT("one verb on the tile"), Verbs->Num(), 1);
			TestNull(TEXT("no Store"), FindVerb(*Verbs, EInventoryVerb::Store));
			TestNull(TEXT("no Take"), FindVerb(*Verbs, EInventoryVerb::Take));
		}
		const FInventoryScreenVerb *Give = FindVerb(Own, EInventoryVerb::Give);
		TestTrue(TEXT("a spare piece can be given"), Give && Give->Refusal.IsEmpty());
		TestTrue(TEXT("the hub placeholder offers Give only too"),
				 WoRInventoryVerbs::GetShownVerbs().Num() == 1 && WoRInventoryVerbs::GetShownVerbs()[0] == EInventoryVerb::Give);
	});

	It("greys Give with the code's reason for a worn primary; the hidden Store rule still refuses it (B-575c)", [this]()
	{
		if (!IsReady()) return;
		const FInventoryScreenPage Gear = PageOf(EInventoryScreenTab::Gear);
		const int32 SwordTile = FindGear(Gear, IDOf(Sword));
		if (!TestTrue(TEXT("the sword is a tile"), SwordTile != INDEX_NONE)) return;
		const TArray<FInventoryScreenVerb> Verbs = VerbsOf(EInventoryScreenTab::Gear, Gear.Tiles[SwordTile]);
		const FInventoryScreenVerb *Give = FindVerb(Verbs, EInventoryVerb::Give);
		if (!TestNotNull(TEXT("Give listed, not hidden"), Give)) return;
		TestFalse(TEXT("Give says why not"), Give->Refusal.IsEmpty());

		// OBSOLETE rule stays until Crown's PIE pass.
		const FName Member = KeyOf(SCREEN_MEMBER);
		const FText AtHome = WoRInventoryVerbs::GetRefusal(World(), EInventoryVerb::Store, Member, NAME_None, Gear.Tiles[SwordTile].Row);
		TestFalse(TEXT("Store says why not"), AtHome.IsEmpty());
		Pool->BeginRunLayer();
		const FInventoryScreenPage InRun = PageOf(EInventoryScreenTab::Gear);
		const int32 RunTile = FindGear(InRun, IDOf(Sword));
		if (!TestTrue(TEXT("the worn sword came on the run"), RunTile != INDEX_NONE)) return;
		const FText InRunRefusal = WoRInventoryVerbs::GetRefusal(World(), EInventoryVerb::Store, Member, NAME_None, InRun.Tiles[RunTile].Row);
		TestFalse(TEXT("refused in a run"), InRunRefusal.IsEmpty());
		TestFalse(TEXT("for the chest's own reason"), InRunRefusal.EqualTo(AtHome));

		// Q-441
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		const FInventoryScreenPage Pouch = PageOf(EInventoryScreenTab::Pouch);
		if (!TestEqual(TEXT("one stack carried"), Pouch.Tiles.Num(), 1)) return;
		TestFalse(TEXT("a stack's Store is refused in a run"),
				  WoRInventoryVerbs::GetRefusal(World(), EInventoryVerb::Store, Member, NAME_None, Pouch.Tiles[0].Row).IsEmpty());
		TestFalse(TEXT("and Run refuses it"),
				  WoRInventoryVerbs::Run(World(), EInventoryVerb::Store, KeyOf(SCREEN_MEMBER), NAME_None, Pouch.Tiles[0].Row, 1).IsEmpty());
		TestEqual(TEXT("nothing left the pouch"), Pool->GetCarriedCount(KeyOf(SCREEN_MEMBER), SCREEN_GEM), SCREEN_GEM_COUNT);
	});

	It("draws the pouch's slots and counts its stacks", [this]()
	{
		if (!IsReady()) return;
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		const FInventoryScreenPage Pouch = PageOf(EInventoryScreenTab::Pouch);
		if (!TestEqual(TEXT("one stack, one tile"), Pouch.Tiles.Num(), 1)) return;
		TestEqual(TEXT("its count"), Pouch.Tiles[0].Row.Count, SCREEN_GEM_COUNT);
		TestEqual(TEXT("the slots it starts with"), Pouch.Slots, InventoryConstants::ITEM_SLOTS_START);
		TestEqual(TEXT("the rest are the Jeweler's"), Pouch.LockedSlots, InventoryConstants::ITEM_SLOTS_MAX - InventoryConstants::ITEM_SLOTS_START);
		TestEqual(TEXT("the heading counts the fight items picked of the slots (D-250; B-598c piece 4's wording)"), Pouch.Heading.ToString(),
				  FString::Printf(TEXT("Fight items 1 / %d"), InventoryConstants::ITEM_SLOTS_START));
		TestTrue(TEXT("the picked stack's card says it is a fight item"),
				 Pouch.Tiles[0].Details.ContainsByPredicate([](const FLoadoutScreenDetail &Detail) { return Detail.Label.ToString() == TEXT("Fight item"); }));
		const FName Giver = KeyOf(SCREEN_MEMBER);
		const FName Receiver = KeyOf(SCREEN_RECEIVER);
		TestEqual(TEXT("one at a time"), WoRInventoryScreen::GetMoveCount(World(), EInventoryVerb::Store, Giver, NAME_None, Pouch.Tiles[0], /*bWholeStack=*/false), 1);
		TestEqual(TEXT("or the whole stack"), WoRInventoryScreen::GetMoveCount(World(), EInventoryVerb::Store, Giver, NAME_None, Pouch.Tiles[0], /*bWholeStack=*/true),
				  SCREEN_GEM_COUNT);

		// D-250
		Pool->CarryOrStore(Receiver, SCREEN_GEM, InventoryConstants::ITEM_STACK_MAX - 1);
		TestEqual(TEXT("the whole stack is given"), WoRInventoryScreen::GetMoveCount(World(), EInventoryVerb::Give, Giver, Receiver, Pouch.Tiles[0], /*bWholeStack=*/true),
				  SCREEN_GEM_COUNT);
	});

	It("B-598c piece 4: on the Pouch, A picks a stack as a fight item and unpicks it; its F badge, the counter and the facts follow", [this]()
	{
		if (!IsReady()) return;
		const FName Member = KeyOf(SCREEN_MEMBER);
		Pool->CarryOrStore(Member, SCREEN_GEM, SCREEN_GEM_COUNT);
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->MoveInventoryTile(0, -1);
		Screen->MoveInventoryTile(0, -1);
		Screen->MoveInventoryTile(1, 0);
		Screen->MoveInventoryTile(0, 1);
		if (!TestTrue(TEXT("on the Pouch's tiles"), Screen->IsOnPouch() && !Screen->IsOnInventoryKinds() && Screen->GetInventorySide().Tiles.Num() == 1)) return;
		const auto FactOf = [Screen](const TCHAR *Label) -> FString
		{
			const FLoadoutScreenDetail *Fact = Screen->GetInventoryFacts().FindByPredicate([Label](const FLoadoutScreenDetail &Each) { return Each.Label.ToString() == Label; });
			return Fact ? Fact->Value.ToString() : FString();
		};
		const bool bStartsPicked = Pool->IsFightItem(Member, SCREEN_GEM);
		TestEqual(TEXT("the tile's F badge is the pick"), Screen->GetInventorySide().Tiles[0].bFightItem, bStartsPicked);
		TestEqual(TEXT("Slots: used of the pouch's"), FactOf(TEXT("Slots")),
				  FString::Printf(TEXT("%d of %d used"), Pool->GetUsedItemSlots(Member), Pool->GetItemSlotCount(Member)));
		Screen->PressFightPick();
		TestNotEqual(TEXT("A turns the pick"), Pool->IsFightItem(Member, SCREEN_GEM), bStartsPicked);
		Screen->PressFightPick();
		TestEqual(TEXT("A again turns it back"), Pool->IsFightItem(Member, SCREEN_GEM), bStartsPicked);
		if (!bStartsPicked)
		{
			Screen->PressFightPick();
		}
		TestTrue(TEXT("picked: the F badge, Picked (1 of 1), brings its stack"), Screen->GetInventorySide().Tiles[0].bFightItem && FactOf(TEXT("Fight item")) == TEXT("Picked (1 of 1)") &&
																					 FactOf(TEXT("Brings into a fight")) == FString::FromInt(FMath::Min(SCREEN_GEM_COUNT, InventoryConstants::ITEM_STACK_MAX)));
		TestEqual(TEXT("the counter over the grid"), Screen->GetInventorySide().Heading.ToString(), FString::Printf(TEXT("Fight items 1 / %d"), Pool->GetItemSlotCount(Member)));
		Screen->PressFightPick();
		TestTrue(TEXT("unpicked: left in the bag, no badge"), !Pool->IsFightItem(Member, SCREEN_GEM) && Pool->GetCarriedCount(Member, SCREEN_GEM) == SCREEN_GEM_COUNT &&
															   !Screen->GetInventorySide().Tiles[0].bFightItem && FactOf(TEXT("Fight item")) == TEXT("Not picked"));
	});

	It("never greys Take for room: a pouch with every slot picked still takes the stack (D-250)", [this]()
	{
		if (!IsReady()) return;
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		const FInventoryScreenPage Pouch = PageOf(EInventoryScreenTab::Pouch);
		if (!TestEqual(TEXT("one stack carried"), Pouch.Tiles.Num(), 1)) return;
		TestTrue(TEXT("stored"), WoRInventoryVerbs::Run(World(), EInventoryVerb::Store, KeyOf(SCREEN_MEMBER), NAME_None, Pouch.Tiles[0].Row, SCREEN_GEM_COUNT).IsEmpty());
		FInventoryScreenPage Chest = PageOf(EInventoryScreenTab::Chest);
		int32 Stored = Chest.Tiles.IndexOfByPredicate([](const FInventoryScreenTile &Tile) { return !Tile.Row.IsGear() && Tile.Row.Item == SCREEN_GEM; });
		if (!TestTrue(TEXT("the stack is on the (hidden) Chest page"), Stored != INDEX_NONE)) return;
		// OBSOLETE rule is checked at the verb level until Crown's PIE pass.
		TestFalse(TEXT("the hub placeholder hides the chest's rows"),
				  WoRInventoryVerbs::GatherShownRows(World(), KeyOf(SCREEN_MEMBER)).ContainsByPredicate([](const WoRInventoryVerbs::FInventoryRow &Row) { return Row.bInChest; }));
		TestTrue(TEXT("Take can run with room"), WoRInventoryVerbs::GetRefusal(World(), EInventoryVerb::Take, KeyOf(SCREEN_MEMBER), NAME_None, Chest.Tiles[Stored].Row).IsEmpty());

		for (const ECrystalType Kind : SCREEN_FILLER_KINDS)
		{
			for (const EItemTier Tier : SCREEN_TIERS)
			{
				Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), FCrystalId(Kind, Tier), 1);
			}
		}
		Chest = PageOf(EInventoryScreenTab::Chest);
		Stored = Chest.Tiles.IndexOfByPredicate([](const FInventoryScreenTile &Tile) { return !Tile.Row.IsGear() && Tile.Row.Item == SCREEN_GEM; });
		if (!TestTrue(TEXT("still on the Chest page"), Stored != INDEX_NONE)) return;
		TestTrue(TEXT("every slot picked, and Take still runs: carrying has no limit"),
				 WoRInventoryVerbs::GetRefusal(World(), EInventoryVerb::Take, KeyOf(SCREEN_MEMBER), NAME_None, Chest.Tiles[Stored].Row).IsEmpty());
	});

	It("says who has a free fight-item slot in Give to, and never refuses a pouch for room (D-250)", [this]()
	{
		if (!IsReady()) return;
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		const FInventoryScreenPage Pouch = PageOf(EInventoryScreenTab::Pouch);
		if (!TestEqual(TEXT("one stack"), Pouch.Tiles.Num(), 1)) return;
		TArray<FInventoryScreenReceiver> Receivers = WoRInventoryScreen::BuildReceivers(World(), KeyOf(SCREEN_MEMBER), Pouch.Tiles[0]);
		if (!TestEqual(TEXT("the other member only"), Receivers.Num(), SCREEN_PARTY_SIZE - 1)) return;
		TestEqual(TEXT("it is the receiver"), Receivers[0].Key, KeyOf(SCREEN_RECEIVER));
		TestTrue(TEXT("an empty pouch can receive"), Receivers[0].Refusal.IsEmpty());
		TestFalse(TEXT("and says its room"), Receivers[0].Note.IsEmpty());

		for (const ECrystalType Kind : SCREEN_FILLER_KINDS)
		{
			for (const EItemTier Tier : SCREEN_TIERS)
			{
				Pool->CarryOrStore(KeyOf(SCREEN_RECEIVER), FCrystalId(Kind, Tier), 1);
			}
		}
		TestEqual(TEXT("the receiver's fight-item slots are all taken"), Pool->GetUsedItemSlots(KeyOf(SCREEN_RECEIVER)), Pool->GetItemSlotCount(KeyOf(SCREEN_RECEIVER)));
		Receivers = WoRInventoryScreen::BuildReceivers(World(), KeyOf(SCREEN_MEMBER), Pouch.Tiles[0]);
		if (!TestEqual(TEXT("still listed"), Receivers.Num(), SCREEN_PARTY_SIZE - 1)) return;
		TestTrue(TEXT("it can still receive: carrying has no limit"), Receivers[0].Refusal.IsEmpty());
		TestTrue(TEXT("with no free slot to speak of"), Receivers[0].Note.IsEmpty());
		const TArray<FInventoryScreenVerb> PouchVerbs = VerbsOf(EInventoryScreenTab::Pouch, Pouch.Tiles[0]);
		const FInventoryScreenVerb *Give = FindVerb(PouchVerbs, EInventoryVerb::Give);
		TestTrue(TEXT("so Give is not greyed"), Give && Give->Refusal.IsEmpty());
	});

	It("lists the member's evolutions and apparel on the Gear tab, their verbs refused (B-461, Q-323)", [this]()
	{
		if (!IsReady()) return;
		UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
		Evolution->ItemName = TEXT("Screen evolution");
		TestTrue(TEXT("the evolution is added"), Inventories[SCREEN_MEMBER]->AddEvolutionInstance(Evolution));
		UApparelData *Coat = NewObject<UApparelData>(GetTransientPackage());
		Pool->AddApparelToPool(FApparelEntry::CreateFromApparel(Coat), KeyOf(SCREEN_MEMBER));

		const FInventoryScreenPage Gear = PageOf(EInventoryScreenTab::Gear);
		const FInventoryScreenTile *EvolutionTile = FindKind(Gear, EInventoryScreenKind::Evolution);
		const FInventoryScreenTile *ApparelTile = FindKind(Gear, EInventoryScreenKind::Apparel);
		if (!TestNotNull(TEXT("an evolution tile"), EvolutionTile) || !TestNotNull(TEXT("an apparel tile"), ApparelTile)) return;
		TestEqual(TEXT("the evolution is named"), EvolutionTile->Name.ToString(), FString(TEXT("Screen evolution")));
		TestFalse(TEXT("neither is a stack"), EvolutionTile->IsStack() || ApparelTile->IsStack());
		for (const FInventoryScreenTile *Tile : {EvolutionTile, ApparelTile})
		{
			const TArray<FInventoryScreenVerb> Verbs = VerbsOf(EInventoryScreenTab::Gear, *Tile);
			TestTrue(TEXT("its verbs are listed"), Verbs.Num() > 0);
			TestFalse(TEXT("and every one says why it can't run"),
					  Verbs.ContainsByPredicate([](const FInventoryScreenVerb &Verb) { return Verb.Refusal.IsEmpty(); }));
		}
		const FInventoryScreenPage Others = WoRInventoryScreen::BuildPage(World(), KeyOf(SCREEN_RECEIVER), EInventoryScreenTab::Gear);
		TestNull(TEXT("the other member doesn't list the evolution"), FindKind(Others, EInventoryScreenKind::Evolution));
		TestNull(TEXT("nor the apparel"), FindKind(Others, EInventoryScreenKind::Apparel));
		TestNull(TEXT("the chest holds no evolution"), FindKind(PageOf(EInventoryScreenTab::Chest), EInventoryScreenKind::Evolution));
	});

	It("gives each tab its own filter row and shows only the filter's kind (B-461, Q-461)", [this]()
	{
		if (!IsReady()) return;
		TestFalse(TEXT("the Gear tab has no Crystals filter"), WoRInventoryScreen::GetFilters(EInventoryScreenTab::Gear).Contains(EInventoryScreenFilter::Crystals));
		TestTrue(TEXT("the Chest has one"), WoRInventoryScreen::GetFilters(EInventoryScreenTab::Chest).Contains(EInventoryScreenFilter::Crystals));
		TestFalse(TEXT("and no Evolutions filter"), WoRInventoryScreen::GetFilters(EInventoryScreenTab::Chest).Contains(EInventoryScreenFilter::Evolutions));
		TestTrue(TEXT("the Pouch has no filter row"), WoRInventoryScreen::GetFilters(EInventoryScreenTab::Pouch).IsEmpty());

		AddDagger();
		const FName Member = KeyOf(SCREEN_MEMBER);
		const FInventoryScreenPage Weapons = WoRInventoryScreen::BuildPage(World(), Member, EInventoryScreenTab::Gear, EInventoryScreenFilter::Weapons);
		TestEqual(TEXT("Weapons lists both weapons"), Weapons.Tiles.Num(), 2);
		const FInventoryScreenPage Evolutions = WoRInventoryScreen::BuildPage(World(), Member, EInventoryScreenTab::Gear, EInventoryScreenFilter::Evolutions);
		TestTrue(TEXT("Evolutions lists nothing"), Evolutions.Tiles.IsEmpty());
		TestFalse(TEXT("and says so"), Evolutions.EmptyNote.IsEmpty());
	});

	It("sorts by tier, highest first, and by name (B-461)", [this]()
	{
		if (!IsReady()) return;
		const FName Member = KeyOf(SCREEN_MEMBER);
		Pool->CarryOrStore(Member, FCrystalId(ECrystalType::Sapphire, EItemTier::F_Tier), 1);
		Pool->CarryOrStore(Member, FCrystalId(ECrystalType::Garnet, EItemTier::S_Tier), 1);
		const FInventoryScreenPage AsFound = PageOf(EInventoryScreenTab::Pouch);
		const FInventoryScreenPage ByTier =
			WoRInventoryScreen::BuildPage(World(), Member, EInventoryScreenTab::Pouch, EInventoryScreenFilter::All, EInventoryScreenSort::Tier);
		const FInventoryScreenPage ByName =
			WoRInventoryScreen::BuildPage(World(), Member, EInventoryScreenTab::Pouch, EInventoryScreenFilter::All, EInventoryScreenSort::Name);
		if (!TestEqual(TEXT("two stacks"), AsFound.Tiles.Num(), 2) || !TestEqual(TEXT("by tier too"), ByTier.Tiles.Num(), 2) ||
			!TestEqual(TEXT("and by name"), ByName.Tiles.Num(), 2)) return;
		TestTrue(TEXT("as found: the F Sapphire first"), AsFound.Tiles[0].TierValue == EItemTier::F_Tier);
		TestTrue(TEXT("by tier: the S stack first"), ByTier.Tiles[0].TierValue == EItemTier::S_Tier);
		TestTrue(TEXT("by name: in A to Z order"), ByName.Tiles[0].Name.CompareTo(ByName.Tiles[1].Name) <= 0);
		TestTrue(TEXT("Y comes back round to the first sort"),
				 WoRInventoryScreen::GetNextSort(WoRInventoryScreen::GetNextSort(WoRInventoryScreen::GetNextSort(EInventoryScreenSort::Kind))) ==
					 EInventoryScreenSort::Kind);
	});

	It("reaches the filter row with Up, filters with Right, returns with Back, sorts with Y (the screen, headless)", [this]()
	{
		if (!IsReady()) return;
		AddDagger();
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		UInventoryScreenWidget *Screen = CreateWidget<UInventoryScreenWidget>(World(), UInventoryScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->ActivateWidget();
		Screen->MoveTile(0, -1);
		TestTrue(TEXT("Up off the top row lands on the filters"), Screen->GetFocus() == EInventoryScreenFocus::Filters);
		Screen->MoveFilter(-1);
		TestTrue(TEXT("Left of All stays on All"), Screen->GetFilter() == EInventoryScreenFilter::All);
		Screen->MoveFilter(1);
		TestTrue(TEXT("Right shows Weapons"), Screen->GetFilter() == EInventoryScreenFilter::Weapons);
		TestEqual(TEXT("only the weapons"), Screen->GetPage().Tiles.Num(), 2);
		Screen->PressBack();
		TestTrue(TEXT("Back returns to the tiles"), Screen->GetFocus() == EInventoryScreenFocus::Grid);
		TestTrue(TEXT("with the screen still open"), Screen->IsActivated());
		TestTrue(TEXT("and the filter kept"), Screen->GetFilter() == EInventoryScreenFilter::Weapons);

		Screen->Confirm();
		Screen->CycleSort();
		TestTrue(TEXT("Y does nothing under an open verb menu"),
				 Screen->GetSort() == EInventoryScreenSort::Kind && Screen->GetFocus() == EInventoryScreenFocus::Verbs);
		Screen->PressBack();
		Screen->CycleSort();
		TestTrue(TEXT("on the tiles Y sorts by tier"), Screen->GetSort() == EInventoryScreenSort::Tier);

		Screen->MoveTab(1);  // D-249
		TestTrue(TEXT("a new tab starts unfiltered"), Screen->GetFilter() == EInventoryScreenFilter::All);
		TestTrue(TEXT("and keeps the sort"), Screen->GetSort() == EInventoryScreenSort::Tier);
		Screen->MoveTile(0, -1);
		TestTrue(TEXT("the Pouch has no filter row to reach"), Screen->GetFocus() == EInventoryScreenFocus::Grid);
	});

	It("gives and steps back one level at a time (the screen, headless)", [this]()
	{
		if (!IsReady()) return;
		const FGuid DaggerID = AddDagger();
		Pool->CarryOrStore(KeyOf(SCREEN_MEMBER), SCREEN_GEM, SCREEN_GEM_COUNT);
		UInventoryScreenWidget *Screen = CreateWidget<UInventoryScreenWidget>(World(), UInventoryScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen created"), Screen)) return;
		Screen->ActivateWidget();
		TestTrue(TEXT("opens on the Gear tab"), Screen->GetTab() == EInventoryScreenTab::Gear);
		TestTrue(TEXT("with the keys on the tiles"), Screen->GetFocus() == EInventoryScreenFocus::Grid);

		Screen->SelectTile(FindGear(Screen->GetPage(), DaggerID));
		Screen->Confirm();
		TestTrue(TEXT("A opens the verb menu"), Screen->GetFocus() == EInventoryScreenFocus::Verbs);
		if (!TestTrue(TEXT("on Give"), Screen->GetVerbs().IsValidIndex(Screen->GetChoice()) && Screen->GetVerbs()[Screen->GetChoice()].Verb == EInventoryVerb::Give)) return;
		Screen->Confirm();
		TestTrue(TEXT("Give asks who"), Screen->GetFocus() == EInventoryScreenFocus::Receivers);
		Screen->PressBack();
		TestTrue(TEXT("Back returns to the verbs"), Screen->GetFocus() == EInventoryScreenFocus::Verbs);
		TestTrue(TEXT("and the screen stays open"), Screen->IsActivated());
		Screen->Confirm();
		Screen->Confirm();
		TestEqual(TEXT("the dagger is the receiver's"), Pool->GetGearOwner(DaggerID), KeyOf(SCREEN_RECEIVER));
		TestTrue(TEXT("the keys are back on the tiles"), Screen->GetFocus() == EInventoryScreenFocus::Grid);
		TestFalse(TEXT("and it says what happened"), Screen->GetStatus().IsEmpty());

		Screen->MoveTab(1);
		TestTrue(TEXT("the Pouch is next to Gear (D-249: the Loadout tab is gone)"), Screen->GetTab() == EInventoryScreenTab::Pouch);
		Screen->ToggleWholeStack();
		TestTrue(TEXT("X switches to the whole stack"), Screen->IsWholeStack());
		Screen->Confirm();
		TestTrue(TEXT("A opens the stack's verb menu"), Screen->GetFocus() == EInventoryScreenFocus::Verbs);
		TestTrue(TEXT("Give only, no Store"), Screen->GetVerbs().Num() == 1 && Screen->GetVerbs()[0].Verb == EInventoryVerb::Give);
		Screen->PressBack();
		TestTrue(TEXT("Back returns to the tiles"), Screen->GetFocus() == EInventoryScreenFocus::Grid);

		Screen->PressBack();
		TestFalse(TEXT("Back on the tiles closes it"), Screen->IsActivated());
	});

	It("gives a crystal tile its element's diamond, a tier badge and its effect's icon (B-487)", [this]()
	{
		WoRInventoryVerbs::FInventoryRow Garnet;
		Garnet.Item = FCrystalId(ECrystalType::Garnet, EItemTier::C_Tier);
		Garnet.Count = 1;
		const FInventoryScreenTile Tile = WoRInventoryScreen::BuildStackTile(Garnet);
		TestTrue(TEXT("the element's loose gem (a stack is in no socket, B-584), named for its tooltip"), Tile.Icon.Kind == EWoRIconKind::LooseGem && Tile.Icon.Element == Tile.Element && !Tile.Icon.Name.IsEmpty());
		TestTrue(TEXT("a real element"), Tile.Element != ESpellElement::None);
		TestTrue(TEXT("its tier as a badge"), Tile.bTierBadge && Tile.TierValue == EItemTier::C_Tier);
		TestTrue(TEXT("its effect sentence gets the burn's icon"), !Tile.Note.IsEmpty() && Tile.EffectIcon.Kind == EWoRIconKind::Effect && Tile.EffectIcon.EffectType == ESkillEffectType::DOT);
		WoRIcons::SetActiveForTests(NewObject<UWoRIconTable>(GetTransientPackage()));
		TestNull(TEXT("with no icon set the tile keeps its letter"), WoRIcons::Find(Tile.Icon));
		WoRIcons::SetActiveForTests(nullptr);
	});

	It("B-629b: the skill picker's choices are tiles: the needed weapon's picture, the tier, the lock; Up reaches Fits / all, the tabs filter by weapon type", [this]()
	{
		if (!IsReady()) return;
		UAbilityData *Cleave = NewObject<UAbilityData>(GetTransientPackage());
		Cleave->Name = TEXT("Cleave");
		Cleave->RequiredWeaponType = EWeaponType::Sword;
		Cleave->Tier = EItemTier::E_Tier;
		UAbilityData *Chop = NewObject<UAbilityData>(GetTransientPackage());
		Chop->Name = TEXT("Chop");
		Chop->RequiredWeaponType = EWeaponType::Axe;
		Chop->Tier = EItemTier::S_Tier;
		Inventories[SCREEN_MEMBER]->Abilities.LearnAbility(Cleave);
		Inventories[SCREEN_MEMBER]->Abilities.LearnAbility(Chop);
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->SwitchTab(1);
		Screen->PressA();
		if (!TestTrue(TEXT("the picker is a grid"), Screen->IsSkillGrid() && Screen->IsPickGrid() && !Screen->IsGridOpen())) return;
		TArray<FLoadoutV2GridTile> Tiles = Screen->GetGridTiles();
		if (!TestEqual(TEXT("Fits this slot: the sword skill only"), Tiles.Num(), 1)) return;
		TestTrue(TEXT("its tile: the sword's picture, its tier, free"), Tiles[0].Icon.Kind == EWoRIconKind::WeaponType && Tiles[0].Icon.WeaponType == EWeaponType::Sword &&
																		  Tiles[0].bHasTier && Tiles[0].Tier == EItemTier::E_Tier && !Tiles[0].bLocked && !Tiles[0].bWorn);
		TestFalse(TEXT("on the tiles"), Screen->IsOnSkillFits());

		Screen->MoveInDirection(0, -1);
		TestTrue(TEXT("Up off the top row: the Fits / all selector"), Screen->IsOnSkillFits());
		Screen->MoveInDirection(1, 0);
		TestTrue(TEXT("Right: All learned, the keys stay on the selector"), Screen->IsSkillsAllLearned() && Screen->IsOnSkillFits());
		Tiles = Screen->GetGridTiles();
		if (!TestEqual(TEXT("both skills"), Tiles.Num(), 2)) return;
		const int32 ChopTile = Tiles[0].Icon.WeaponType == EWeaponType::Axe ? 0 : 1;
		TestTrue(TEXT("the axe skill locked, with its tier"), Tiles[ChopTile].bLocked && Tiles[ChopTile].Tier == EItemTier::S_Tier);
		TestTrue(TEXT("the tabs: a sword and an axe"), Screen->GetGridTypes().Contains(EWeaponType::Sword) && Screen->GetGridTypes().Contains(EWeaponType::Axe));
		Screen->MoveInDirection(0, 1);
		TestFalse(TEXT("Down: back to the tiles"), Screen->IsOnSkillFits());
		const int32 Before = Screen->GetSelected();
		Screen->MoveInGrid(1, 0);
		TestEqual(TEXT("Right moves one tile"), Screen->GetSelected(), Before + 1);

		Screen->ClickGridTab(Screen->GetGridTypes().IndexOfByKey(EWeaponType::Axe) + 1);
		Tiles = Screen->GetGridTiles();
		TestTrue(TEXT("the axe tab: the axe skill alone, from the first tile"), Tiles.Num() == 1 && Tiles[0].Icon.WeaponType == EWeaponType::Axe && Screen->GetSelected() == 0);
		Screen->CycleGridFilter(1);
		TestEqual(TEXT("RB on past the last tab: All again"), Screen->GetGridTiles().Num(), 2);
		Screen->PressBack();
		TestTrue(TEXT("Back: the slots, no grid"), Screen->GetMode() == ELoadoutV2Mode::SkillRows && !Screen->IsPickGrid());
	});

	It("B-643 (Q-643): the slot list is the filled slots and one + Add skill line; a put skill gets its row, a taken-out one loses it; the grid packs left", [this]()
	{
		if (!IsReady()) return;
		UAbilityData *Cleave = NewObject<UAbilityData>(GetTransientPackage());
		Cleave->Name = TEXT("Cleave");
		Cleave->RequiredWeaponType = EWeaponType::Sword;
		Inventories[SCREEN_MEMBER]->Abilities.LearnAbility(Cleave);
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		if (!TestNotNull(TEXT("CommonInput settings"), FCommonInputBase::GetInputSettings())) return;
		FCommonInputBase::GetInputSettings()->LoadData();
		const TSharedRef<SWidget> Built = Screen->TakeWidget();
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->SwitchTab(1);
		const FLoadoutV2SkillsPage &SkillsPage = Screen->GetSkillsPage();
		const int32 Entry = Screen->GetSkillEntry();
		if (!TestTrue(TEXT("the sword's entry"), SkillsPage.Entries.IsValidIndex(Entry))) return;
		auto EntryLines = [Screen, Entry]() { return Screen->GetSkillRows().FilterByPredicate([Entry](const FLoadoutV2SkillRowRef &Ref) { return Ref.Entry == Entry && !Ref.bHeader; }); };
		auto AddLine = [Screen, Entry]() { return Screen->GetSkillRows().FindLastByPredicate([Entry](const FLoadoutV2SkillRowRef &Ref) { return Ref.Entry == Entry && Ref.bAdd; }); };
		const int32 Total = SkillsPage.Entries[Entry].Total;
		const int32 FilledBefore = SkillsPage.Entries[Entry].Filled;
		if (!TestTrue(TEXT("some slot free"), Total > FilledBefore)) return;
		if (!TestEqual(TEXT("only the filled slots and the Add line, no empty-slot rows"), EntryLines().Num(), FilledBefore + 1)) return;
		const int32 Add = AddLine();
		TestTrue(TEXT("+ Add skill last"), Add != INDEX_NONE && Screen->GetLineName(Add).ToString().StartsWith(TEXT("+ ")));
		TestEqual(TEXT("its free count"), Screen->GetLineDetail(Add).ToString(), FString::Printf(TEXT("%d of %d free"), Total - FilledBefore, Total));

		Screen->MoveSelection(Add - Screen->GetSelected());
		Screen->PressA();
		if (!TestTrue(TEXT("the picker"), Screen->GetMode() == ELoadoutV2Mode::SkillPicker && Screen->IsSkillGrid())) return;
		TestTrue(TEXT("its tiles pack left at their own size (Crown: no gaps)"), Screen->IsGridPackedLeft());
		const TArray<FLoadoutV2GridTile> Tiles = Screen->GetGridTiles();
		if (!TestEqual(TEXT("Cleave fits"), Tiles.Num(), 1)) return;
		Screen->PressA();
		if (!TestTrue(TEXT("back on the slots"), Screen->GetMode() == ELoadoutV2Mode::SkillRows)) return;
		TestEqual(TEXT("one more row"), EntryLines().Num(), FilledBefore + 2);
		const int32 Lit = Screen->GetSelected();
		const FLoadoutScreenRow *LitRow = Screen->GetSkillRows().IsValidIndex(Lit) ? WoRLoadoutV2Skills::FindRow(Screen->GetSkillsPage(), Screen->GetSkillRows()[Lit]) : nullptr;
		TestTrue(TEXT("the lit row is the skill just put in"), LitRow && LitRow->Skill == Cleave);

		Screen->PressConfirm();
		TestEqual(TEXT("taking it out removes its row"), EntryLines().Num(), FilledBefore + 1);
		Screen->PressBack();
	});

	It("B-653 (Crown): each Skills entry is a section: its header (name, count, arrow) opens and closes on A or a click; no entry selector, title or Skill slots line", [this]()
	{
		if (!IsReady()) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		if (!TestNotNull(TEXT("CommonInput settings"), FCommonInputBase::GetInputSettings())) return;
		FCommonInputBase::GetInputSettings()->LoadData();
		const TSharedRef<SWidget> Built = Screen->TakeWidget();
		Screen->ActivateWidget();
		Screen->ToggleLoadout();
		Screen->SwitchTab(1);
		const FLoadoutV2SkillsPage &SkillsPage = Screen->GetSkillsPage();
		if (!TestTrue(TEXT("an entry with slots"), SkillsPage.Entries.Num() > 0)) return;
		const int32 HeaderCount = Screen->GetSkillRows().FilterByPredicate([](const FLoadoutV2SkillRowRef &Ref) { return Ref.bHeader; }).Num();
		TestEqual(TEXT("one header per entry"), HeaderCount, SkillsPage.Entries.Num());
		if (!TestTrue(TEXT("the first line is the first entry's header"), Screen->GetSkillRows().Num() > 1 && Screen->GetSkillRows()[0].bHeader && Screen->GetSkillRows()[0].Entry == 0)) return;
		const FLoadoutV2SkillEntry First = SkillsPage.Entries[0];
		TestEqual(TEXT("... its name and count"), Screen->GetLineName(0).ToString(), FString::Printf(TEXT("%s  %d/%d"), *First.Name.ToString(), First.Filled, First.Total));
		TestEqual(TEXT("... ending with the down arrow"), Screen->GetLineDetail(0).ToString(), FString(TEXT("▾")));
		TestEqual(TEXT("the tab lands on the entry's first line, past its header"), Screen->GetSelected(), 1);
		TestFalse(TEXT("Right turns no entry (no selector)"), Screen->MoveInDirection(1, 0));

		Screen->MoveSelection(-Screen->GetSelected());
		Screen->PressA();
		TestFalse(TEXT("A on the header closes it"), Screen->IsSkillSectionOpen(0));
		TestEqual(TEXT("... the header stays lit"), Screen->GetSelected(), 0);
		TestEqual(TEXT("... its arrow turns"), Screen->GetLineDetail(0).ToString(), FString(TEXT("▸")));
		TestFalse(TEXT("... its lines are gone"), Screen->GetSkillRows().ContainsByPredicate([](const FLoadoutV2SkillRowRef &Ref) { return Ref.Entry == 0 && !Ref.bHeader; }));
		Screen->ClickLine(0);
		TestTrue(TEXT("a click opens it again"), Screen->IsSkillSectionOpen(0) && Screen->GetSkillRows().IsValidIndex(1) && Screen->GetSkillRows()[1].Entry == 0);
		const int32 LinesBefore = Screen->GetSkillRows().Num();
		Screen->PressConfirm();
		TestEqual(TEXT("Y on a header changes no slot"), SkillsPage.Entries[0].Filled, First.Filled);
		TestTrue(TEXT("... nor the lines, and the header stays lit and open"),
				 Screen->GetSkillRows().Num() == LinesBefore && Screen->GetSelected() == 0 && Screen->IsSkillSectionOpen(0));
		Screen->PressBack();
	});

	It("S-58 step 2c (PIE 18): options asked for before activation open once the screen is active, past its reset to the list", [this]()
	{
		if (!IsReady()) return;
		ULoadoutV2ScreenWidget *Screen = CreateWidget<ULoadoutV2ScreenWidget>(World(), ULoadoutV2ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->RequestOptions();
		TestFalse(TEXT("nothing opens before activation"), Screen->GetMode() == ELoadoutV2Mode::Options);
		Screen->ActivateWidget();
		TestTrue(TEXT("activated: the options list is open"), Screen->GetMode() == ELoadoutV2Mode::Options);
		Screen->DeactivateWidget();
		Screen->ActivateWidget();
		TestTrue(TEXT("held once only: a later activation opens the list"), Screen->GetMode() == ELoadoutV2Mode::List);
		Screen->RequestOptions();
		TestTrue(TEXT("on an active screen it opens at once"), Screen->GetMode() == ELoadoutV2Mode::Options);
		Screen->PressBack();
		TestFalse(TEXT("S-58 step 3 (2c PIE): Back from asked-for options closes the screen, back to the one that asked"), Screen->IsActivated());
		Screen->ActivateWidget();
		Screen->PressConfirm();
		if (TestTrue(TEXT("its own options (R)"), Screen->GetMode() == ELoadoutV2Mode::Options))
		{
			Screen->PressBack();
			TestTrue(TEXT("Back from its own options goes to its list, the screen stays"), Screen->GetMode() == ELoadoutV2Mode::List && Screen->IsActivated());
		}
	});

	It("S-58 step 5: Loadout v6's items view lists the pouch's fight items, picks through the pool and shows its refusal", [this]()
	{
		if (!IsReady()) return;
		const FName Key = KeyOf(SCREEN_MEMBER);
		// one more than the slots: the first ITEM_SLOTS_START are picked as they are carried, the last is not
		const int32 Kinds = InventoryConstants::ITEM_SLOTS_START + 1;
		TArray<FCrystalId> Gems;
		for (int32 Index = 0; Index < Kinds; ++Index)
		{
			Gems.Add(FCrystalId(static_cast<ECrystalType>(static_cast<int32>(ECrystalType::Garnet) + Index % SCREEN_GEM_KINDS),
								Index < SCREEN_GEM_KINDS ? EItemTier::F_Tier : EItemTier::E_Tier));
			Pool->CarryOrStore(Key, Gems.Last(), 1);
		}
		Pool->CarryOrStore(Key, SCREEN_DURABILITY_STONE, 1);
		if (!TestEqual(TEXT("every slot picked"), Pool->GetUsedItemSlots(Key), InventoryConstants::ITEM_SLOTS_START)) return;

		const TArray<FInventoryScreenTile> Tiles = WoRLoadoutV6::BuildItemTiles(World(), Key);
		TestEqual(TEXT("the gems, not the durability stone (no use in a fight)"), Tiles.Num(), Kinds);
		TestTrue(TEXT("the picked ones first, in pick order"), Tiles.Num() == Kinds && Tiles[0].Row.Item == Pool->GetFightItems(Key)[0] && Tiles[0].bFightItem && !Tiles.Last().bFightItem);

		ULoadoutV6ScreenWidget *Screen = CreateWidget<ULoadoutV6ScreenWidget>(World(), ULoadoutV6ScreenWidget::StaticClass());
		if (!TestNotNull(TEXT("screen"), Screen)) return;
		Screen->ActivateWidget();
		Screen->Load(Key);
		if (!TestTrue(TEXT("the member's pages"), Screen->GetPages().bFound)) return;

		// "+ Add item" lights the first not picked; with every slot taken the pool's pick refuses it, the reason shown
		Screen->OpenItems(INDEX_NONE);
		TestTrue(TEXT("the items view"), Screen->IsInItems() && !Screen->IsInGear() && !Screen->IsInSkills());
		if (!TestEqual(TEXT("the one past the slots lit"), Screen->GetItemTile(), Kinds - 1)) return;
		const FCrystalId PastSlots = Screen->GetItemTiles()[Screen->GetItemTile()].Row.Item;
		Screen->PressPick();
		TestFalse(TEXT("refused: the slots are full"), Pool->IsFightItem(Key, PastSlots));
		TestTrue(TEXT("the pool's own refusal shows"), Screen->GetMessage().EqualTo(WoRInventoryScreen::GetFightPickRefusal(World(), Key, Screen->GetItemTiles()[Screen->GetItemTile()])) && !Screen->GetMessage().IsEmpty());

		// an item row lights its own tile; A unpicks it, the light stays on it and the list on "+ Add item"
		Screen->OpenItems(0);
		if (!TestEqual(TEXT("the first item row's tile"), Screen->GetItemTile(), 0)) return;
		const FCrystalId First = Screen->GetItemTiles()[0].Row.Item;
		Screen->PressPick();
		TestFalse(TEXT("unpicked"), Pool->IsFightItem(Key, First));
		TestTrue(TEXT("no refusal"), Screen->GetMessage().IsEmpty() && Screen->IsInItems());
		TestTrue(TEXT("the light stays on it"), Screen->GetItemTiles().IsValidIndex(Screen->GetItemTile()) && Screen->GetItemTiles()[Screen->GetItemTile()].Row.Item == First);
		TestTrue(TEXT("the list lights + Add item"), Screen->GetRows().IsValidIndex(Screen->GetRow()) && Screen->GetRows()[Screen->GetRow()].Kind == ELoadoutV6RowKind::AddItem);

		// A again picks it back; the list lights its item row
		Screen->PressPick();
		TestTrue(TEXT("picked again"), Pool->IsFightItem(Key, First));
		TestTrue(TEXT("the list lights its row"), Screen->GetRows().IsValidIndex(Screen->GetRow()) && Screen->GetRows()[Screen->GetRow()].Kind == ELoadoutV6RowKind::Item);
		Screen->LeaveItems();
		TestTrue(TEXT("Back: the overview"), !Screen->IsInItems() && Screen->GetItemTiles().IsEmpty());
		Screen->DeactivateWidget();
	});

	It("S-58 step 5b: Loadout v6's crystal Augment tab offers D-231's Restore after a worn gem; locked with nothing to spend, A restores it", [this]()
	{
		if (!IsReady()) return;
		const FCrystalId Gem(ECrystalType::Garnet, EItemTier::F_Tier);
		UInventoryComponent *Inventory = Inventories[SCREEN_MEMBER];
		Inventory->AddCrystal(Gem);
		if (!TestTrue(TEXT("the Garnet in the sword"), Inventory->AttachCrystalToWeapon(IDOf(Sword), Gem))) return;
		const int32 Max = ItemIdentity::GetMaxDurability(Gem);
		Inventory->FindOwnedWeapon(IDOf(Sword))->AttachedItem.Crystal.CurrentDurability = Max / SCREEN_RESTORE_HALF_DIVISOR;
		FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
		Active.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal.CurrentDurability = Max / SCREEN_RESTORE_HALF_DIVISOR;
		FLoadoutScreenMember Member;
		Member.Key = KeyOf(SCREEN_MEMBER);
		Member.Class = Members[SCREEN_MEMBER]->CharacterClass;
		const FLoadoutV2WeaponsPage Page = WoRLoadoutV2::BuildWeaponsPage(Active, Member.Class);
		const FLoadoutV2Entry *Primary = Page.Entries.FindByPredicate([](const FLoadoutV2Entry &Each)
																	  { return Each.Kind == ELoadoutV2EntryKind::Weapon && Each.Place == ELoadoutV2Place::Primary; });
		if (!TestNotNull(TEXT("the sword's entry"), Primary)) return;
		const auto Build = [this, &Member, Primary]() { return WoRLoadoutV6Gear::BuildTiles(World(), Member, *Primary, ELoadoutV6GearSlot::Augment1); };
		const auto IsRestore = [](const FLoadoutV6GearTile &Tile) { return Tile.bRestore; };

		TArray<FLoadoutV6GearTile> Tiles = Build();
		AddInfo(WoRLoadoutV6Gear::GetTilesString({}, 0, Tiles));
		if (!TestEqual(TEXT("Restore right after the worn Garnet"), Tiles.IndexOfByPredicate(IsRestore), 1) || !TestTrue(TEXT("the Garnet ticked first"), Tiles[0].bEquipped)) return;
		TestTrue(FString::Printf(TEXT("no Garnet carried: locked with the reason (%s)"), *Tiles[1].Refusal.ToString()),
				 Tiles[1].IsLocked() && Tiles[1].Refusal.ToString().Contains(TEXT("you have none")));
		TestTrue(TEXT("no swap warning on it"), WoRLoadoutV6Gear::GetSwapWarning(World(), Member, *Primary, ELoadoutV6GearSlot::Augment1, Tiles[1]).IsEmpty());

		Inventory->AddCrystal(Gem);
		Tiles = Build();
		if (!TestTrue(TEXT("one carried: open, saying what it spends"), Tiles.IsValidIndex(1) && Tiles[1].bRestore && !Tiles[1].IsLocked() &&
																			 Tiles[1].Line.ToString().Contains(TEXT("back to")))) return;
		const FText Refusal = WoRLoadoutV6Gear::Equip(World(), Member, *Primary, ELoadoutV6GearSlot::Augment1, Tiles[1]);
		TestTrue(FString::Printf(TEXT("A restores it (%s)"), *Refusal.ToString()), Refusal.IsEmpty());
		TestEqual(TEXT("full again"), Inventory->FindOwnedWeapon(IDOf(Sword))->AttachedItem.GetCurrentDurability(), Max);
		TestFalse(TEXT("full: no Restore tile"), Build().ContainsByPredicate(IsRestore));
	});
}

#endif
