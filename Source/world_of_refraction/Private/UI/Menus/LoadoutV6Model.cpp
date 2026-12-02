#include "UI/Menus/LoadoutV6Model.h"

#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/GearGive.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/FLoadoutSlot.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/SpellPoolConstants.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/SpellData.h"
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV6"

namespace LoadoutV6Build
{
	void AddPiece(FLoadoutV6SetView &View, const FText &Place, const FText &Name)
	{
		FLoadoutV6SetPiece &Piece = View.Pieces.AddDefaulted_GetRef();
		Piece.Place = Place;
		Piece.bEmpty = Name.IsEmpty();
		Piece.Name = Piece.bEmpty ? LOCTEXT("PieceEmpty", "Empty") : Name;
	}

	void AddSockets(FLoadoutV6SetView &View, const FLoadoutV2Draft &Draft)
	{
		AddPiece(View, LOCTEXT("PlaceAugment", "Augment"), WoRLoadoutV2::GetAttachmentName(Draft.Socket1));
		AddPiece(View, LOCTEXT("PlaceAugment", "Augment"), WoRLoadoutV2::GetAttachmentName(Draft.Socket2));
	}

	FText MakeTabLabel(const FText &Name, int32 Used, int32 Room)
	{
		return FText::Format(LOCTEXT("SkillTabLabel", "{0} {1}/{2}"), Name, Used, Room);
	}

	int32 CountGenericSpells(const TArray<USpellData *> &Spells)
	{
		TSet<const USpellData *> Generic;
		for (const USpellData *Spell : Spells)
		{
			if (Spell && Spell->Element == ESpellElement::Generic)
			{
				Generic.Add(Spell);
			}
		}
		return Generic.Num();
	}

	// the crystal socket's element; None for an empty socket or a stone
	ESpellElement GetSocketElement(const FLoadoutV2Entry &Entry)
	{
		return Entry.Kind != ELoadoutV2EntryKind::Evolution && !Entry.SocketBadges.IsEmpty() && Entry.SocketBadges[0].Kind == ELoadoutV2IconKind::Element
				   ? Entry.SocketBadges[0].Element
				   : ESpellElement::None;
	}

	// a weapon's held type ("Sword", "Dual blade"), "Adapter" for a ring, an evolution's own type line
	FText GetEntryTypeWord(const FLoadoutV2Entry &Entry)
	{
		// an evolution's crystal and tier are on its CrystalLine; its TypeLine names them again (S-58 5b PIE)
		return Entry.Kind == ELoadoutV2EntryKind::Weapon	? Entry.TypeIcon.Name
			   : Entry.Kind == ELoadoutV2EntryKind::Adapter ? WoRGameNames::GetAdapterWord()
															: LOCTEXT("EntryEvolutionWord", "Evolution");
	}

	// Each spell once, as GetBDCastPool adds them (AddUnique)
	int32 CountSpells(const TArray<USpellData *> &Spells)
	{
		TSet<const USpellData *> Unique(Spells);
		Unique.Remove(nullptr);
		return Unique.Num();
	}
}

FLoadoutV6MemberPages WoRLoadoutV6::BuildMemberPages(UWorld *World, const FLoadoutScreenMember &Member)
{
	FLoadoutV6MemberPages Pages;
	UInventoryComponent *Inventory = nullptr;
	const ULoadoutComponent *LoadoutComp = WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory);
	if (!LoadoutComp || !Inventory || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
	{
		return Pages;
	}
	Pages.bFound = true;
	Pages.Loadout = Inventory->SavedLoadouts[Inventory->ActiveLoadoutIndex];
	Pages.Class = Member.Class;
	const UCharacterDataComponent *Character = Inventory->GetOwner()->FindComponentByClass<UCharacterDataComponent>();
	Pages.bBrokenDarkness = Character && Character->IsBrokenDarkness();
	// as ULoadoutV2ScreenWidget::RefreshData: the innate element (D-250) and the member's pouch
	Pages.Weapons = WoRLoadoutV2::BuildWeaponsPage(Pages.Loadout, Pages.Class);
	if (const UCharacterData *Data = Character ? Character->CharacterData : nullptr; Data && Data->HasInnateElement())
	{
		Pages.Weapons.bHasInnate = true;
		Pages.Weapons.InnateElement = Data->GetElement();
	}
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	if (const UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr)
	{
		const FName PouchKey = WoRGive::GetPouchKey(World, Member.Key);
		WoRLoadoutV2::AddFightItems(Pages.Weapons, Pool->GetFightItems(PouchKey), Pool->GetCarriedItems(PouchKey), Pool->GetItemSlotCount(PouchKey));
	}
	Pages.Skills = WoRLoadoutV2Skills::Build(WoRLoadoutSkills::BuildSkillsPage(World, Member), Pages.Weapons);
	return Pages;
}

