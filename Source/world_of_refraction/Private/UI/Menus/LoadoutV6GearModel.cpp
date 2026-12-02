#include "UI/Menus/LoadoutV6GearModel.h"

#include "Character/CharacterDataComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/CrystalDescription.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/GearGive.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Pool/PoolSubsystem.h"
#include "UI/Menus/LoadoutV2InventoryModel.h"
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV6Gear"

namespace LoadoutV6GearBuild
{
	bool IsAugment(ELoadoutV6GearSlot Slot)
	{
		return Slot == ELoadoutV6GearSlot::Augment1 || Slot == ELoadoutV6GearSlot::Augment2;
	}

	int32 GetSocket(ELoadoutV6GearSlot Slot)
	{
		return Slot == ELoadoutV6GearSlot::Augment1 ? LoadoutScreenSockets::CRYSTAL : LoadoutScreenSockets::STONE;
	}

	FText WeaponName(const FWeaponInventoryEntry &Weapon)
	{
		return Weapon.Weapon ? FText::FromString(Weapon.Weapon->GetDisplayName()) : FText::GetEmpty();
	}

	FText CellsLine(int32 Cells, int32 Budget)
	{
		return FText::Format(LOCTEXT("CellsAfter", "Cells after: {0} of {1}"), FText::AsNumber(Cells), FText::AsNumber(Budget));
	}

	void SetWeapon(FLoadoutV6GearTile &Tile, const FWeaponInventoryEntry &Weapon)
	{
		Tile.Name = WeaponName(Weapon);
		Tile.Icon.Kind = EWoRIconKind::WeaponType;
		Tile.Icon.WeaponType = Weapon.Weapon->WeaponType;
		Tile.Icon.Name = WoRGameNames::GetWeaponTypeName(Weapon.Weapon->WeaponType);
		Tile.bHasTier = true;
		Tile.Tier = Weapon.Tier;
	}

	void SetAdapter(FLoadoutV6GearTile &Tile, const FRingInventoryEntry &Adapter)
	{
		Tile.Name = WoRGameNames::GetAdapterName(Adapter.Ring, Adapter.AttachedItem);
		Tile.Icon = WoRLoadoutV2::MakeAdapterIcon(Adapter);
		Tile.bHasTier = true;
		Tile.Tier = Adapter.Tier;
	}

	void SetAttachment(FLoadoutV6GearTile &Tile, const FRuntimeAttachedItem &Item)
	{
		Tile.Icon = WoRLoadoutV2::MakeSocketIcon(Item);
		Tile.FallbackIcon = Item.IsEmpty() ? FWoRIcon() : WoRIcons::MakeItemEffectIcon(Item.Crystal.Id);
		Tile.bHasTier = WoRLoadoutV2::GetAttachmentTier(Item, Tile.Tier);
	}

	// S-58 3c: an evolution instance stacks with the same evolution at the same tier; a crystal or stone is already one tile per kind and tier
	FString GetEvolutionKey(const FRuntimeAttachedItem &Item)
	{
		return Item.IsEvolution() ? FString::Printf(TEXT("V|%s|%d"), *GetPathNameSafe(Item.Evolution.Item), static_cast<int32>(Item.Evolution.Tier)) : FString();
	}

	// D-230, as v2's StackPieceLines: identical pieces with the same line and lock share one tile
	void Stack(TArray<FLoadoutV6GearTile> &Tiles, int32 First, ELoadoutV6GearSlot Slot)
	{
		TArray<FString> Keys;
		for (int32 Index = First; Index < Tiles.Num(); ++Index)
		{
			const FLoadoutV6GearTile &Tile = Tiles[Index];
			const FString Key = Tile.bSet								 ? FString()
								: IsAugment(Slot)						 ? GetEvolutionKey(Tile.Socket.Attachment)
								: Slot == ELoadoutV6GearSlot::Adapter  ? WoRLoadoutV2::GetStackKey(Tile.Draft.Adapter)
								: Slot == ELoadoutV6GearSlot::OffHand  ? WoRLoadoutV2::GetStackKey(Tile.Draft.OffHand)
																		 : WoRLoadoutV2::GetStackKey(Tile.Draft.MainHand);
			Keys.Add(Key.IsEmpty() ? Key : Key + TEXT("|") + Tile.Refusal.ToString() + TEXT("|") + Tile.Line.ToString());
		}
		TArray<FLoadoutV6GearTile> Stacked(Tiles.GetData(), First);
		for (const FLoadoutV2Stack &Each : WoRLoadoutV2::GroupStacks(Keys))
		{
			FLoadoutV6GearTile &Tile = Stacked.Add_GetRef(Tiles[First + Each.First]);
			// an unstacked tile keeps its own count (a crystal's carried number)
			Tile.Count = Each.Count > 1 ? Each.Count : Tile.Count;
		}
		Tiles = MoveTemp(Stacked);
	}

