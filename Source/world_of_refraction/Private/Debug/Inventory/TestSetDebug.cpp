// TestSetDebug.cpp

#include "Debug/Inventory/TestSetDebug.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Currency/CurrencyWallet.h"
#include "Debug/Currency/MaxResourcesDebug.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/GearGive.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/WornGear.h"
#include "Misc/SecureHash.h"
#include "Pool/PoolSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/TrialRunSubsystem.h"
#include "UObject/UnrealType.h"
#include "UI/Menus/LoadoutScreenModel.h"
#include "UI/Menus/LoadoutSkillsModel.h"
#include "UI/Menus/LoadoutV2Model.h"
#include "WoRLog.h"

namespace
{
	constexpr float TEST_SET_SCREEN_SECONDS = 12.0f;
	/** Crown, 2026-11-25: the set's skills are learned at F, not upgraded. */
	constexpr EItemTier TEST_SET_SKILL_TIER = EItemTier::F_Tier;
	/** More than every worn entry's slots together; stops the fill loop if a put ever doesn't take. */
	constexpr int32 MAX_SKILL_SLOT_FILLS = 32;

	FString CrystalName(const FCrystalId &Id)
	{
		return FString::Printf(TEXT("%s %s"), *UEnum::GetValueAsString(Id.Type), *UEnum::GetValueAsString(Id.Tier));
	}

	template <class TAsset>
	TArray<TAsset *> Resolve(const TArray<FName> &Names)
	{
		TArray<TAsset *> Out;
		for (const FName Name : Names)
		{
			if (TAsset *Asset = Cast<TAsset>(WoRTestSet::FindAsset(TAsset::StaticClass(), Name)))
			{
				Out.Add(Asset);
			}
		}
		return Out;
	}

	template <class TAsset>
	TAsset *ResolveOne(FName Name)
	{
		return Name.IsNone() ? nullptr : Cast<TAsset>(WoRTestSet::FindAsset(TAsset::StaticClass(), Name));
	}

	void AddStockLines(TArray<FMerchantStockEntry> &Stock, const TArray<UPrimaryDataAsset *> &Assets)
	{
		for (UPrimaryDataAsset *Asset : Assets)
		{
			Stock.AddDefaulted_GetRef().Asset = Asset;
		}
	}

	template <class TAsset>
	TArray<UPrimaryDataAsset *> AsStock(const TArray<TAsset *> &Assets)
	{
		return TArray<UPrimaryDataAsset *>(Assets);
	}

	/** Runs Change on the active loadout through the screen's door; the refusal (the door's or the change's) in Lines. */
	bool ChangeSetGear(ULoadoutComponent &Loadout, const UInventoryComponent &Inventory, TFunctionRef<bool(FCombatLoadout &, FText &)> Change, const TCHAR *What,
					TArray<FString> &Lines)
	{
		bool bApplied = false;
		FText ChangeRefusal;
		FText DoorRefusal;
		const bool bDone = Loadout.TryChangeGear(Inventory.ActiveLoadoutIndex, [&](FCombatLoadout &Changed) { bApplied = Change(Changed, ChangeRefusal); }, DoorRefusal);
		Lines.Add(FString::Printf(TEXT("%s: %s"), What, bDone && bApplied ? TEXT("in") : *FString::Printf(TEXT("REFUSED (%s)"), *(bDone ? ChangeRefusal : DoorRefusal).ToString())));
		return bDone && bApplied;
	}

	/** The owned gear the character had, by name, and its ids (weapons and adapters move to the chest; evolutions can't
	 *  yet, Q-323). */
	struct FOldGear
	{
		TArray<FGuid> Movable;
		TArray<FString> Names;
	};

	FOldGear ReadOldGear(const UPoolSubsystem &Pool, FName Key)
	{
		FOldGear Old;
		const FPoolGearView View = Pool.GetOwnedGearOf(Key);
		for (const FWeaponInventoryEntry *Weapon : View.Weapons)
		{
			Old.Movable.Add(Weapon->PersistentID);
			Old.Names.Add(Weapon->Weapon ? Weapon->Weapon->Name : TEXT("?"));
		}
		for (const FRingInventoryEntry *Adapter : View.Adapters)
		{
			Old.Movable.Add(Adapter->PersistentID);
			Old.Names.Add(Adapter->Ring ? Adapter->Ring->Name : TEXT("?"));
		}
		for (const FEvolutionInventoryEntry *Evolution : View.Evolutions)
		{
			Old.Names.Add(Evolution->Item ? Evolution->Item->ItemName : TEXT("?"));
		}
		return Old;
	}