TArray<FInventoryScreenTile> WoRLoadoutV6::BuildItemTiles(UWorld *World, FName MemberKey)
{
	const UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	const UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	if (!Pool)
	{
		return {};
	}
	// the inventory screen's pouch page (its ticks, facts and notes), less what has no use in a fight
	TArray<FInventoryScreenTile> Tiles = WoRInventoryScreen::BuildPage(World, MemberKey, EInventoryScreenTab::Pouch).Tiles;
	Tiles.RemoveAll([](const FInventoryScreenTile &Tile) { return !Tile.IsStack() || !UPoolSubsystem::CanBeFightItem(Tile.Row.Item); });
	const TArray<FCrystalId> &Picked = Pool->GetFightItems(WoRGive::GetPouchKey(World, MemberKey));
	const auto PickOrder = [&Picked](const FInventoryScreenTile &Tile)
	{
		const int32 At = Picked.IndexOfByKey(Tile.Row.Item);
		return At == INDEX_NONE ? Picked.Num() : At;
	};
	Tiles.StableSort([&PickOrder](const FInventoryScreenTile &A, const FInventoryScreenTile &B) { return PickOrder(A) < PickOrder(B); });
	return Tiles;
}

FText WoRLoadoutV6::GetSkillsChip(const FLoadoutV2SkillsPage &Skills, int32 WeaponEntry)
{
	const int32 Entry = WoRLoadoutV2Skills::FindEntryFor(Skills, WeaponEntry);
	if (!Skills.Entries.IsValidIndex(Entry) || Skills.Entries[Entry].Total <= 0)
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("SkillsChip", "Skills {0}/{1}"), Skills.Entries[Entry].Filled, Skills.Entries[Entry].Total);
}

FText WoRLoadoutV6::GetItemsLine(const FLoadoutV2WeaponsPage &Weapons)
{
	return FText::Format(LOCTEXT("ItemsLine", "Items · {0} of {1}"), Weapons.Items.Num(), Weapons.ItemSlots);
}

bool WoRLoadoutV6::IsInHand(const FLoadoutV2WeaponsPage &Weapons, int32 WeaponEntry)
{
	const FLoadoutV2Entry *Entry = Weapons.Entries.IsValidIndex(WeaponEntry) ? &Weapons.Entries[WeaponEntry] : nullptr;
	if (!Entry || Entry->Kind != ELoadoutV2EntryKind::Weapon)
	{
		return false;
	}
	// v2 marks active only with two weapon entries (LoadoutV2Model.cpp BuildWeaponsPage)
	return Entry->bActive || !Weapons.Entries.ContainsByPredicate([](const FLoadoutV2Entry &Each) { return Each.bActive; });
}

int32 WoRLoadoutV6::GetEntryCells(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2Entry &Entry)
{
	switch (Entry.Kind)
	{
	case ELoadoutV2EntryKind::Evolution:
		return LoadoutConstants::EVOLUTION_PRIMARY_SLOT_COST;
	case ELoadoutV2EntryKind::Adapter:
	{
		const FRingLoadoutEntry *Ring = Entry.Place == ELoadoutV2Place::Primary				  ? &Loadout.PrimaryRing
										: Loadout.RingLoadout.IsValidIndex(Entry.AdapterIndex) ? &Loadout.RingLoadout[Entry.AdapterIndex]
																							   : nullptr;
		return Ring ? FLoadoutRules::SlotCost(FLoadoutSlot::FromRingLoadoutEntry(*Ring), Class) : 0;
	}
	case ELoadoutV2EntryKind::Weapon:
	default:
		return FLoadoutRules::SlotCost(FLoadoutSlot::FromWeaponLoadoutEntry(Entry.Place == ELoadoutV2Place::Secondary ? Loadout.SecondaryWeapon : Loadout.PrimaryWeapon), Class);
	}
}