	// the draft with the tile's socket piece in, as v2's BuildLoadoutWithPick
	FLoadoutV2Draft WithSocket(const FCombatLoadout &Active, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot, const FLoadoutV6GearTile &Tile)
	{
		FLoadoutV2Draft Changed = WoRLoadoutV2::DraftFromEntry(Active, Entry);
		(Slot == ELoadoutV6GearSlot::Augment1 ? Changed.Socket1 : Changed.Socket2) = Tile.Socket.Attachment;
		return Changed;
	}
}

FText WoRLoadoutV6Gear::GetSlotName(ELoadoutV6GearSlot Slot)
{
	switch (Slot)
	{
	case ELoadoutV6GearSlot::MainHand:
		return LOCTEXT("SlotMainHand", "Main hand");
	case ELoadoutV6GearSlot::OffHand:
		return LOCTEXT("SlotOffHand", "Off hand");
	case ELoadoutV6GearSlot::Adapter:
		return LOCTEXT("SlotAdapter", "Adapter");
	case ELoadoutV6GearSlot::Augment1:
	case ELoadoutV6GearSlot::Augment2:
	default:
		return LOCTEXT("SlotAugment", "Augment");
	}
}

TArray<FLoadoutV6GearTab> WoRLoadoutV6Gear::BuildTabs(const FCombatLoadout &Loadout, const FLoadoutV2Entry &Entry)
{
	TArray<FLoadoutV6GearTab> Tabs;
	if (Entry.Kind == ELoadoutV2EntryKind::Evolution)
	{
		// TODO: S-58: the evolution line's gear view; v2's entry window until then
		return Tabs;
	}
	const FLoadoutV2Draft Draft = WoRLoadoutV2::DraftFromEntry(Loadout, Entry);
	const auto Add = [&Tabs](ELoadoutV6GearSlot Slot, bool bEmpty) { Tabs.Add({Slot, GetSlotName(Slot), bEmpty}); };
	const bool bWeapon = Entry.Kind == ELoadoutV2EntryKind::Weapon;
	if (bWeapon)
	{
		Add(ELoadoutV6GearSlot::MainHand, !Draft.MainHand.IsValid());
		Add(ELoadoutV6GearSlot::OffHand, !Draft.OffHand.IsValid());
	}
	else
	{
		Add(ELoadoutV6GearSlot::Adapter, !Draft.Adapter.IsValid());
	}
	// as v2's GetDraftSlots: the sockets once the piece is in
	if (bWeapon ? Draft.MainHand.PersistentID.IsValid() : Draft.Adapter.PersistentID.IsValid())
	{
		Add(ELoadoutV6GearSlot::Augment1, Draft.Socket1.IsEmpty());
		Add(ELoadoutV6GearSlot::Augment2, Draft.Socket2.IsEmpty());
	}
	return Tabs;
}