	FString SkillNames(const FPoolSkills *Skills)
	{
		TArray<FString> Names;
		for (const FSpellInstance &Spell : Skills ? Skills->Spells : TArray<FSpellInstance>())
		{
			Names.Add(Spell.Spell ? Spell.Spell->Name : TEXT("?"));
		}
		for (const FAbilityInstance &Ability : Skills ? Skills->Abilities : TArray<FAbilityInstance>())
		{
			Names.Add(Ability.Ability ? Ability.Ability->Name : TEXT("?"));
		}
		return Names.IsEmpty() ? FString(TEXT("none")) : FString::Join(Names, TEXT(", "));
	}

	/** An owned copy of Asset used again (not a class kit piece, not taken yet, and loose: B-642, both sockets empty), so a
	 *  second run doesn't pile copies in the chest; else Give() gives a fresh one through the inventory (it reaches the
	 *  pool as the character's). Its id, invalid when refused. */
	template <class TEntry, class TAsset>
	FGuid ReuseOrGive(const TArray<TEntry> &Owned, TAsset *TEntry::*Field, const TAsset *Asset, const TSet<FGuid> &Taken, const UPoolSubsystem &Pool,
					  TFunctionRef<bool()> Give)
	{
		const TEntry *Found = Owned.FindByPredicate([&](const TEntry &Entry)
		{
			return Entry.*Field == Asset && !Taken.Contains(Entry.PersistentID) && !Pool.IsClassDefault(Entry.PersistentID) &&
				   WoRTestSet::IsLoose(Entry.AttachedItem, Entry.StoneSocket);
		});
		if (Found)
		{
			return Found->PersistentID;
		}
		return Give() ? Owned.Last().PersistentID : FGuid();
	}

	/** The set's weapons and adapters (Gear's ids) at Tier, where a level-up writes it (the owned entry, then its loadout
	 *  copies); the set's evolutions in the member's list and the pool's. One line per piece raised. */
	void SetSetTier(UInventoryComponent &Inventory, UEvolutionInventoryComponent &Evolutions, UPoolSubsystem &Pool, const TArray<FGuid> &Gear,
					const TArray<FGuid> &EvolutionIDs, EItemTier Tier, TArray<FString> &Lines)
	{
		TArray<FString> Raised;
		TArray<FGuid> Changed;
		for (const FGuid &ID : Gear)
		{
			FWeaponInventoryEntry *Weapon = Inventory.FindOwnedWeapon(ID);
			FRingInventoryEntry *Ring = Weapon ? nullptr : Inventory.FindOwnedRing(ID);
			EItemTier *Owned = Weapon ? &Weapon->Tier : Ring ? &Ring->Tier : nullptr;
			if (Owned && *Owned != Tier)
			{
				if (Weapon)
				{
					Raised.Add(Weapon->Weapon ? Weapon->Weapon->Name : TEXT("?"));
				}
				else
				{
					Raised.Add(Ring->Ring ? Ring->Ring->Name : TEXT("?"));
				}
				*Owned = Tier;
				Changed.Add(ID);
			}
		}
		// After the writes: RefreshLoadoutsFromOwned reaches the pool, whose change event can rewrite the owned arrays.
		for (const FGuid &ID : Changed)
		{
			Inventory.RefreshLoadoutsFromOwned(ID);
		}
		for (const FGuid &ID : EvolutionIDs)
		{
			FEvolutionInventoryEntry *Mine = Evolutions.Entries.FindByPredicate([&ID](const FEvolutionInventoryEntry &E) { return E.InstanceID == ID; });
			if (Mine && Mine->Tier != Tier)
			{
				Raised.Add(Mine->Item ? Mine->Item->ItemName : TEXT("?"));
				Mine->Tier = Tier;
			}
			if (FEvolutionInventoryEntry *Stored = Pool.FindEvolutionInPool(ID))
			{
				Stored->Tier = Tier;
			}
		}
		// The loadouts' copies of a worn evolution take the new tier too (a refused or skipped kit leaves them in place).
		for (const FGuid &ID : EvolutionIDs)
		{
			Inventory.RefreshEvolutionInLoadouts(ID);
		}
		Lines.Add(FString::Printf(TEXT("tier %s: %s"), *UEnum::GetValueAsString(Tier), Raised.IsEmpty() ? TEXT("every piece already") : *FString::Join(Raised, TEXT(", "))));
	}