TArray<FLoadoutV6Row> WoRLoadoutV6::BuildOverviewRows(const FLoadoutV2WeaponsPage &Weapons, const FLoadoutV2SkillsPage &Skills)
{
	using namespace LoadoutV6Build;
	TArray<FLoadoutV6Row> Rows;
	FLoadoutV6Row &Gear = Rows.AddDefaulted_GetRef();
	Gear.Kind = ELoadoutV6RowKind::GearHeader;
	Gear.Name = LOCTEXT("GearHeader", "Gear");
	Gear.Line = FText::Format(LOCTEXT("GearCells", "Cells {0}/{1}"), Weapons.CellsUsed, Weapons.CellsBudget);
	// 1_overview.png: the cells as diamonds, filled for the used ones (glyphs only, no words, so a culture-invariant FText is right, D-061)
	FString Diamonds;
	for (int32 Cell = 0; Cell < Weapons.CellsBudget; ++Cell)
	{
		Diamonds += Cell < Weapons.CellsUsed ? TEXT("◆") : TEXT("◇");
	}
	// S-58 step 3 (2c PIE 28): the diamonds alone; the screen sets a small "Cells" label before them
	Gear.Chip = FText::AsCultureInvariant(Diamonds);
	for (int32 Index = 0; Index < Weapons.Entries.Num(); ++Index)
	{
		const FLoadoutV2Entry &Entry = Weapons.Entries[Index];
		FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
		Row.Kind = ELoadoutV6RowKind::Entry;
		Row.Index = Index;
		Row.Name = Entry.Name;
		Row.Icon = Entry.TypeIcon;
		// S-58 step 2c: "type · element · active", e.g. "Dual blade · Fire · active"
		const ESpellElement Element = GetSocketElement(Entry);
		const FText ElementName = Element == ESpellElement::None ? FText::GetEmpty() : WoRGameNames::GetElementName(Element);
		const FText Active = Entry.Kind != ELoadoutV2EntryKind::Weapon ? FText::GetEmpty()
							 : IsInHand(Weapons, Index)					? LOCTEXT("EntryActive", "active")
																		: LOCTEXT("EntryNotActive", "not active");
		TArray<FText> Parts;
		for (const FText &Part : {GetEntryTypeWord(Entry), ElementName, Entry.CrystalLine, Active})
		{
			if (!Part.IsEmpty())
			{
				Parts.Add(Part);
			}
		}
		Row.Line = FText::Join(LOCTEXT("LineSeparator", " · "), Parts);
		Row.Chip = GetSkillsChip(Skills, Index);
	}
	FLoadoutV6Row &AddGear = Rows.AddDefaulted_GetRef();
	AddGear.Kind = ELoadoutV6RowKind::AddGear;
	AddGear.Name = LOCTEXT("AddGear", "+ Add gear");
	AddGear.bDim = !Weapons.bCanAdd;
	FLoadoutV6Row &Items = Rows.AddDefaulted_GetRef();
	Items.Kind = ELoadoutV6RowKind::ItemsHeader;
	Items.Name = LOCTEXT("ItemsHeader", "Items");
	Items.Chip = FText::Format(LOCTEXT("ItemsHeaderChip", "{0} of {1}"), Weapons.Items.Num(), Weapons.ItemSlots);
	for (int32 Index = 0; Index < Weapons.Items.Num(); ++Index)
	{
		const FLoadoutV2ItemRow &Item = Weapons.Items[Index];
		FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
		Row.Kind = ELoadoutV6RowKind::Item;
		Row.Index = Index;
		// the count once, on the line (the v2 name carries it too)
		Row.Name = Item.PlainName.IsEmpty() ? Item.Name : Item.PlainName;
		Row.Icon = Item.Icon;
		Row.FallbackIcon = WoRIcons::MakeItemEffectIcon(Item.Piece.Crystal.Id);
		const FText Count = FText::Format(LOCTEXT("ItemCount", "x{0}"), Item.Count);
		const ECrystalType Type = Item.Piece.Crystal.Id.Type;
		const FText Kind = CrystalTypeHelpers::IsAugmentStoneType(Type) ? LOCTEXT("ItemKindStone", "Augment stone")
						   : CrystalTypeHelpers::IsGemType(Type)		   ? LOCTEXT("ItemKindCrystal", "Crystal")
																		   : FText::GetEmpty();
		Row.Line = Kind.IsEmpty() ? Count : FText::Format(LOCTEXT("ItemKindLine", "{0} · {1}"), Kind, Count);
	}
	FLoadoutV6Row &AddItem = Rows.AddDefaulted_GetRef();
	AddItem.Kind = ELoadoutV6RowKind::AddItem;
	AddItem.Name = LOCTEXT("AddItem", "+ Add item");
	AddItem.bDim = Weapons.Items.Num() >= Weapons.ItemSlots;
	return Rows;
}