TArray<FLoadoutV6GearTile> WoRLoadoutV6Gear::BuildPieceTiles(const FCombatLoadout &Active, ECharacterClass Class, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot,
															  const TArray<FWeaponInventoryEntry> &Weapons, const TArray<FRingInventoryEntry> &Adapters,
															  const UPoolSubsystem *Pool, const ULoadoutComponent *Rules)
{
	using namespace LoadoutV6GearBuild;
	TArray<FLoadoutV6GearTile> Tiles;
	const FLoadoutV2Draft Current = WoRLoadoutV2::DraftFromEntry(Active, Entry);
	const int32 Budget = WoRLoadoutV2::BuildWeaponsPage(Active, Class).CellsBudget;
	// as v2's BuildItems: the entry's own check, then the loadout's findings
	const auto Check = [&Active, Class, &Entry, Rules](const FLoadoutV2Draft &Changed, int32 &OutCells)
	{
		FText Refusal = WoRLoadoutV2::CheckEntryEdit(Active, Class, Entry, Changed, OutCells);
		if (!Refusal.IsEmpty() || !Rules)
		{
			return Refusal;
		}
		FCombatLoadout After = Active;
		return WoRLoadoutV2::ReplaceEntry(After, Class, Entry, Changed, Refusal) ? Rules->FindNewFinding(Active, After) : Refusal;
	};
	const auto IsElsewhere = [&Active, &Current](const FGuid &ID)
	{
		if (!ID.IsValid() || ID == Current.MainHand.PersistentID || ID == Current.OffHand.PersistentID || ID == Current.Adapter.PersistentID)
		{
			return false;
		}
		FCombatLoadout Probe = Active;
		return UInventoryComponent::StripFromLoadout(Probe, ID);
	};
	const FText InOtherEntry = LOCTEXT("RefuseInOtherEntry", "In another entry.");

	if (Slot == ELoadoutV6GearSlot::Adapter)
	{
		if (Current.Adapter.Ring)
		{
			FLoadoutV6GearTile &Equipped = Tiles.AddDefaulted_GetRef();
			Equipped.bEquipped = true;
			Equipped.Draft = Current;
			SetAdapter(Equipped, Current.Adapter);
			Equipped.Name = WoRGameNames::GetAdapterName(Current.Adapter.Ring, Current.Socket1);
		}
		const int32 First = Tiles.Num();
		for (const FRingInventoryEntry &Owned : Adapters)
		{
			if (!Owned.Ring || Owned.PersistentID == Current.Adapter.PersistentID)
			{
				continue;
			}
			FLoadoutV6GearTile &Tile = Tiles.AddDefaulted_GetRef();
			SetAdapter(Tile, Owned);
			Tile.Draft = Current;
			Tile.Draft.Adapter = Owned;
			Tile.Draft.Socket1 = Owned.AttachedItem;
			Tile.Draft.Socket2 = Owned.StoneSocket;
			int32 Cells = 0;
			const FText Refusal = Check(Tile.Draft, Cells);
			Tile.Line = CellsLine(Cells, Budget);
			Tile.Refusal = IsElsewhere(Owned.PersistentID) ? InOtherEntry : Refusal;
		}
		Stack(Tiles, First, Slot);
		return Tiles;
	}
	if (Slot != ELoadoutV6GearSlot::MainHand && Slot != ELoadoutV6GearSlot::OffHand)
	{
		return Tiles;
	}
	const bool bMain = Slot == ELoadoutV6GearSlot::MainHand;
	const FWeaponInventoryEntry &InSlot = bMain ? Current.MainHand : Current.OffHand;
	if (InSlot.IsValid() && InSlot.Weapon)
	{
		FLoadoutV6GearTile &Equipped = Tiles.AddDefaulted_GetRef();
		Equipped.bEquipped = true;
		Equipped.Draft = Current;
		SetWeapon(Equipped, InSlot);
	}
	const int32 First = Tiles.Num();
	const TArray<FLoadoutV2OffHandChoice> OffHands = bMain ? TArray<FLoadoutV2OffHandChoice>() : WoRLoadoutV2::BuildOffHandChoices(Current.MainHand, Weapons, Class);
	const auto FindOwned = [&Weapons](const FGuid &ID) { return Weapons.FindByPredicate([&ID](const FWeaponInventoryEntry &Each) { return Each.PersistentID == ID; }); };
	// Q-655: a set goes in whole, as one tile
	for (const FWeaponInventoryEntry &Owned : Weapons)
	{
		const FWeaponInventoryEntry *SetOffHand = bMain && Pool && Pool->IsSetMainHand(Owned.PersistentID) ? FindOwned(Pool->GetSetPartner(Owned.PersistentID)) : nullptr;
		if (!SetOffHand || !Owned.Weapon || IsElsewhere(Owned.PersistentID) || IsElsewhere(SetOffHand->PersistentID))
		{
			continue;
		}
		FLoadoutV6GearTile &Tile = Tiles.AddDefaulted_GetRef();
		SetWeapon(Tile, Owned);
		Tile.Name = FText::Format(LOCTEXT("SetTileName", "{0} + {1}"), WeaponName(Owned), WeaponName(*SetOffHand));
		Tile.bSet = true;
		Tile.Draft = Current;
		WoRLoadoutV2::SetMainHand(Tile.Draft, Owned);
		Tile.Draft.OffHand = *SetOffHand;
		int32 Cells = 0;
		Tile.Refusal = Check(Tile.Draft, Cells);
		Tile.Line = CellsLine(Cells, Budget);
	}
	for (const FWeaponInventoryEntry &Owned : Weapons)
	{
		if (!Owned.Weapon || (InSlot.IsValid() && Owned.PersistentID == InSlot.PersistentID) ||
			Owned.PersistentID == (bMain ? Current.OffHand : Current.MainHand).PersistentID)
		{
			continue;
		}
		if (const FGuid Partner = Pool ? Pool->GetSetPartner(Owned.PersistentID) : FGuid();
			Partner.IsValid() && FindOwned(Partner) && !IsElsewhere(Owned.PersistentID) && !IsElsewhere(Partner))
		{
			continue;
		}
		FLoadoutV6GearTile &Tile = Tiles.AddDefaulted_GetRef();
		SetWeapon(Tile, Owned);
		Tile.Draft = Current;
		bool bOffHandComesOff = false;
		if (bMain)
		{
			bOffHandComesOff = WoRLoadoutV2::SetMainHand(Tile.Draft, Owned);
		}
		else
		{
			Tile.Draft.OffHand = Owned;
		}
		int32 Cells = 0;
		const FText Refusal = Check(Tile.Draft, Cells);
		Tile.Line = bOffHandComesOff ? FText::Format(LOCTEXT("LineOffHandOff", "{0} · the off hand comes off"), CellsLine(Cells, Budget)) : CellsLine(Cells, Budget);
		const FLoadoutV2OffHandChoice *Pair = OffHands.FindByPredicate([&Owned](const FLoadoutV2OffHandChoice &Each) { return Each.Weapon.PersistentID == Owned.PersistentID; });
		Tile.Refusal = IsElsewhere(Owned.PersistentID)		? InOtherEntry
					   : Pair && !Pair->Refusal.IsEmpty() ? Pair->Refusal
														  : Refusal;
	}
	Stack(Tiles, First, Slot);
	return Tiles;
}