	// OBSOLETE (B-642: the set slots no skill, Crown fills them on the Skills page): delete after Crown's PIE pass.
	[[maybe_unused]] bool FindSetMember(UWorld *World, const ULoadoutComponent *PawnLoadout, FLoadoutScreenMember &OutMember)
	{
		for (const FLoadoutScreenMember &Member : WoRLoadoutScreen::BuildMembers(World))
		{
			UInventoryComponent *Inventory = nullptr;
			if (WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory) == PawnLoadout)
			{
				OutMember = Member;
				return true;
			}
		}
		return false;
	}

	/** Every empty skill slot of the worn entries gets the first skill its list offers, as the Skills tab would put it. */
	[[maybe_unused]] FString FillSkillSlots(UWorld *World, const FLoadoutScreenMember &Member) // OBSOLETE (B-642), as above
	{
		TArray<FString> Put;
		for (int32 Fill = 0; Fill < MAX_SKILL_SLOT_FILLS; ++Fill)
		{
			const FLoadoutSkillsPage Page = WoRLoadoutSkills::BuildSkillsPage(World, Member);
			bool bPut = false;
			for (int32 Tab = 0; Tab < Page.Tabs.Num() && !bPut; ++Tab)
			{
				for (const FLoadoutScreenRow &Row : Page.Tabs[Tab].Rows)
				{
					if (Row.Kind != ELoadoutScreenRowKind::EmptySkill)
					{
						continue;
					}
					for (const FLoadoutScreenChoice &Choice : WoRLoadoutSkills::BuildSkillChoices(World, Member, Page, Tab, Row))
					{
						if (Choice.Refusal.IsEmpty() && Choice.Row.Skill && WoRLoadoutSkills::ApplySkill(World, Member, Page.Tabs[Tab], Row, Choice.Row.Skill).IsEmpty())
						{
							Put.Add(FString::Printf(TEXT("%s in %s"), *Choice.Row.Skill->Name, *Page.Tabs[Tab].Title.ToString()));
							bPut = true;
							break;
						}
					}
					if (bPut)
					{
						break;
					}
				}
			}
			if (!bPut)
			{
				break;
			}
		}
		return FString::Printf(TEXT("skill slots filled: %s"), Put.IsEmpty() ? TEXT("none (no empty slot, or nothing offered)") : *FString::Join(Put, TEXT(", ")));
	}

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorld GTestSetCmd(
		TEXT("wor.Debug.TestSet"),
		TEXT("DEBUG (B-634): the played character's bag, worn gear and learned skills become the current test set "
			 "(Config/DefaultGame.ini [/Script/world_of_refraction.WoRTestSet]); every currency 9999; saves. Replaced gear goes to "
			 "the home chest, replaced items to storage; learned skills outside the set are overwritten. Gear, crystals and stones at S, "
			 "skills at F, Garrick's sockets and every skill slot filled. The log lists what was replaced. Hub only."),
		FConsoleCommandWithWorldDelegate::CreateLambda(
			[](UWorld *World)
			{
				const FString Report = WoRTestSet::Apply(World);
				UE_LOG(LogWoR, Display, TEXT("[TestSet]\n%s"), *Report);
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, TEST_SET_SCREEN_SECONDS, FColor::Cyan, Report);
				}
			}));

	FAutoConsoleCommand GPrintTestSetCmd(
		TEXT("wor.Debug.PrintTestSet"),
		TEXT("DEBUG (B-634): lists the current test set and any name that resolves to no asset."),
		FConsoleCommandDelegate::CreateLambda(
			[]()
			{
				UE_LOG(LogWoR, Display, TEXT("%s"), *WoRTestSet::GetTestSetString(*GetDefault<UWoRTestSet>()));
			}));
#endif // !UE_BUILD_SHIPPING
}

UObject *WoRTestSet::FindAsset(const UClass *Class, FName AssetName)
{
	if (!Class || AssetName.IsNone())
	{
		return nullptr;
	}
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().GetAssetsByClass(Class->GetClassPathName(), Found, /*bSearchSubClasses=*/true);
	const TArray<FAssetData> Named = Found.FilterByPredicate([AssetName](const FAssetData &Asset) { return Asset.AssetName == AssetName; });
	if (Named.Num() != 1)
	{
		UE_LOG(LogWoR, Warning, TEXT("[TestSet] %s %s: %d asset(s) found with that name (need exactly one)"), *Class->GetName(), *AssetName.ToString(), Named.Num());
		return nullptr;
	}
	return Named[0].GetAsset();
}