namespace LoadoutV6Build
{
	ESpellElement GetInnateElement(const FLoadoutV6MemberPages &Pages)
	{
		return Pages.Weapons.bHasInnate ? Pages.Weapons.InnateElement : Pages.bBrokenDarkness ? ESpellElement::Darkness : ESpellElement::None;
	}
}

FText WoRLoadoutV6::GetInnateName(const FLoadoutV6MemberPages &Pages)
{
	// Crown, 2026-12-02: a Broken Darkness member's innate row reads "Innate: Broken" (its first tab is still Darkness)
	if (Pages.bBrokenDarkness)
	{
		return LOCTEXT("InnateRowBroken", "Innate: Broken");
	}
	const ESpellElement Element = LoadoutV6Build::GetInnateElement(Pages);
	return Element == ESpellElement::None ? LOCTEXT("InnateRowPlain", "Innate") : FText::Format(LOCTEXT("InnateRowName", "Innate: {0}"), WoRGameNames::GetElementName(Element));
}

int32 WoRLoadoutV6::GetInnatePoints(const FLoadoutV6MemberPages &Pages)
{
	return Pages.Loadout.GetSpellPointsUsed(Pages.Skills.Source.Discount, Pages.bBrokenDarkness);
}

FText WoRLoadoutV6::GetInnatePointsLine(const FLoadoutV6MemberPages &Pages)
{
	return FText::Format(LOCTEXT("InnatePointsLine", "Innate · {0} / {1} points"), GetInnatePoints(Pages), Pages.Skills.Source.MaxPoints);
}

TArray<FLoadoutV6Row> WoRLoadoutV6::BuildOverviewRows(const FLoadoutV6MemberPages &Pages)
{
	using namespace LoadoutV6Build;
	TArray<FLoadoutV6Row> Rows = BuildOverviewRows(Pages.Weapons, Pages.Skills);
	const TArray<FLoadoutV6SkillTab> Tabs = BuildSkillTabs(Pages.Loadout, Pages.Class, Pages.bBrokenDarkness);
	if (Tabs.IsEmpty())
	{
		return Rows;
	}
	int32 Used = 0;
	int32 Room = 0;
	for (const FLoadoutV6SkillTab &Tab : Tabs)
	{
		Used += Tab.Used;
		Room += Tab.Room;
	}
	const ESpellElement Element = GetInnateElement(Pages);
	FLoadoutV6Row Innate;
	Innate.Kind = ELoadoutV6RowKind::Innate;
	Innate.Name = GetInnateName(Pages);
	Innate.Line = FText::Format(LOCTEXT("InnateRowLine", "Refractions · {0} / {1} points"), GetInnatePoints(Pages), Pages.Skills.Source.MaxPoints);
	Innate.Chip = FText::Format(LOCTEXT("InnateRowChip", "Skills {0}/{1}"), Used, Room);
	Innate.Icon.Kind = ELoadoutV2IconKind::Element;
	Innate.Icon.Element = Element;
	Innate.Icon.Name = WoRGameNames::GetElementName(Element);
	// first under the Gear header, as bd/1_skills_refractor.png
	Rows.Insert(Innate, 1);
	return Rows;
}

