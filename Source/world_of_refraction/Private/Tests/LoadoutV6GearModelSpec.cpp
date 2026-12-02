#if WITH_DEV_AUTOMATION_TESTS

#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/FCombatLoadout.h"
#include "Misc/AutomationTest.h"
#include "UI/Menus/LoadoutV6GearModel.h"

namespace
{
	constexpr ECharacterClass V6_GEAR_CLASS = ECharacterClass::Generic;

	FWeaponInventoryEntry V6OwnedWeapon(UWeaponData *Data)
	{
		FWeaponInventoryEntry Entry = FWeaponInventoryEntry::CreateFromWeapon(Data);
		Entry.PersistentID = FGuid::NewGuid();
		return Entry;
	}

	FLoadoutV2Draft V6WeaponDraft(const FWeaponInventoryEntry &MainHand)
	{
		FLoadoutV2Draft Draft;
		Draft.Kind = ELoadoutV2DraftKind::Weapon;
		Draft.MainHand = MainHand;
		return Draft;
	}

	const FLoadoutV2Entry *V6FindEntry(const FLoadoutV2WeaponsPage &Page, ELoadoutV2Place Place)
	{
		return Page.Entries.FindByPredicate([Place](const FLoadoutV2Entry &Each) { return Each.Kind == ELoadoutV2EntryKind::Weapon && Each.Place == Place; });
	}

	FString V6TabsString(const TArray<FLoadoutV6GearTab> &Tabs)
	{
		TArray<FString> Names;
		for (const FLoadoutV6GearTab &Tab : Tabs)
		{
			Names.Add(Tab.Label.ToString() + (Tab.bEmpty ? TEXT(" (empty)") : TEXT("")));
		}
		return FString::Join(Names, TEXT(", "));
	}
}