TArray<FString> WoRTestSet::FindUnresolvedNames(const UWoRTestSet &Set)
{
	TArray<FString> Missing;
	const auto Check = [&Missing](const TCHAR *List, const UClass *Class, const TArray<FName> &Names)
	{
		for (const FName Name : Names)
		{
			if (!FindAsset(Class, Name))
			{
				Missing.Add(FString::Printf(TEXT("%s: %s"), List, *Name.ToString()));
			}
		}
	};
	Check(TEXT("Weapons"), UWeaponData::StaticClass(), Set.Weapons);
	Check(TEXT("Adapters"), URingData::StaticClass(), Set.Adapters);
	Check(TEXT("Evolutions"), UEvolutionItemData::StaticClass(), Set.Evolutions);
	Check(TEXT("Abilities"), UAbilityData::StaticClass(), Set.Abilities);
	Check(TEXT("Spells"), USpellData::StaticClass(), Set.Spells);
	Check(TEXT("GenericEvolution"), UEvolutionItemData::StaticClass(), {Set.GenericEvolution});
	Check(TEXT("GenericWeapon"), UWeaponData::StaticClass(), {Set.GenericWeapon});
	Check(TEXT("GenericOffHand"), UWeaponData::StaticClass(), {Set.GenericOffHand});
	Check(TEXT("GenericAdapter"), URingData::StaticClass(), {Set.GenericAdapter});
	return Missing;
}

TArray<FMerchantStockEntry> WoRTestSet::GetStock(const UWoRTestSet &Set, EMerchantType Vendor)
{
	TArray<FMerchantStockEntry> Stock;
	const auto AddItems = [&Set, &Stock](TFunctionRef<bool(ECrystalType)> Sells)
	{
		for (const FWoRTestSetItem &Item : Set.Items)
		{
			if (Sells(Item.Crystal.Type))
			{
				FMerchantStockEntry &Line = Stock.AddDefaulted_GetRef();
				Line.Crystal = Item.Crystal;
				Line.Count = Item.Count;
			}
		}
	};
	switch (Vendor)
	{
	case EMerchantType::Blacksmith:
		AddStockLines(Stock, AsStock(Resolve<UWeaponData>(Set.Weapons)));
		break;
	case EMerchantType::Jeweler:
		AddStockLines(Stock, AsStock(Resolve<URingData>(Set.Adapters)));
		break;
	case EMerchantType::CombatMaster:
		AddStockLines(Stock, AsStock(Resolve<UAbilityData>(Set.Abilities)));
		break;
	case EMerchantType::SpellShop:
		AddStockLines(Stock, AsStock(Resolve<USpellData>(Set.Spells)));
		break;
	case EMerchantType::Spiritualist:
		AddStockLines(Stock, AsStock(Resolve<UEvolutionItemData>(Set.Evolutions)));
		AddItems([](ECrystalType Type) { return CrystalTypeHelpers::IsGemType(Type); });
		break;
	case EMerchantType::StoneSmith:
		AddItems([](ECrystalType Type) { return CrystalTypeHelpers::IsAugmentStoneType(Type); });
		break;
	default:
		break; // the loadout vendor sells built loadouts, not pieces: its own stock stays
	}
	return Stock;
}

bool WoRTestSet::WearGenericKit(FCombatLoadout &Loadout, const FEvolutionInventoryEntry &Evolution, const FWeaponInventoryEntry &Weapon,
								const FWeaponInventoryEntry &OffHand, const FRingInventoryEntry &Adapter, FText &OutRefusal)
{
	using namespace WoRLoadoutV2;
	constexpr ECharacterClass Generic = ECharacterClass::Generic;
	int32 CellsAfter = 0;
	RemoveAllGear(Loadout, Generic);

	FLoadoutV2Draft Seat;
	Seat.Kind = ELoadoutV2DraftKind::Evolution;
	Seat.EvolutionInstance = Evolution.InstanceID;
	Seat.Socket1 = MakeEvolutionAttachment(Evolution);
	// The first entry never empties (D-116): it is replaced by the evolution, or the evolution goes in an empty loadout.
	const TArray<FLoadoutV2Entry> Entries = BuildWeaponsPage(Loadout, Generic).Entries;
	if (Entries.IsEmpty())
	{
		OutRefusal = CheckDraft(Loadout, Generic, Seat, CellsAfter);
		if (!OutRefusal.IsEmpty() || !ApplyDraft(Loadout, Generic, Seat, OutRefusal))
		{
			return false;
		}
	}
	else
	{
		OutRefusal = CheckEntryEdit(Loadout, Generic, Entries[0], Seat, CellsAfter);
		if (!OutRefusal.IsEmpty() || !ReplaceEntry(Loadout, Generic, Entries[0], Seat, OutRefusal))
		{
			return false;
		}
	}

	FLoadoutV2Draft Arms;
	Arms.Kind = ELoadoutV2DraftKind::Weapon;
	Arms.MainHand = Weapon;
	Arms.OffHand = OffHand;
	Arms.Socket1 = Weapon.AttachedItem; // the sockets stay on their piece (Q-476c)
	Arms.Socket2 = Weapon.StoneSocket;
	OutRefusal = CheckDraft(Loadout, Generic, Arms, CellsAfter);
	if (!OutRefusal.IsEmpty() || !ApplyDraft(Loadout, Generic, Arms, OutRefusal))
	{
		return false;
	}

	FLoadoutV2Draft Ring;
	Ring.Kind = ELoadoutV2DraftKind::Adapter;
	Ring.Adapter = Adapter;
	Ring.Socket1 = Adapter.AttachedItem;
	Ring.Socket2 = Adapter.StoneSocket;
	OutRefusal = CheckDraft(Loadout, Generic, Ring, CellsAfter);
	return OutRefusal.IsEmpty() && ApplyDraft(Loadout, Generic, Ring, OutRefusal);
}