FLoadoutV6SetView WoRLoadoutV6::BuildInnateSetView(const FLoadoutV6MemberPages &Pages)
{
	using namespace LoadoutV6Build;
	FLoadoutV6SetView View;
	for (const FLoadoutV6SkillTab &Tab : BuildSkillTabs(Pages.Loadout, Pages.Class, Pages.bBrokenDarkness))
	{
		View.SkillsFilled += Tab.Used;
		View.SkillsTotal += Tab.Room;
	}
	const auto AddLine = [&View](const USpellData *Spell, const FText &Source)
	{
		if (Spell)
		{
			FLoadoutV6SkillLine &Line = View.Skills.AddDefaulted_GetRef();
			Line.Number = View.Skills.Num();
			Line.Name = FText::FromString(Spell->Name);
			Line.Source = Source;
			Line.EnergyCost = Spell->BaseEnergyCost;
		}
	};
	// the school (a Refractor) or the pool (Broken Darkness) is the spell's source
	for (const USpellData *Spell : Pages.Loadout.InnateSpells)
	{
		AddLine(Spell, Pages.bBrokenDarkness ? WoRGameNames::GetElementName(ESpellElement::Darkness) : Spell ? WoRGameNames::GetSpellSchoolName(Spell->GetSchool()) : FText::GetEmpty());
	}
	if (Pages.bBrokenDarkness)
	{
		for (const FBDElementSpellPool &Pool : Pages.Loadout.BDSpellPools)
		{
			for (const USpellData *Spell : Pool.Spells)
			{
				AddLine(Spell, WoRGameNames::GetElementName(Pool.Element));
			}
		}
	}
	View.SkillsLine = GetInnatePointsLine(Pages);
	const ESpellElement Element = GetInnateElement(Pages);
	if (Element != ESpellElement::None)
	{
		View.Stats.Add({LOCTEXT("StatElement", "Element"), WoRGameNames::GetElementName(Element)});
	}
	View.Stats.Add({LOCTEXT("StatPoints", "Points"), FText::Format(LOCTEXT("StatPointsValue", "{0} / {1}"), GetInnatePoints(Pages), Pages.Skills.Source.MaxPoints)});
	View.Stats.Add({LOCTEXT("StatSkills", "Skills"), FText::Format(LOCTEXT("StatSkillsValue", "{0} of {1}"), View.SkillsFilled, View.SkillsTotal)});
	return View;
}

FText WoRLoadoutV6::GetEmptySlotsLine(const TArray<int32> &EmptyNumbers)
{
	if (EmptyNumbers.IsEmpty())
	{
		return FText::GetEmpty();
	}
	TArray<FText> Runs;
	for (int32 Start = 0; Start < EmptyNumbers.Num();)
	{
		int32 End = Start;
		while (EmptyNumbers.IsValidIndex(End + 1) && EmptyNumbers[End + 1] == EmptyNumbers[End] + 1)
		{
			++End;
		}
		Runs.Add(Start == End ? FText::AsNumber(EmptyNumbers[Start])
							  : FText::Format(LOCTEXT("SlotRun", "{0} – {1}"), EmptyNumbers[Start], EmptyNumbers[End]));
		Start = End + 1;
	}
	const FText Numbers = FText::Join(LOCTEXT("SlotRunSeparator", ", "), Runs);
	return EmptyNumbers.Num() == 1 ? FText::Format(LOCTEXT("EmptySlot", "Skill slot {0} empty"), Numbers)
								   : FText::Format(LOCTEXT("EmptySlots", "Skill slots {0} empty"), Numbers);
}