bool WoRLoadoutV6Gear::FindScreenRow(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, FLoadoutScreenRow &OutRow)
{
	// as v2's FindScreenRow
	if (Entry.Kind == ELoadoutV2EntryKind::Evolution)
	{
		return false;
	}
	const FLoadoutScreenPage GearPage = WoRLoadoutScreen::BuildGearPage(World, Member);
	const ELoadoutScreenRowKind Kind = Entry.Kind == ELoadoutV2EntryKind::Adapter ? ELoadoutScreenRowKind::Adapter : ELoadoutScreenRowKind::Weapon;
	const ELoadoutScreenPlace Place = Entry.Place == ELoadoutV2Place::Secondary ? ELoadoutScreenPlace::Secondary
									  : Entry.Place == ELoadoutV2Place::Adapter ? ELoadoutScreenPlace::Adapter
																				 : ELoadoutScreenPlace::Primary;
	const FLoadoutScreenRow *Found = GearPage.Rows.FindByPredicate([&Entry, Kind, Place](const FLoadoutScreenRow &Row)
																	{ return Row.Kind == Kind && Row.Place == Place && (Place != ELoadoutScreenPlace::Adapter || Row.AdapterIndex == Entry.AdapterIndex); });
	if (Found)
	{
		OutRow = *Found;
	}
	return Found != nullptr;
}