bool WoRTestSet::IsLoose(const FRuntimeAttachedItem &Socket, const FRuntimeAttachedItem &StoneSocket)
{
	return Socket.IsEmpty() && StoneSocket.IsEmpty();
}

TArray<FCrystalId> WoRTestSet::GetLooseSocketCrystals(const UWoRTestSet &Set)
{
	TArray<FCrystalId> Loose;
	for (const FCrystalId &Crystal : {Set.GenericWeaponCrystal, Set.GenericWeaponStone, Set.GenericAdapterCrystal})
	{
		if (Crystal.Type != ECrystalType::None)
		{
			Loose.Add(Crystal);
		}
	}
	return Loose;
}

bool WoRTestSet::TakeOffAll(FCombatLoadout &Loadout, ECharacterClass Class, const FWeaponInventoryEntry &KitWeapon, FText &OutRefusal)
{
	FCombatLoadout Bare = Loadout; // all or nothing: a refusal leaves the worn gear as it was
	WoRLoadoutV2::RemoveAllGear(Bare, Class);
	const TArray<FLoadoutV2Entry> Entries = WoRLoadoutV2::BuildWeaponsPage(Bare, Class).Entries;
	if (KitWeapon.IsValid() && !Entries.IsEmpty())
	{
		FLoadoutV2Draft Kit;
		Kit.Kind = ELoadoutV2DraftKind::Weapon;
		Kit.MainHand = KitWeapon;
		Kit.Socket1 = KitWeapon.AttachedItem; // the sockets stay on their piece (Q-476c)
		Kit.Socket2 = KitWeapon.StoneSocket;
		if (!WoRLoadoutV2::ReplaceEntry(Bare, Class, Entries[0], Kit, OutRefusal))
		{
			return false;
		}
	}
	Loadout = Bare;
	return true;
}