FLoadoutV6SetView WoRLoadoutV6::BuildSetView(const FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV2WeaponsPage &Weapons,
											 const FLoadoutV2SkillsPage &Skills, int32 WeaponEntry)
{
	using namespace LoadoutV6Build;
	FLoadoutV6SetView View;
	if (!Weapons.Entries.IsValidIndex(WeaponEntry))
	{
		return View;
	}
	const FLoadoutV2Entry &Entry = Weapons.Entries[WeaponEntry];
	const FLoadoutV2Draft Draft = WoRLoadoutV2::DraftFromEntry(Loadout, Entry);
	switch (Entry.Kind)
	{
	case ELoadoutV2EntryKind::Evolution:
		AddPiece(View, LOCTEXT("PlaceEvolution", "Evolution"), Entry.Name);
		break;
	case ELoadoutV2EntryKind::Adapter:
		AddPiece(View, LOCTEXT("PlaceAdapter", "Adapter"), WoRGameNames::GetAdapterName(Draft.Adapter.Ring, Draft.Socket1));
		AddSockets(View, Draft);
		break;
	case ELoadoutV2EntryKind::Weapon:
	default:
		AddPiece(View, LOCTEXT("PlaceMainHand", "Main hand"), Draft.MainHand.Weapon ? WoRGameNames::GetHeldPiecesName(Draft.MainHand.Weapon) : FText::GetEmpty());
		if (CharacterClassHelpers::CanDualWield(Class))
		{
			AddPiece(View, LOCTEXT("PlaceOffHand", "Off hand"), Draft.OffHand.Weapon ? WoRGameNames::GetHeldPiecesName(Draft.OffHand.Weapon) : FText::GetEmpty());
		}
		AddSockets(View, Draft);
		break;
	}

	// v2's numbers (Power, Scaling; an evolution's Element and Cells), not its skill slots: the Skills line below counts them
	for (const FLoadoutV2DetailLine &Line : WoRLoadoutV2::BuildEntryDetails(Loadout, Entry, /*bSimple=*/true))
	{
		if (Line.Kind == ELoadoutV2DetailKind::Stat && !Line.Value.IsEmpty())
		{
			View.Stats.Add({Line.Label, Line.Value});
		}
	}
	if (Entry.Kind != ELoadoutV2EntryKind::Evolution)
	{
		if (Entry.Kind == ELoadoutV2EntryKind::Weapon && Draft.MainHand.Weapon)
		{
			// shortcut: a weapon has no speed of its own; this is its action speed bonus (FEquipmentStatBonus), until gear gets a speed stat
			const int32 Speed = Draft.MainHand.Weapon->BaseStatBonus.BonusActionSpeed;
			// S-58 step 3 (2c PIE): no bonus reads "—", not 0 (weapon types carry no speed word to show)
			View.Stats.Add({LOCTEXT("StatSpeed", "Speed"), Speed > 0	 ? FText::Format(LOCTEXT("StatPlus", "+{0}"), Speed)
														   : Speed < 0 ? FText::AsNumber(Speed)
																	   : LOCTEXT("StatSpeedNone", "—")});
		}
		const ESpellElement Element = GetSocketElement(Entry);
		View.Stats.Add({LOCTEXT("StatElement", "Element"), Element == ESpellElement::None ? LOCTEXT("StatElementNone", "None") : WoRGameNames::GetElementName(Element)});
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(GetEntryCells(Loadout, Class, Entry))});
	}

	const int32 SkillEntry = WoRLoadoutV2Skills::FindEntryFor(Skills, WeaponEntry);
	if (!Skills.Entries.IsValidIndex(SkillEntry))
	{
		return View;
	}
	View.SkillsFilled = Skills.Entries[SkillEntry].Filled;
	View.SkillsTotal = Skills.Entries[SkillEntry].Total;
	View.SkillsLine = FText::Format(LOCTEXT("SkillsLine", "Skills {0} / {1}"), View.SkillsFilled, View.SkillsTotal);
	if (View.SkillsTotal > 0)
	{
		View.Stats.Add({LOCTEXT("StatSkills", "Skills"), FText::Format(LOCTEXT("StatSkillsValue", "{0} of {1}"), View.SkillsFilled, View.SkillsTotal)});
	}
	TArray<int32> EmptyNumbers;
	int32 Number = 0;
	for (const FLoadoutV2SkillRowRef &Ref : WoRLoadoutV2Skills::GetRows(Skills, SkillEntry))
	{
		const FLoadoutScreenRow *Row = WoRLoadoutV2Skills::FindRow(Skills, Ref);
		if (!Row)
		{
			continue;
		}
		++Number;
		if (!Row->Skill)
		{
			EmptyNumbers.Add(Number);
			continue;
		}
		FLoadoutV6SkillLine &Line = View.Skills.AddDefaulted_GetRef();
		Line.Number = Number;
		Line.Name = Row->Name;
		// TODO: S-58 step 4: the piece the skill comes from (the crystal's element or the off hand), once rows carry it
		Line.Source = Skills.Source.Tabs[Ref.Tab].Title;
		Line.EnergyCost = Row->Skill->BaseEnergyCost;
	}
	View.EmptySlotsLine = GetEmptySlotsLine(EmptyNumbers);
	View.FirstEmptyNumber = EmptyNumbers.IsEmpty() ? 0 : EmptyNumbers[0];
	return View;
}