BEGIN_DEFINE_SPEC(FLoadoutV6GearModelSpec, "WoR.UI.LoadoutV6Gear", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FCombatLoadout Loadout;
	FWeaponInventoryEntry Sword;
	FWeaponInventoryEntry Bow;
	FWeaponInventoryEntry AxeA;
	FWeaponInventoryEntry AxeB;
	TArray<FWeaponInventoryEntry> Owned;
END_DEFINE_SPEC(FLoadoutV6GearModelSpec)

void FLoadoutV6GearModelSpec::Define()
{
	BeforeEach([this]()
	{
		Loadout = FCombatLoadout();
		Sword = V6OwnedWeapon(NewObject<UWeaponData>(GetTransientPackage()));
		Bow = V6OwnedWeapon(NewObject<UWeaponData>(GetTransientPackage()));
		UWeaponData *Axe = NewObject<UWeaponData>(GetTransientPackage());
		AxeA = V6OwnedWeapon(Axe);
		AxeB = V6OwnedWeapon(Axe);
		Owned = {Sword, Bow, AxeA, AxeB};
		FText Refusal;
		WoRLoadoutV2::ApplyDraft(Loadout, V6_GEAR_CLASS, V6WeaponDraft(Sword), Refusal);
		WoRLoadoutV2::ApplyDraft(Loadout, V6_GEAR_CLASS, V6WeaponDraft(Bow), Refusal);
	});

	It("S-58 step 3: a weapon entry's slot tabs, empty ones marked; an adapter's; the evolution line's one (step 5b)", [this]()
	{
		const FLoadoutV2WeaponsPage Page = WoRLoadoutV2::BuildWeaponsPage(Loadout, V6_GEAR_CLASS);
		const FLoadoutV2Entry *Primary = V6FindEntry(Page, ELoadoutV2Place::Primary);
		if (!TestNotNull(TEXT("the sword's entry"), Primary))
		{
			return;
		}
		TestEqual(TEXT("weapon tabs"), V6TabsString(WoRLoadoutV6Gear::BuildTabs(Loadout, *Primary)),
				  FString(TEXT("Main hand, Off hand (empty), Augment (empty), Augment (empty)")));

		FCombatLoadout WithAdapter;
		FLoadoutV2Draft Adapter;
		Adapter.Kind = ELoadoutV2DraftKind::Adapter;
		Adapter.Adapter = FRingInventoryEntry::CreateFromRing(NewObject<URingData>(GetTransientPackage()));
		Adapter.Adapter.PersistentID = FGuid::NewGuid();
		FText Refusal;
		TestTrue(TEXT("an adapter entry"), WoRLoadoutV2::ApplyDraft(WithAdapter, ECharacterClass::Caster, Adapter, Refusal));
		const FLoadoutV2WeaponsPage AdapterPage = WoRLoadoutV2::BuildWeaponsPage(WithAdapter, ECharacterClass::Caster);
		const FLoadoutV2Entry *Ring = AdapterPage.Entries.FindByPredicate([](const FLoadoutV2Entry &Each) { return Each.Kind == ELoadoutV2EntryKind::Adapter; });
		if (TestNotNull(TEXT("the adapter's entry"), Ring))
		{
			TestEqual(TEXT("adapter tabs"), V6TabsString(WoRLoadoutV6Gear::BuildTabs(WithAdapter, *Ring)), FString(TEXT("Adapter, Augment (empty), Augment (empty)")));
		}

		// S-58 step 5b: the evolution line's one slot (it had none while v2 kept it)
		FLoadoutV2Entry Evolution;
		Evolution.Kind = ELoadoutV2EntryKind::Evolution;
		TestEqual(TEXT("the evolution line's tab, empty with no evolution"), V6TabsString(WoRLoadoutV6Gear::BuildTabs(Loadout, Evolution)), FString(TEXT("Evolution (empty)")));
	});

	It("S-58 step 5b: the evolution line's grid: the worn one ticked first, a free one swaps in, one in use elsewhere locked", [this]()
	{
		const auto MakeEvolution = [](const TCHAR *Name)
		{
			FEvolutionInventoryEntry Owned;
			Owned.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			Owned.Item->ItemName = Name;
			Owned.InstanceID = FGuid::NewGuid();
			return Owned;
		};
		const FEvolutionInventoryEntry Elsewhere = MakeEvolution(TEXT("V6 elsewhere"));
		const FEvolutionInventoryEntry Free = MakeEvolution(TEXT("V6 free"));
		const FEvolutionInventoryEntry Worn = MakeEvolution(TEXT("V6 worn"));
		FCombatLoadout Evolved;
		FLoadoutV2Draft Draft;
		Draft.Kind = ELoadoutV2DraftKind::Evolution;
		Draft.Socket1 = WoRLoadoutV2::MakeEvolutionAttachment(Worn);
		Draft.EvolutionInstance = Worn.InstanceID;
		FText Refusal;
		if (!TestTrue(TEXT("the worn evolution goes in"), WoRLoadoutV2::ApplyDraft(Evolved, V6_GEAR_CLASS, Draft, Refusal)))
		{
			return;
		}
		const FLoadoutV2WeaponsPage Page = WoRLoadoutV2::BuildWeaponsPage(Evolved, V6_GEAR_CLASS);
		const FLoadoutV2Entry *Line = Page.Entries.FindByPredicate([](const FLoadoutV2Entry &Each) { return Each.Kind == ELoadoutV2EntryKind::Evolution; });
		if (!TestNotNull(TEXT("the evolution line"), Line))
		{
			return;
		}
		TestEqual(TEXT("its tab"), V6TabsString(WoRLoadoutV6Gear::BuildTabs(Evolved, *Line)), FString(TEXT("Evolution")));
		const TSet<FGuid> InUse{Worn.InstanceID, Elsewhere.InstanceID};
		const TArray<FLoadoutV6GearTile> Tiles = WoRLoadoutV6Gear::BuildEvolutionTiles(Evolved, V6_GEAR_CLASS, *Line, {Elsewhere, Free, Worn}, InUse, nullptr);
		AddInfo(WoRLoadoutV6Gear::GetTilesString(WoRLoadoutV6Gear::BuildTabs(Evolved, *Line), 0, Tiles));
		if (!TestEqual(TEXT("three evolutions"), Tiles.Num(), 3))
		{
			return;
		}
		TestTrue(TEXT("the worn one first, ticked, open"), Tiles[0].bEquipped && Tiles[0].Draft.EvolutionInstance == Worn.InstanceID && !Tiles[0].IsLocked());
		TestTrue(TEXT("the one in use elsewhere is locked"), Tiles[1].Draft.EvolutionInstance == Elsewhere.InstanceID && Tiles[1].IsLocked());
		TestTrue(TEXT("the free one is open, with the cells after"), Tiles[2].Draft.EvolutionInstance == Free.InstanceID && !Tiles[2].IsLocked() &&
																		 Tiles[2].Line.ToString().Contains(TEXT("Cells after: ")));
		FCombatLoadout After = Evolved;
		TestTrue(TEXT("equipping the free one replaces the worn one"), WoRLoadoutV2::ReplaceEntry(After, V6_GEAR_CLASS, *Line, Tiles[2].Draft, Refusal));
		TestTrue(TEXT("the free one is the evolution now"), After.IsEvolutionLoadout() && After.PrimaryEvolutionInstance == Free.InstanceID);
		TestFalse(TEXT("the compare panel has its lines"), WoRLoadoutV6Gear::BuildTileDetails(Tiles[2], ELoadoutV6GearSlot::Evolution).IsEmpty());
	});

	It("S-58 step 3: the main hand grid: the worn piece ticked first, a piece in another entry locked, identical pieces stacked", [this]()
	{
		const FLoadoutV2WeaponsPage Page = WoRLoadoutV2::BuildWeaponsPage(Loadout, V6_GEAR_CLASS);
		const FLoadoutV2Entry *Primary = V6FindEntry(Page, ELoadoutV2Place::Primary);
		if (!TestNotNull(TEXT("the sword's entry"), Primary))
		{
			return;
		}
		const TArray<FLoadoutV6GearTile> Tiles =
			WoRLoadoutV6Gear::BuildPieceTiles(Loadout, V6_GEAR_CLASS, *Primary, ELoadoutV6GearSlot::MainHand, Owned, {}, nullptr, nullptr);
		AddInfo(WoRLoadoutV6Gear::GetTilesString(WoRLoadoutV6Gear::BuildTabs(Loadout, *Primary), 0, Tiles));
		if (!TestEqual(TEXT("the sword, the bow, the axes as one"), Tiles.Num(), 3))
		{
			return;
		}
		TestTrue(TEXT("the sword first, ticked, open"), Tiles[0].bEquipped && Tiles[0].Draft.MainHand.PersistentID == Sword.PersistentID && !Tiles[0].IsLocked());
		TestTrue(TEXT("the bow is the other entry's"), Tiles[1].Draft.MainHand.PersistentID == Bow.PersistentID);
		TestEqual(TEXT("so it's locked with the reason"), Tiles[1].Refusal.ToString(), FString(TEXT("In another entry.")));
		TestTrue(TEXT("two identical axes, one tile, open"), Tiles[2].Count == 2 && !Tiles[2].IsLocked() && Tiles[2].bHasTier);
		TestTrue(TEXT("its line is the cells after"), Tiles[2].Line.ToString().StartsWith(TEXT("Cells after: ")));

		FCombatLoadout After = Loadout;
		FText Refusal;
		TestTrue(TEXT("equipping the axe tile replaces the main hand"), WoRLoadoutV2::ReplaceEntry(After, V6_GEAR_CLASS, *Primary, Tiles[2].Draft, Refusal));
		TestTrue(TEXT("the axe in hand, the bow kept"), After.PrimaryWeapon.WeaponEntry.PersistentID == AxeA.PersistentID &&
															 After.SecondaryWeapon.WeaponEntry.PersistentID == Bow.PersistentID);
		AxeA.Weapon->Description = TEXT("A test axe.");
		const TArray<FLoadoutV2DetailLine> Details = WoRLoadoutV6Gear::BuildTileDetails(Tiles[2], ELoadoutV6GearSlot::MainHand);
		TestTrue(TEXT("the compare panel opens on the piece's own line"), Details.Num() > 0 && Details[0].Kind == ELoadoutV2DetailKind::Piece);
		// S-58 3c: an axe with no numbers (power 0, no scaling, as DA_Weapon_BeardedAxe) still shows its text
		TestTrue(TEXT("its description as a note"), Details.ContainsByPredicate([](const FLoadoutV2DetailLine &Line)
																				 { return Line.Kind == ELoadoutV2DetailKind::Effect && Line.Value.ToString() == TEXT("A test axe."); }));
	});

	It("S-58 step 3: a plain one-hander takes no off hand, so every off-hand tile is locked", [this]()
	{
		const FLoadoutV2WeaponsPage Page = WoRLoadoutV2::BuildWeaponsPage(Loadout, V6_GEAR_CLASS);
		const FLoadoutV2Entry *Primary = V6FindEntry(Page, ELoadoutV2Place::Primary);
		if (!TestNotNull(TEXT("the sword's entry"), Primary))
		{
			return;
		}
		const TArray<FLoadoutV6GearTile> Tiles = WoRLoadoutV6Gear::BuildPieceTiles(Loadout, V6_GEAR_CLASS, *Primary, ELoadoutV6GearSlot::OffHand, Owned, {}, nullptr, nullptr);
		TestFalse(TEXT("pieces are listed"), Tiles.IsEmpty());
		TestFalse(TEXT("no worn off hand"), Tiles.ContainsByPredicate([](const FLoadoutV6GearTile &Tile) { return Tile.bEquipped; }));
		TestTrue(TEXT("each locked"), !Tiles.ContainsByPredicate([](const FLoadoutV6GearTile &Tile) { return !Tile.IsLocked(); }));
		TestTrue(TEXT("the axes say why (a Single only main hand)"), Tiles.ContainsByPredicate([](const FLoadoutV6GearTile &Tile)
																								{ return Tile.Refusal.ToString().EndsWith(TEXT("takes no off hand.")); }));
	});
}

#endif