FString WoRTestSet::Apply(UWorld *World)
{
	const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn *Pawn = PC ? PC->GetPawn() : nullptr;
	UInventoryComponent *Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
	ULoadoutComponent *Loadout = Pawn ? Pawn->FindComponentByClass<ULoadoutComponent>() : nullptr;
	UEvolutionInventoryComponent *Evolutions = Pawn ? Pawn->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
	const UCharacterDataComponent *DataComponent = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (!Inventory || !Loadout || !Evolutions || !DataComponent || !DataComponent->CharacterData || !Pool ||
		!Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
	{
		return TEXT("no played character with an inventory, a loadout and a pool here");
	}
	if (World->GetNetMode() == NM_Client)
	{
		return TEXT("only the host can set the test set");
	}
	if (Pool->IsRunLayerActive())
	{
		return TEXT("a run is open: gear given now would be run-only; use it in the hub");
	}

	const UWoRTestSet &Set = *GetDefault<UWoRTestSet>();
	const FName Key = UPoolSubsystem::GetCharacterKey(DataComponent);
	const FName PouchKey = WoRGive::GetPouchKey(World, Key);
	const ECharacterClass Class = DataComponent->CharacterData->CharacterClass;
	TArray<FString> Lines;
	for (const FString &Missing : FindUnresolvedNames(Set))
	{
		Lines.Add(FString::Printf(TEXT("not found, skipped: %s"), *Missing));
	}

	// What it replaces, first (B-634: logged so it can be put back by hand).
	const FOldGear Old = ReadOldGear(*Pool, Key);
	Lines.Add(FString::Printf(TEXT("replaced gear: %s"), Old.Names.IsEmpty() ? TEXT("none") : *FString::Join(Old.Names, TEXT(", "))));
	if (!Pool->HasBankedSkills(Key))
	{
		Pool->BankSkills(Key, Inventory->Spells.LearnedSpells, Inventory->Abilities.LearnedAbilities);
	}
	Lines.Add(FString::Printf(TEXT("replaced skills: %s"), *SkillNames(Pool->FindSkills(Key))));
	const TMap<FCrystalId, int32> OldItems = Pool->GetCarriedItems(PouchKey);
	TArray<FString> ItemNames;
	for (const TPair<FCrystalId, int32> &Stack : OldItems)
	{
		ItemNames.Add(FString::Printf(TEXT("%s x%d"), *CrystalName(Stack.Key), Stack.Value));
		Pool->MoveToStorage(PouchKey, Stack.Key, Stack.Value);
	}
	Lines.Add(FString::Printf(TEXT("replaced pouch (now in storage): %s"), ItemNames.IsEmpty() ? TEXT("none") : *FString::Join(ItemNames, TEXT(", "))));

	// The pouch: the set's items, and (B-642) the crystals and stone the Generic's sockets held, loose for the player to put in.
	for (const FWoRTestSetItem &Item : Set.Items)
	{
		Pool->CarryOrStore(PouchKey, Item.Crystal, Item.Count);
	}
	for (const FCrystalId &Crystal : GetLooseSocketCrystals(Set))
	{
		Pool->CarryOrStore(PouchKey, Crystal, 1);
	}

	// The bag: the set's gear, each once, loose (B-642: an owned copy is used again only with both sockets empty).
	TMap<FName, FGuid> Given;
	TSet<FGuid> Taken;
	for (UWeaponData *Weapon : Resolve<UWeaponData>(Set.Weapons))
	{
		const FGuid ID = ReuseOrGive(Inventory->Weapons, &FWeaponInventoryEntry::Weapon, Weapon, Taken, *Pool, [&]() { return Inventory->AddWeapon(Weapon); });
		Given.Add(Weapon->GetFName(), ID);
		Taken.Add(ID);
	}
	for (URingData *Ring : Resolve<URingData>(Set.Adapters))
	{
		const FGuid ID = ReuseOrGive(Inventory->Rings, &FRingInventoryEntry::Ring, Ring, Taken, *Pool, [&]() { return Inventory->AddRing(Ring); });
		Given.Add(Ring->GetFName(), ID);
		Taken.Add(ID);
	}
	TArray<FGuid> SetEvolutionIDs;
	for (UEvolutionItemData *Evolution : Resolve<UEvolutionItemData>(Set.Evolutions))
	{
		// CL-15: at most 5 owned; one already owned of this asset is used again (evolutions can't go to the chest yet).
		const FEvolutionInventoryEntry *Owned = Evolutions->Entries.FindByPredicate([Evolution](const FEvolutionInventoryEntry &E) { return E.Item == Evolution; });
		const bool bGiven = !Owned && Inventory->AddEvolutionInstance(Evolution);
		const FGuid ID = Owned ? Owned->InstanceID : bGiven ? Evolutions->Entries.Last().InstanceID : FGuid();
		Lines.Add(FString::Printf(TEXT("evolution %s: %s"), *Evolution->ItemName, Owned ? TEXT("already owned") : bGiven ? TEXT("given") : TEXT("REFUSED (5 owned, CL-15)")));
		SetEvolutionIDs.Add(ID);
	}
	TArray<FGuid> SetGearIDs;
	Given.GenerateValueArray(SetGearIDs);
	SetSetTier(*Inventory, *Evolutions, *Pool, SetGearIDs, SetEvolutionIDs, Set.GearTier, Lines);

	// B-642 (Crown: "its not an accurate test if we are bypassing things"): nothing is worn or socketed. A Generic's worn
	// gear comes off through the loadout's door, so Crown builds the three sources (the evolution primary, the sword and
	// shield, the adapter) on the Loadout screens; another class keeps its worn gear (its own kit, not the set's).
	if (Class == ECharacterClass::Generic)
	{
		// D-116: the first entry never empties, so it gets the class kit's own weapon (a copy: the arrays may move), and no
		// set piece stays worn. With no kit weapon owned, the first entry stays as it is (said in the report).
		const FWeaponInventoryEntry *KitWeapon = Inventory->Weapons.FindByPredicate([Pool](const FWeaponInventoryEntry &Entry) { return Pool->IsClassDefault(Entry.PersistentID); });
		const FWeaponInventoryEntry KitCopy = KitWeapon ? *KitWeapon : FWeaponInventoryEntry();
		const bool bTakenOff = ChangeSetGear(*Loadout, *Inventory, [Class, &KitCopy](FCombatLoadout &Changed, FText &Refusal) { return TakeOffAll(Changed, Class, KitCopy, Refusal); },
											 KitCopy.IsValid() ? TEXT("worn gear taken off, the class kit's weapon in the first entry (equip the set on the Loadout screens)")
															   : TEXT("worn gear taken off but the first entry (no class kit weapon owned; D-116 keeps it)"),
											 Lines);
		if (!bTakenOff)
		{
			// The gear and items are given; nothing more is changed or saved, so the refusal above can be read and fixed.
			Lines.Add(TEXT("STOPPED before the chest, the skills, the currencies and the save: the worn gear could not come off (see above)"));
			return FString::Join(Lines, TEXT("\n"));
		}
	}
	else
	{
		Lines.Add(FString::Printf(TEXT("worn gear: kept (%s)"), *UEnum::GetValueAsString(Class)));
	}

	// The old gear that isn't worn now goes to the home chest (nothing leaves the pool; GiveGear also takes it out of the
	// character's other loadouts). A class kit piece stays its own; a reused set piece stays in the bag.
	const FWornGear *Worn = Pool->GetWornGear(Key);
	const TArray<FGuid> WornIDs = Worn ? Worn->GetPieceIDs() : TArray<FGuid>();
	int32 Chested = 0;
	for (const FGuid &ID : Old.Movable)
	{
		if (!WornIDs.Contains(ID) && !Taken.Contains(ID) && !Pool->IsClassDefault(ID) && Pool->GiveGear(ID, UPoolSubsystem::GetChestKey()))
		{
			++Chested;
		}
	}
	Lines.Add(FString::Printf(TEXT("old gear to the home chest: %d of %d"), Chested, Old.Movable.Num()));

	// The learned skills: exactly the set's, at F (the member reloads them from the store). One already known keeps its
	// instance (put back to F); the others are overwritten, their names in "replaced skills" above.
	const TArray<UAbilityData *> SetAbilities = Resolve<UAbilityData>(Set.Abilities);
	const TArray<USpellData *> SetSpells = Resolve<USpellData>(Set.Spells);
	const FPoolSkills *Known = Pool->FindSkills(Key);
	const TArray<FSpellInstance> KeptSpells = Known ? Known->Spells.FilterByPredicate([&SetSpells](const FSpellInstance &S) { return SetSpells.Contains(S.Spell); })
													: TArray<FSpellInstance>();
	const TArray<FAbilityInstance> KeptAbilities = Known ? Known->Abilities.FilterByPredicate([&SetAbilities](const FAbilityInstance &A) { return SetAbilities.Contains(A.Ability); })
														 : TArray<FAbilityInstance>();
	Pool->SetSkills(Key, KeptSpells, KeptAbilities);
	TArray<FString> Learned;
	TArray<FString> Refused;
	for (UAbilityData *Ability : SetAbilities)
	{
		(Pool->KnowsAbility(Key, Ability) || Pool->LearnSkillCopy(Key, Ability) ? Learned : Refused).Add(Ability->Name);
	}
	for (USpellData *Spell : SetSpells)
	{
		(Pool->KnowsSpell(Key, Spell) || Pool->LearnSkillCopy(Key, Spell) ? Learned : Refused).Add(Spell->Name);
	}
	if (const FPoolSkills *Now = Pool->FindSkills(Key))
	{
		TArray<FSpellInstance> Spells = Now->Spells;
		TArray<FAbilityInstance> Abilities = Now->Abilities;
		for (FSpellInstance &Spell : Spells)
		{
			Spell.Tier = TEST_SET_SKILL_TIER;
		}
		for (FAbilityInstance &Ability : Abilities)
		{
			Ability.Tier = TEST_SET_SKILL_TIER;
		}
		Pool->SetSkills(Key, Spells, Abilities);
	}
	Lines.Add(FString::Printf(TEXT("skills learned at %s: %s%s"), *UEnum::GetValueAsString(TEST_SET_SKILL_TIER), Learned.IsEmpty() ? TEXT("none") : *FString::Join(Learned, TEXT(", ")),
							  Refused.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("; REFUSED: %s"), *FString::Join(Refused, TEXT(", ")))));

	Lines.Add(TEXT("skill slots: left empty (B-642: fill them on the Loadout's Skills page)"));

	if (UCurrencyComponent *Wallet = CurrencyWallet::FindFor(Pawn))
	{
		const TArray<FString> Raised = WoRMaxResources::TopUp(*Wallet);
		Lines.Add(FString::Printf(TEXT("currencies: %s"), Raised.IsEmpty() ? TEXT("all 9999 already") : *FString::Join(Raised, TEXT(", "))));
	}
	USaveSubsystem *Save = GameInstance->GetSubsystem<USaveSubsystem>();
	if (Save)
	{
		Save->SetAppliedTestSet(GetFingerprint(Set));
	}
	Lines.Add(Save && Save->SaveNow(World, /*bAsync=*/false) ? TEXT("saved") : TEXT("NOT saved"));
	return FString::Join(Lines, TEXT("\n"));
}