TArray<FLoadoutV6SkillTab> WoRLoadoutV6::BuildSkillTabs(const FCombatLoadout &Loadout, ECharacterClass Class, bool bBrokenDarkness)
{
	using namespace LoadoutV6Build;
	TArray<FLoadoutV6SkillTab> Tabs;
	const int32 Room = SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL;
	if (bBrokenDarkness)
	{
		FLoadoutV6SkillTab &Darkness = Tabs.AddDefaulted_GetRef();
		Darkness.Kind = ELoadoutV6SkillTabKind::Pool;
		Darkness.Element = ESpellElement::Darkness;
		Darkness.Used = CountSpells(Loadout.InnateSpells);
		Darkness.Room = Room;
		Darkness.Label = MakeTabLabel(WoRGameNames::GetElementName(ESpellElement::Darkness), Darkness.Used, Room);
		const int32 GenericSpells = CountGenericSpells(Loadout.InnateSpells);
		for (const FBDElementSpellPool &Pool : Loadout.BDSpellPools)
		{
			FLoadoutV6SkillTab &Tab = Tabs.AddDefaulted_GetRef();
			Tab.Kind = ELoadoutV6SkillTabKind::Pool;
			Tab.Element = Pool.Element;
			Tab.Used = CountSpells(Pool.Spells);
			Tab.Room = Room;
			// D-301.2b, matching FCombatLoadout::GetBDCastPool: copies only fill the free places
			Tab.Copies = FMath::Clamp(Room - Tab.Used, 0, GenericSpells);
			Tab.Label = MakeTabLabel(WoRGameNames::GetElementName(Pool.Element), Tab.Used, Room);
		}
		return Tabs;
	}
	if (Class != ECharacterClass::Caster)
	{
		return Tabs;
	}
	for (uint8 SchoolIndex = 0; SchoolIndex <= static_cast<uint8>(ESpellSchool::Impairment); ++SchoolIndex)
	{
		FLoadoutV6SkillTab &Tab = Tabs.AddDefaulted_GetRef();
		Tab.School = static_cast<ESpellSchool>(SchoolIndex);
		Tab.Used = Loadout.GetInnateSpellCountForSchool(Tab.School);
		Tab.Room = Room;
		Tab.Label = MakeTabLabel(WoRGameNames::GetSpellSchoolName(Tab.School), Tab.Used, Room);
	}
	return Tabs;
}

FString WoRLoadoutV6::GetOverviewString(const FCombatLoadout &Loadout, ECharacterClass Class, bool bBrokenDarkness, const FLoadoutV2WeaponsPage &Weapons,
										const FLoadoutV2SkillsPage &Skills)
{
	FString Out = FString::Printf(TEXT("Gear (cells %d/%d)"), Weapons.CellsUsed, Weapons.CellsBudget);
	for (int32 Index = 0; Index < Weapons.Entries.Num(); ++Index)
	{
		const FText Chip = GetSkillsChip(Skills, Index);
		Out += FString::Printf(TEXT("\n  %d. %s%s"), Index, *Weapons.Entries[Index].Name.ToString(), Chip.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *Chip.ToString()));
		const FLoadoutV6SetView View = BuildSetView(Loadout, Class, Weapons, Skills, Index);
		for (const FLoadoutV6SetPiece &Piece : View.Pieces)
		{
			Out += FString::Printf(TEXT("\n     %s: %s%s"), *Piece.Place.ToString(), *Piece.Name.ToString(), Piece.bEmpty ? TEXT(" (dim)") : TEXT(""));
		}
		if (!View.SkillsLine.IsEmpty())
		{
			Out += FString::Printf(TEXT("\n     %s"), *View.SkillsLine.ToString());
		}
		for (const FLoadoutV6SkillLine &Line : View.Skills)
		{
			Out += FString::Printf(TEXT("\n       %d %s · %s · %d EP"), Line.Number, *Line.Name.ToString(), *Line.Source.ToString(), Line.EnergyCost);
		}
		if (!View.EmptySlotsLine.IsEmpty())
		{
			Out += FString::Printf(TEXT("\n       %s"), *View.EmptySlotsLine.ToString());
		}
	}
	Out += FString::Printf(TEXT("\n%s"), *GetItemsLine(Weapons).ToString());
	const TArray<FLoadoutV6SkillTab> Tabs = BuildSkillTabs(Loadout, Class, bBrokenDarkness);
	TArray<FString> Labels;
	for (const FLoadoutV6SkillTab &Tab : Tabs)
	{
		Labels.Add(Tab.Copies > 0 ? FString::Printf(TEXT("%s (+%d copies)"), *Tab.Label.ToString(), Tab.Copies) : Tab.Label.ToString());
	}
	Out += FString::Printf(TEXT("\nSkill tabs: %s"), Labels.IsEmpty() ? TEXT("none") : *FString::Join(Labels, TEXT(" · ")));
	return Out;
}

#undef LOCTEXT_NAMESPACE