TArray<FLoadoutV6GearTile> WoRLoadoutV6Gear::BuildTiles(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot)
{
	using namespace LoadoutV6GearBuild;
	UInventoryComponent *Inventory = nullptr;
	const ULoadoutComponent *Rules = WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory);
	if (!Rules || !Inventory)
	{
		return {};
	}
	const FCombatLoadout &Active = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
	if (!IsAugment(Slot))
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		return BuildPieceTiles(Active, Member.Class, Entry, Slot, Inventory->Weapons, Inventory->Rings, GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr, Rules);
	}
	TArray<FLoadoutV6GearTile> Tiles;
	FLoadoutScreenRow Row;
	const int32 Socket = GetSocket(Slot);
	if (!FindScreenRow(World, Member, Entry, Row) || !Row.Sockets.IsValidIndex(Socket))
	{
		return Tiles;
	}
	const int32 Budget = WoRLoadoutV2::BuildWeaponsPage(Active, Member.Class).CellsBudget;
	if (!Row.Sockets[Socket].bEmpty)
	{
		const FLoadoutV2Draft Current = WoRLoadoutV2::DraftFromEntry(Active, Entry);
		FLoadoutV6GearTile &Equipped = Tiles.AddDefaulted_GetRef();
		Equipped.bEquipped = true;
		Equipped.Name = Row.Sockets[Socket].Name;
		Equipped.Line = Row.Sockets[Socket].Label;
		Equipped.Socket.Attachment = Socket == LoadoutScreenSockets::CRYSTAL ? Current.Socket1 : Current.Socket2;
		SetAttachment(Equipped, Equipped.Socket.Attachment);
	}
	// TODO: S-58: D-231's Restore line and taking a piece out (v2's options do both until the item picker, step 5)
	const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
	const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
	const int32 First = Tiles.Num();
	for (const FLoadoutScreenChoice &Choice : WoRLoadoutScreen::BuildSocketChoices(World, Member, Row, Socket))
	{
		FLoadoutV6GearTile &Tile = Tiles.AddDefaulted_GetRef();
		Tile.Socket = Choice;
		Tile.Name = Choice.Row.Name;
		Tile.Line = CellsLine(Choice.NewSpent, Budget);
		Tile.Refusal = Choice.Refusal;
		SetAttachment(Tile, Choice.Attachment);
		// S-58 3c: a crystal or stone tile shows how many are carried, as the Items list does ("Garnet x7")
		Tile.Count = Choice.Attachment.IsEvolution() || !Pool ? 1 : FMath::Max(1, Pool->GetCarriedItems(WoRGive::GetPouchKey(World, Member.Key)).FindRef(Choice.Crystal));
	}
	Stack(Tiles, First, Slot);
	return Tiles;
}

FText WoRLoadoutV6Gear::GetSwapWarning(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot,
										const FLoadoutV6GearTile &Tile)
{
	FLoadoutScreenRow Row;
	if (!LoadoutV6GearBuild::IsAugment(Slot) || Tile.bEquipped || !FindScreenRow(World, Member, Entry, Row))
	{
		return FText::GetEmpty();
	}
	return WoRLoadoutScreen::GetSwapSocketWarning(Row, LoadoutV6GearBuild::GetSocket(Slot), Tile.Socket);
}

FText WoRLoadoutV6Gear::Equip(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot, const FLoadoutV6GearTile &Tile)
{
	if (Tile.IsLocked())
	{
		return Tile.Refusal;
	}
	if (Tile.bEquipped)
	{
		return FText::GetEmpty();
	}
	if (LoadoutV6GearBuild::IsAugment(Slot))
	{
		FLoadoutScreenRow Row;
		return FindScreenRow(World, Member, Entry, Row) ? WoRLoadoutScreen::ApplySocketChoice(World, Member, Row, LoadoutV6GearBuild::GetSocket(Slot), Tile.Socket)
														: LOCTEXT("RefuseNoRow", "This entry has no sockets.");
	}
	UInventoryComponent *Inventory = nullptr;
	ULoadoutComponent *Loadout = WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory);
	if (!Loadout || !Inventory)
	{
		return FText::Format(LOCTEXT("MemberNotHere", "{0} isn't here."), Member.Name);
	}
	// as v2's ApplyWindowDraft
	bool bApplied = false;
	FText ApplyRefusal;
	FText Refusal;
	const bool bDone = Loadout->TryChangeGear(Inventory->ActiveLoadoutIndex, [&](FCombatLoadout &Changed)
											  { bApplied = WoRLoadoutV2::ReplaceEntry(Changed, Member.Class, Entry, Tile.Draft, ApplyRefusal); },
											  Refusal);
	return !bDone ? Refusal : !bApplied ? ApplyRefusal : FText::GetEmpty();
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV6Gear::BuildTileDetails(const FLoadoutV6GearTile &Tile, ELoadoutV6GearSlot Slot)
{
	// S-58 3c: 2_gear.png's blurb, the piece's own text, so a piece with no numbers (a stone, an unfilled asset) never shows a bare panel
	const auto WithText = [](TArray<FLoadoutV2DetailLine> Lines, const FText &Text)
	{
		if (!Lines.IsEmpty() && !Text.IsEmpty())
		{
			Lines.Add(WoRLoadoutV2::MakeNoteLine(Text));
		}
		return Lines;
	};
	const auto PieceText = [](const UEquipmentDataBase *Piece) { return Piece ? FText::FromString(Piece->Description) : FText::GetEmpty(); };
	const FRuntimeAttachedItem &Socket = Tile.Socket.Attachment;
	switch (Slot)
	{
	case ELoadoutV6GearSlot::MainHand:
		return WithText(WoRLoadoutV2::BuildWeaponPickDetails(Tile.Draft.MainHand, false), PieceText(Tile.Draft.MainHand.Weapon));
	case ELoadoutV6GearSlot::OffHand:
		return WithText(WoRLoadoutV2::BuildWeaponPickDetails(Tile.Draft.OffHand, false), PieceText(Tile.Draft.OffHand.Weapon));
	case ELoadoutV6GearSlot::Adapter:
		return WithText(WoRLoadoutV2::BuildAdapterDetails(Tile.Draft.Adapter, false), PieceText(Tile.Draft.Adapter.Ring));
	case ELoadoutV6GearSlot::Augment1:
	case ELoadoutV6GearSlot::Augment2:
	default:
		return WithText(WoRLoadoutV2::BuildAttachmentDetails(Socket, false),
						Socket.IsEmpty() || Socket.IsEvolution() ? FText::GetEmpty() : CrystalDescription::GetItemEffectText(Socket.Crystal.Id));
	}
}