FString WoRTestSet::GetFingerprint(const UWoRTestSet &Set)
{
	FString Values;
	for (TFieldIterator<FProperty> It(UWoRTestSet::StaticClass()); It; ++It)
	{
		Values += It->GetName() + TEXT("=");
		It->ExportTextItem_InContainer(Values, &Set, nullptr, nullptr, PPF_None);
		Values += TEXT(";");
	}
	return FMD5::HashAnsiString(*Values);
}

bool WoRTestSet::ApplyIfChanged(UWorld *World)
{
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	USaveSubsystem *Save = GameInstance ? GameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
	const UTrialRunSubsystem *TrialRun = GameInstance ? GameInstance->GetSubsystem<UTrialRunSubsystem>() : nullptr;
	// A handed-over host copy is the old host's save, not this player's: never dressed here.
	if (!Save || !Save->HasSave() || Save->IsPlayingHostCopy() || !TrialRun || !TrialRun->IsHubWorld(World) || TrialRun->IsRunActive() ||
		World->GetNetMode() == NM_Client)
	{
		return false;
	}
	const FString Fingerprint = GetFingerprint(*GetDefault<UWoRTestSet>());
	if (Save->GetAppliedTestSet() == Fingerprint)
	{
		return false;
	}
	const FString Report = Apply(World);
	const bool bApplied = Save->GetAppliedTestSet() == Fingerprint;
	const int32 Skipped = WoRTestSet::FindUnresolvedNames(*GetDefault<UWoRTestSet>()).Num();
	UE_LOG(LogWoR, Display, TEXT("[TestSet] The list changed since this save last had it: %s"),
		   bApplied ? *FString::Printf(TEXT("applied, %d name(s) not found and skipped (wor.Debug.PrintTestSet lists them; wor.Debug.TestSet resets it again)"), Skipped)
					: *FString::Printf(TEXT("not applied: %s"), *Report));
	UE_LOG(LogWoR, Verbose, TEXT("[TestSet] %s"), *Report);
	return bApplied;
}

FString WoRTestSet::GetTestSetString(const UWoRTestSet &Set)
{
	const auto Join = [](const TArray<FName> &Names)
	{
		TArray<FString> Out;
		for (const FName Name : Names)
		{
			Out.Add(Name.ToString());
		}
		return Out.IsEmpty() ? FString(TEXT("none")) : FString::Join(Out, TEXT(", "));
	};
	TArray<FString> Items;
	for (const FWoRTestSetItem &Item : Set.Items)
	{
		Items.Add(FString::Printf(TEXT("%s x%d"), *CrystalName(Item.Crystal), Item.Count));
	}
	const TArray<FString> Missing = FindUnresolvedNames(Set);
	return FString::Printf(TEXT("[TestSet] gear tier %s, skills %s\n  weapons: %s\n  adapters: %s\n  evolutions: %s\n  abilities: %s\n  spells: %s\n  items: %s\n"
								"  Generic: %s primary; %s + %s with %s and %s; %s with %s\n  not found: %s"),
						   *UEnum::GetValueAsString(Set.GearTier), *UEnum::GetValueAsString(TEST_SET_SKILL_TIER), *Join(Set.Weapons), *Join(Set.Adapters),
						   *Join(Set.Evolutions), *Join(Set.Abilities), *Join(Set.Spells), Items.IsEmpty() ? TEXT("none") : *FString::Join(Items, TEXT(", ")),
						   *Set.GenericEvolution.ToString(), *Set.GenericWeapon.ToString(), *Set.GenericOffHand.ToString(), *CrystalName(Set.GenericWeaponCrystal),
						   *CrystalName(Set.GenericWeaponStone), *Set.GenericAdapter.ToString(),
						   *CrystalName(Set.GenericAdapterCrystal), Missing.IsEmpty() ? TEXT("none") : *FString::Join(Missing, TEXT(", ")));
}