TArray<FCharacterSheetChange> WoRLoadoutV6Gear::BuildStatChanges(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV2Entry &Entry, ELoadoutV6GearSlot Slot,
																 const FLoadoutV6GearTile &Tile)
{
	UInventoryComponent *Inventory = nullptr;
	if (Tile.bEquipped || !WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory) || !Inventory)
	{
		return {};
	}
	AActor *Owner = Inventory->GetOwner();
	const UCharacterDataComponent *Character = Owner ? Owner->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	FCombatLoadout &Live = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
	FCombatLoadout After = Live;
	FText Refusal;
	const FLoadoutV2Draft Changed = LoadoutV6GearBuild::IsAugment(Slot) ? LoadoutV6GearBuild::WithSocket(Live, Entry, Slot, Tile) : Tile.Draft;
	if (!Character || !WoRLoadoutV2::ReplaceEntry(After, Member.Class, Entry, Changed, Refusal))
	{
		return {};
	}
	int32 ScopeLines = 0;
	const TArray<FCharacterSheetPillar> BeforePillars = WoRCharacterSheet::BuildPillars(*Character);
	const TArray<FCharacterSheetResistance> BeforeLines = WoRCharacterSheet::BuildResistances(Owner, ScopeLines);
	// shortcut: as v2's GetLitStatChanges, the stats read the active loadout live, so the changed one sits in its place for the read and goes back at once
	Swap(Live, After);
	const TArray<FCharacterSheetPillar> AfterPillars = WoRCharacterSheet::BuildPillars(*Character);
	const TArray<FCharacterSheetResistance> AfterLines = WoRCharacterSheet::BuildResistances(Owner, ScopeLines);
	Swap(Live, After);
	return WoRCharacterSheet::CompareSheets(BeforePillars, AfterPillars, BeforeLines, AfterLines);
}

FString WoRLoadoutV6Gear::GetTilesString(const TArray<FLoadoutV6GearTab> &Tabs, int32 Tab, const TArray<FLoadoutV6GearTile> &Tiles)
{
	TArray<FString> TabNames;
	for (int32 Index = 0; Index < Tabs.Num(); ++Index)
	{
		const FString Name = Tabs[Index].Label.ToString() + (Tabs[Index].bEmpty ? TEXT(" (empty)") : TEXT(""));
		TabNames.Add(Index == Tab ? TEXT("[") + Name + TEXT("]") : Name);
	}
	FString Out = FString::Join(TabNames, TEXT(" · "));
	for (const FLoadoutV6GearTile &Tile : Tiles)
	{
		Out += FString::Printf(TEXT("\n  %s%s x%d  %s%s"), Tile.bEquipped ? TEXT("✓ ") : TEXT(""), *Tile.Name.ToString(), Tile.Count, *Tile.Line.ToString(),
							   Tile.IsLocked() ? *(TEXT("  locked: ") + Tile.Refusal.ToString()) : TEXT(""));
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
