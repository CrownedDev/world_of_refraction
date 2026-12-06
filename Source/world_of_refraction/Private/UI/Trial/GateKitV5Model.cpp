// S-33 step 1

#include "UI/Trial/GateKitV5Model.h"

#include "Combat/Actions/ActionStructs.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "HAL/IConsoleManager.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/TrialRunSubsystem.h"
#include "UI/Menus/LoadoutV2Model.h"
#include "UI/Menus/LoadoutV2SkillsModel.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRGateKitV5"

namespace GateKitV5Build
{
	// The first weapon set's entry, a Generic's second one below it (WEAPON_ENTRY - set); a ring's entry is its pick index (0 up),
	// so these are neither that nor INDEX_NONE
	constexpr int32 WEAPON_ENTRY = -2;

	int32 CountRings(const FStartKitPick &Pick)
	{
		return Pick.Adapters.FilterByPredicate([](const TObjectPtr<URingData> &Ring) { return Ring != nullptr; }).Num();
	}

	int32 CountWeapons(const FStartKitPick &Pick)
	{
		return (Pick.Weapon ? 1 : 0) + (Pick.SecondSet.Weapon ? 1 : 0);
	}

	// the set + Add gear's weapon goes in: the first while it's empty (a Resonator's), else a Generic's second (S-33f)
	int32 GetFreeSet(const FStartKitPick &Pick)
	{
		return Pick.Weapon ? StartKitRules::SECOND_WEAPON_SET : StartKitRules::FIRST_WEAPON_SET;
	}

	// D-293.1: + Add gear buys what the class can still carry (LoadoutClassTable) with the cells left; a Caster's gear stays locked (BUILD.md)
	bool CanAddWeapon(ECharacterClass Class, const FStartKitPick &Pick)
	{
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
		const bool bFreeSet = !UClassDefaultLoadoutData::GetStartSet(Pick, GetFreeSet(Pick)).Weapon;
		return Class != ECharacterClass::Caster && bFreeSet && CountWeapons(Pick) < Limits.MaxWeapons && Limits.WeaponCost <= WoRGateKitV5::GetCellsLeft(Class, Pick);
	}

	bool CanAddAdapter(ECharacterClass Class, const FStartKitPick &Pick)
	{
		const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
		return Class != ECharacterClass::Caster && CountRings(Pick) < Limits.MaxAdapters && Limits.AdapterCost <= WoRGateKitV5::GetCellsLeft(Class, Pick);
	}

	FWeaponInventoryEntry AsOwned(UWeaponData *Weapon)
	{
		FWeaponInventoryEntry Entry;
		Entry.Weapon = Weapon;
		Entry.Tier = Weapon ? Weapon->Tier : EItemTier::F_Tier;
		return Entry;
	}

	FRingInventoryEntry AsOwned(URingData *Ring)
	{
		FRingInventoryEntry Entry;
		Entry.Ring = Ring;
		Entry.Tier = Ring ? Ring->Tier : EItemTier::F_Tier;
		return Entry;
	}

	int32 CountFilled(const TArray<TObjectPtr<UAbilityData>> &Skills)
	{
		return Skills.FilterByPredicate([](const TObjectPtr<UAbilityData> &Skill) { return Skill != nullptr; }).Num();
	}

	int32 CountFilled(const TArray<TObjectPtr<USpellData>> &Spells)
	{
		return Spells.FilterByPredicate([](const TObjectPtr<USpellData> &Spell) { return Spell != nullptr; }).Num();
	}

	FText MakeChip(const FText &Format, int32 Filled, int32 Total)
	{
		return FText::Format(Format, Filled, Total);
	}

	FText InnateName(ESpellElement Element)
	{
		// Crown, 2026-12-01 (BUILD.md, Broken Darkness): the Innate entry always reads "Innate: <element>"
		return FText::Format(LOCTEXT("InnateName", "Innate: {0}"), WoRGameNames::GetElementName(Element));
	}

	void AddPiece(FLoadoutV6SetView &View, const FText &Place, const FText &Name)
	{
		FLoadoutV6SetPiece &Piece = View.Pieces.AddDefaulted_GetRef();
		Piece.Place = Place;
		Piece.Name = Name;
		Piece.bEmpty = Name.IsEmpty();
	}

	void AddStats(FLoadoutV6SetView &View, const TArray<FLoadoutV2DetailLine> &Lines)
	{
		for (const FLoadoutV2DetailLine &Line : Lines)
		{
			if (Line.Kind == ELoadoutV2DetailKind::Stat && !Line.Value.IsEmpty())
			{
				View.Stats.Add({Line.Label, Line.Value});
			}
		}
	}

	// S-33f step 3 (BUILD.md §2): a skill of the set's gem element comes from the gem, the rest from the main hand
	FText GetSkillSource(const FStartKitPick &Pick, const UAbilityData *Skill)
	{
		const ESpellElement GemElement = Pick.Crystal.Type != ECrystalType::None ? ItemIdentity::GetElement(Pick.Crystal) : ESpellElement::None;
		const bool bFromGem = Skill && GemElement != ESpellElement::None && Skill->Element == GemElement;
		return FText::FromString(bFromGem ? ItemIdentity::GetDisplayName(Pick.Crystal) : Pick.Weapon ? Pick.Weapon->GetDisplayName() : FString());
	}

	/** Numbered skill lines for Total slots; Picks may be shorter or hold empty slots. */
	template <typename T>
	void AddSkills(FLoadoutV6SetView &View, const TArray<TObjectPtr<T>> &Picks, int32 Total, TFunctionRef<FText(const T *)> SourceOf)
	{
		TArray<int32> EmptyNumbers;
		for (int32 Number = 1; Number <= Total; ++Number)
		{
			const T *Skill = Picks.IsValidIndex(Number - 1) ? Picks[Number - 1].Get() : nullptr;
			if (!Skill)
			{
				EmptyNumbers.Add(Number);
				continue;
			}
			FLoadoutV6SkillLine &Line = View.Skills.AddDefaulted_GetRef();
			Line.Number = Number;
			Line.Name = FText::FromString(Skill->Name);
			Line.Source = SourceOf(Skill);
			Line.EnergyCost = Skill->BaseEnergyCost;
		}
		View.SkillsFilled = Total - EmptyNumbers.Num();
		View.SkillsTotal = Total;
		View.SkillsLine = FText::Format(LOCTEXT("SkillsLine", "Skills {0} / {1}"), View.SkillsFilled, View.SkillsTotal);
		View.EmptySlotsLine = WoRLoadoutV6::GetEmptySlotsLine(EmptyNumbers);
		View.FirstEmptyNumber = EmptyNumbers.IsEmpty() ? 0 : EmptyNumbers[0];
		View.Stats.Add({LOCTEXT("StatSkills", "Skills"), FText::Format(LOCTEXT("StatSkillsValue", "{0} of {1}"), View.SkillsFilled, View.SkillsTotal)});
	}
}

int32 WoRGateKitV5::GetCellsUsed(ECharacterClass Class, const FStartKitPick &Pick)
{
	if (Class == ECharacterClass::Caster)
	{
		return 0;  // a Caster's spells cost points, not cells (D-240)
	}
	// as UClassDefaultLoadoutData::MakeStartKit takes it (D-293.1): the weapon, then the rings
	const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
	return GateKitV5Build::CountWeapons(Pick) * Limits.WeaponCost + GateKitV5Build::CountRings(Pick) * Limits.AdapterCost;
}

int32 WoRGateKitV5::GetCellBudget(ECharacterClass Class, const FStartKitPick &Pick)
{
	return StartKitRules::GetGateCellBudget(LoadoutClassTable::Get(Class).Budget, Pick.ExtraCells);  // D-306, as MakeStartKit
}

FStartKitPick WoRGateKitV5::FitPickToCells(ECharacterClass Class, const FStartKitPick &Pick)
{
	if (GetCellsUsed(Class, Pick) <= GetCellBudget(Class, Pick))
	{
		return Pick;
	}
	FStartKitPick Fitted = WoRGateKit::PickFromKit(UClassDefaultLoadoutData::MakeStartKit(Class, Pick));
	Fitted.ExtraCells = Pick.ExtraCells;
	return Fitted;
}

FClassDefaultLoadout WoRGateKitV5::FitKitToCells(ECharacterClass Class, const FClassDefaultLoadout &Kit, int32 ExtraCells)
{
	FStartKitPick Pick = WoRGateKit::PickFromKit(Kit);
	Pick.ExtraCells = ExtraCells;
	if (GetCellsUsed(Class, Pick) <= GetCellBudget(Class, Pick))
	{
		return Kit;
	}
	UE_LOG(LogWoRUI, Log, TEXT("[GateKitV5] a saved kit over its %d cell(s) starts on what they buy (D-306)"), GetCellBudget(Class, Pick));
	return UClassDefaultLoadoutData::MakeStartKit(Class, Pick);
}

int32 WoRGateKitV5::GetCellsLeft(ECharacterClass Class, const FStartKitPick &Pick)
{
	return FMath::Max(0, GetCellBudget(Class, Pick) - GetCellsUsed(Class, Pick));
}

bool WoRGateKitV5::IsWeaponEntry(const FLoadoutV6Row &Row)
{
	return GetWeaponSet(Row) != INDEX_NONE;
}

int32 WoRGateKitV5::GetWeaponSet(const FLoadoutV6Row &Row)
{
	const int32 SetIndex = GateKitV5Build::WEAPON_ENTRY - Row.Index;
	const bool bWeaponSet = SetIndex >= StartKitRules::FIRST_WEAPON_SET && SetIndex < StartKitRules::WEAPON_SETS;
	return Row.Kind == ELoadoutV6RowKind::Entry && bWeaponSet ? SetIndex : INDEX_NONE;
}

bool WoRGateKitV5::TakesSetOut(ELoadoutV6GearSlot Slot)
{
	return Slot == ELoadoutV6GearSlot::MainHand || Slot == ELoadoutV6GearSlot::Adapter;
}

bool WoRGateKitV5::CanTakeOut(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
{
	const int32 SetIndex = GetWeaponSet(Row);
	const bool bWeapon = SetIndex != INDEX_NONE;
	const bool bHasSet = bWeapon ? UClassDefaultLoadoutData::GetStartSet(Pick, SetIndex).Weapon != nullptr
								 : Row.Kind == ELoadoutV6RowKind::Entry && Pick.Adapters.IsValidIndex(Row.Index) && Pick.Adapters[Row.Index];
	// the class's own gear stays: a Generic's first weapon set (its bought second may go), a Resonator's last ring (so the member always keeps a set)
	const bool bClassGear = bWeapon ? Class == ECharacterClass::Generic && SetIndex == StartKitRules::FIRST_WEAPON_SET
									: Class == ECharacterClass::Resonator && GateKitV5Build::CountRings(Pick) == 1;
	return Class != ECharacterClass::Caster && bHasSet && !bClassGear;
}

int32 WoRGateKitV5::GetItemCount(const FCrystalId &Item, const TMap<FCrystalId, int32> &Owned, int32 ExtraItems)
{
	const int32 *Have = Owned.Find(Item);
	return FMath::Min(GetItemMax(Item, ExtraItems), Have ? *Have : 0);
}

int32 WoRGateKitV5::GetItemMax(const FCrystalId &Item, int32 ExtraItems)
{
	return StartKitRules::GetStartItemCap(Item.Tier) + FMath::Max(0, ExtraItems);
}

TArray<FLoadoutV6Row> WoRGateKitV5::BuildOverviewRows(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned)
{
	using namespace GateKitV5Build;
	TArray<FLoadoutV6Row> Rows;
	FLoadoutV6Row &Gear = Rows.AddDefaulted_GetRef();
	Gear.Kind = ELoadoutV6RowKind::GearHeader;
	Gear.Name = LOCTEXT("GearHeader", "Gear");
	const int32 Used = GetCellsUsed(Class, Pick);
	const int32 Budget = GetCellBudget(Class, Pick);
	Gear.Line = FText::Format(LOCTEXT("GearCells", "Cells {0}/{1}"), Used, Budget);
	FString Diamonds;  // glyphs only, as Loadout v6's Gear line (D-061)
	for (int32 Cell = 0; Cell < Budget; ++Cell)
	{
		Diamonds += Cell < Used ? TEXT("◆") : TEXT("◇");
	}
	Gear.Chip = FText::AsCultureInvariant(Diamonds);

	// D-293.1: any class but a Caster may carry weapon sets (a Generic two, S-33f) and rings, as its cells allow
	for (int32 SetIndex = StartKitRules::FIRST_WEAPON_SET; Class != ECharacterClass::Caster && SetIndex < StartKitRules::WEAPON_SETS; ++SetIndex)
	{
		const FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, SetIndex);
		if (!Set.Weapon)
		{
			continue;
		}
		FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
		Row.Kind = ELoadoutV6RowKind::Entry;
		Row.Index = WEAPON_ENTRY - SetIndex;
		Row.Name = FText::FromString(Set.Weapon->GetDisplayName());
		Row.Icon.Kind = ELoadoutV2IconKind::WeaponType;
		Row.Icon.WeaponType = Set.Weapon->WeaponType;
		Row.Icon.Name = WoRGameNames::GetHeldWeaponTypeName(Set.Weapon);
		// "kind · element": a start weapon has no crystal yet, so no element
		Row.Line = WoRGameNames::GetHeldWeaponTypeName(Set.Weapon);
		// S-71 (S-33 PIE check 2): an old save's picks past the places count as the places (MakeStartKit fits them the same way)
		const int32 Places = UClassDefaultLoadoutData::GetStartSetSkillSlots(Set);
		Row.Chip = MakeChip(LOCTEXT("SkillsChip", "Skills {0}/{1}"), FMath::Min(CountFilled(Set.Skills), Places), Places);
	}
	if (Class != ECharacterClass::Caster)
	{
		for (int32 Index = 0; Index < Pick.Adapters.Num(); ++Index)
		{
			URingData *Ring = Pick.Adapters[Index];
			if (!Ring)
			{
				continue;
			}
			FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
			Row.Kind = ELoadoutV6RowKind::Entry;
			Row.Index = Index;
			Row.Name = FText::FromString(Ring->GetDisplayName());
			Row.Icon = WoRLoadoutV2::MakeAdapterIcon(AsOwned(Ring));
			Row.Line = LOCTEXT("AdapterLine", "Adapter");
			// TODO: S-33: the ring's "Spells n/m" chip (4_resonator.png) once the Gate picks a ring's crystal and spells
		}
	}
	else
	{
		FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
		Row.Kind = ELoadoutV6RowKind::Innate;
		Row.Name = InnateName(InnateElement);
		Row.Icon.Kind = ELoadoutV2IconKind::Element;
		Row.Icon.Element = InnateElement;
		Row.Icon.Name = WoRGameNames::GetElementName(InnateElement);
		Row.Line = LOCTEXT("InnateLine", "Refractions");
		Row.Chip = MakeChip(LOCTEXT("SpellsChip", "Spells {0}/{1}"), CountFilled(Pick.Spells), StartKitRules::REFRACTOR_SPELLS);
	}

	FLoadoutV6Row &AddGear = Rows.AddDefaulted_GetRef();
	AddGear.Kind = ELoadoutV6RowKind::AddGear;
	AddGear.Name = LOCTEXT("AddGear", "+ Add gear");
	// BUILD.md §0 / D-293.1: open while the cells buy something the class can still carry
	AddGear.bDim = !CanAddWeapon(Class, Pick) && !CanAddAdapter(Class, Pick);
	const int32 CellsLeft = GetCellsLeft(Class, Pick);
	AddGear.Line = Class == ECharacterClass::Caster ? LOCTEXT("AddGearCaster", "No gear needed: your spells come from your innate element")
				   : !AddGear.bDim				   ? FText::Format(LOCTEXT("AddGearOpen", "{0} {0}|plural(one=cell,other=cells) left to spend"), CellsLeft)
				   : CellsLeft == 0				   ? LOCTEXT("AddGearNoCells", "No cells left: take a set out to free some")
												   : LOCTEXT("AddGearFull", "Your class carries no more gear for the cells left");

	FLoadoutV6Row &Items = Rows.AddDefaulted_GetRef();
	Items.Kind = ELoadoutV6RowKind::ItemsHeader;
	Items.Name = LOCTEXT("ItemsHeader", "Items");
	Items.Chip = FText::Format(LOCTEXT("ItemsHeaderChip", "{0} of {1} slots"), Pick.Items.Num(), StartKitRules::STARTER_ITEM_KINDS);
	for (int32 Index = 0; Index < Pick.Items.Num(); ++Index)
	{
		const FCrystalId &Item = Pick.Items[Index];
		FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
		Row.Kind = ELoadoutV6RowKind::Item;
		Row.Index = Index;
		Row.Name = FText::FromString(ItemIdentity::GetDisplayName(Item));
		Row.FallbackIcon = WoRIcons::MakeItemEffectIcon(Item);
		const int32 Count = GetItemCount(Item, Owned, Pick.ExtraItems);
		// a saved pick spent since: the run starts with none of it (MakeStartKit keeps the pick)
		Row.Line = Count > 0 ? FText::Format(LOCTEXT("ItemLine", "x{0} of max {1} · from your inventory"), Count, GetItemMax(Item, Pick.ExtraItems))
							 : LOCTEXT("ItemLineNone", "None left in your inventory");
		Row.bDim = Count == 0;
	}
	if (Pick.Items.Num() < StartKitRules::STARTER_ITEM_KINDS)  // BUILD.md §0: hidden when the slots are full
	{
		FLoadoutV6Row &AddItem = Rows.AddDefaulted_GetRef();
		AddItem.Kind = ELoadoutV6RowKind::AddItem;
		AddItem.Name = LOCTEXT("AddItem", "+ Add item");
	}
	return Rows;
}

FLoadoutV6SetView WoRGateKitV5::BuildSetView(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
{
	using namespace GateKitV5Build;
	FLoadoutV6SetView View;
	const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
	if (Row.Kind == ELoadoutV6RowKind::Innate)
	{
		View.Stats.Add({LOCTEXT("StatElement", "Element"), WoRGameNames::GetElementName(InnateElement)});
		// 5_refractor.png: the spell rows don't repeat the element; the school is the source
		AddSkills<USpellData>(View, Pick.Spells, StartKitRules::REFRACTOR_SPELLS, [](const USpellData *Spell) { return WoRGameNames::GetSpellSchoolName(Spell->GetSchool()); });
		return View;
	}
	if (Row.Kind != ELoadoutV6RowKind::Entry)
	{
		return View;
	}
	const FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, GetWeaponSet(Row));
	if (IsWeaponEntry(Row) && Set.Weapon)
	{
		// S-33f step 2 (D-293.1 point 4): the off hand and the crystal (the first augment). TODO: S-33f: the stone socket (the second augment)
		const bool bCrystal = Set.Crystal.Type != ECrystalType::None;
		AddPiece(View, LOCTEXT("PlaceMainHand", "Main hand"), FText::FromString(Set.Weapon->GetDisplayName()));
		AddPiece(View, LOCTEXT("PlaceOffHand", "Off hand"), Set.OffHand ? FText::FromString(Set.OffHand->GetDisplayName()) : FText::GetEmpty());
		AddPiece(View, LOCTEXT("PlaceAugment", "Augment"), bCrystal ? FText::FromString(ItemIdentity::GetDisplayName(Set.Crystal)) : FText::GetEmpty());
		if (bCrystal)
		{
			// S-71: the Augment shows the gem (as its picker tile does), not the weapon
			FLoadoutV2Icon &GemIcon = View.Pieces.Last().Icon;
			GemIcon = WoRIcons::MakeItemEffectIcon(Set.Crystal);
			if (GemIcon.Kind == EWoRIconKind::None)
			{
				GemIcon.Kind = EWoRIconKind::LooseGem;
				GemIcon.Element = ItemIdentity::GetElement(Set.Crystal);
			}
		}
		AddPiece(View, LOCTEXT("PlaceAugment", "Augment"), FText::GetEmpty());
		AddStats(View, WoRLoadoutV2::BuildWeaponDetails(AsOwned(Set.Weapon), /*bSimple=*/true));
		// the set's element is its crystal's (a start weapon has none of its own)
		View.Stats.Add({LOCTEXT("StatElement", "Element"), WoRGameNames::GetElementName(bCrystal ? ItemIdentity::GetElement(Set.Crystal) : ESpellElement::None)});
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(Limits.WeaponCost)});
		AddSkills<UAbilityData>(View, Set.Skills, UClassDefaultLoadoutData::GetStartSetSkillSlots(Set),
								[&Set](const UAbilityData *Skill) { return GetSkillSource(Set, Skill); });
		return View;
	}
	URingData *Ring = !IsWeaponEntry(Row) && Pick.Adapters.IsValidIndex(Row.Index) ? Pick.Adapters[Row.Index].Get() : nullptr;
	if (Ring)
	{
		AddPiece(View, LOCTEXT("PlaceAdapter", "Adapter"), FText::FromString(Ring->GetDisplayName()));
		AddPiece(View, LOCTEXT("PlaceCrystal", "Crystal"), FText::GetEmpty());
		AddStats(View, WoRLoadoutV2::BuildAdapterDetails(AsOwned(Ring), /*bSimple=*/true));
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(Limits.AdapterCost)});
	}
	return View;
}

int32 WoRGateKitV5::GetOldRow(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
{
	// the old page: the class's gear rows (with no items picked, one item row follows them), then one row per item, then + Add item
	const int32 GearRows = WoRGateKit::GetRowCount(Class, FStartKitPick()) - 1;
	switch (Row.Kind)
	{
	case ELoadoutV6RowKind::Item:
		return GearRows + Row.Index;
	case ELoadoutV6RowKind::AddItem:
		return GearRows + Pick.Items.Num();
	case ELoadoutV6RowKind::Entry:
		// a Resonator's ring rows by pick; a Generic's weapon row (the old page has no rows for gear bought with cells, S-33f)
		return Class == ECharacterClass::Resonator && !IsWeaponEntry(Row) ? Row.Index : 0;
	default:
		return 0;
	}
}

namespace GateKitV5Build
{
	FLoadoutV6GearTab MakeTab(ELoadoutV6GearSlot Slot, const FText &Label, bool bEmpty)
	{
		FLoadoutV6GearTab Tab;
		Tab.Slot = Slot;
		Tab.Label = Label;
		Tab.bEmpty = bEmpty;
		return Tab;
	}

	URingData *GetRing(const FStartKitPick &Pick, const FLoadoutV6Row &Row)
	{
		return Pick.Adapters.IsValidIndex(Row.Index) ? Pick.Adapters[Row.Index].Get() : nullptr;
	}
}

TArray<FLoadoutV6GearTab> WoRGateKitV5::BuildGearTabs(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
{
	using namespace GateKitV5Build;
	TArray<FLoadoutV6GearTab> Tabs;
	if (Row.Kind == ELoadoutV6RowKind::AddGear)
	{
		// S-33f (D-293.1): a tab per kind of gear the cells still buy
		if (CanAddWeapon(Class, Pick))
		{
			Tabs.Add(MakeTab(ELoadoutV6GearSlot::MainHand, LOCTEXT("AddWeaponTab", "Weapon"), false));
		}
		if (CanAddAdapter(Class, Pick))
		{
			Tabs.Add(MakeTab(ELoadoutV6GearSlot::Adapter, LOCTEXT("AddAdapterTab", "Adapter"), false));
		}
		return Tabs;
	}
	if (Row.Kind != ELoadoutV6RowKind::Entry)
	{
		return Tabs;
	}
	if (IsWeaponEntry(Row))
	{
		const FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, GetWeaponSet(Row));
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::MainHand, LOCTEXT("PlaceMainHand", "Main hand"), Set.Weapon == nullptr));
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::OffHand, LOCTEXT("PlaceOffHand", "Off hand"), Set.OffHand == nullptr));
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::Augment1, LOCTEXT("PlaceAugment", "Augment"), Set.Crystal.Type == ECrystalType::None));
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::Augment2, LOCTEXT("PlaceAugment", "Augment"), true));
	}
	else
	{
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::Adapter, LOCTEXT("PlaceAdapter", "Adapter"), GetRing(Pick, Row) == nullptr));
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::Augment1, LOCTEXT("PlaceCrystal", "Crystal"), true));
	}
	return Tabs;
}

TArray<FGateKitV5Tile> WoRGateKitV5::BuildGearTiles(ECharacterClass Class, const FClassStarterList &List, const FStartKitPick &Pick, const FLoadoutV6Row &Row,
													ELoadoutV6GearSlot Slot, const TMap<FCrystalId, int32> &OwnedGems)
{
	using namespace GateKitV5Build;
	TArray<FGateKitV5Tile> Tiles;
	// + Add gear lists the same starter pieces, none ticked: a pick there adds a new set
	const bool bAdd = Row.Kind == ELoadoutV6RowKind::AddGear;
	if (!bAdd && Row.Kind != ELoadoutV6RowKind::Entry)
	{
		return Tiles;
	}
	// S-33f: the lit weapon set (a Generic's first or second)
	const int32 SetIndex = GetWeaponSet(Row);
	const FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, SetIndex);
	if (Slot == ELoadoutV6GearSlot::MainHand && (bAdd || IsWeaponEntry(Row)))
	{
		for (UWeaponData *Weapon : List.Weapons)
		{
			if (!Weapon)
			{
				continue;
			}
			FGateKitV5Tile &Tile = Tiles.AddDefaulted_GetRef();
			Tile.Piece = Weapon;
			Tile.Name = FText::FromString(Weapon->GetDisplayName());
			Tile.Picture = Weapon->Icon;
			Tile.Icon.Kind = ELoadoutV2IconKind::WeaponType;
			Tile.Icon.WeaponType = Weapon->WeaponType;
			Tile.Icon.Name = WoRGameNames::GetHeldWeaponTypeName(Weapon);
			Tile.Tier = Weapon->Tier;
			Tile.bInSet = !bAdd && Weapon == Set.Weapon;
		}
	}
	else if (Slot == ELoadoutV6GearSlot::Adapter && (bAdd || !IsWeaponEntry(Row)))
	{
		const URingData *InSet = bAdd ? nullptr : GetRing(Pick, Row);
		for (URingData *Ring : List.Adapters)
		{
			if (!Ring)
			{
				continue;
			}
			FGateKitV5Tile &Tile = Tiles.AddDefaulted_GetRef();
			Tile.Piece = Ring;
			Tile.Name = FText::FromString(Ring->GetDisplayName());
			Tile.Picture = Ring->Icon;
			Tile.Icon = WoRLoadoutV2::MakeAdapterIcon(AsOwned(Ring));
			Tile.Tier = Ring->Tier;
			Tile.bInSet = Ring == InSet;
		}
	}
	else if (Slot == ELoadoutV6GearSlot::OffHand && !bAdd && IsWeaponEntry(Row))
	{
		// S-33f step 2: the starter weapons that pair with the main hand (D-209; a Generic only)
		for (UWeaponData *Weapon : List.Weapons)
		{
			if (!UClassDefaultLoadoutData::CanPairStartOffHand(Class, Set.Weapon, Weapon))
			{
				continue;
			}
			FGateKitV5Tile &Tile = Tiles.AddDefaulted_GetRef();
			Tile.Piece = Weapon;
			Tile.Name = FText::FromString(Weapon->GetDisplayName());
			Tile.Picture = Weapon->Icon;
			Tile.Icon.Kind = ELoadoutV2IconKind::WeaponType;
			Tile.Icon.WeaponType = Weapon->WeaponType;
			Tile.Icon.Name = WoRGameNames::GetHeldWeaponTypeName(Weapon);
			Tile.Tier = Weapon->Tier;
			Tile.bInSet = Weapon == Set.OffHand;
		}
	}
	else if (Slot == ELoadoutV6GearSlot::Augment1 && !bAdd && IsWeaponEntry(Row))
	{
		// S-33f step 2, Q-S33 point 10: the member's own gems the weapon's socket takes (D-231), socketed from them at run start
		TArray<FCrystalId> Gems;
		OwnedGems.GetKeys(Gems);
		if (Set.Crystal.Type != ECrystalType::None)
		{
			Gems.AddUnique(Set.Crystal);
		}
		Gems.Sort([](const FCrystalId &A, const FCrystalId &B) { return A.Type != B.Type ? A.Type < B.Type : A.Tier < B.Tier; });
		// S-33f: a gem the other weapon set holds counts against what is owned (each set sockets its own at run start)
		const int32 OtherSet = SetIndex == StartKitRules::FIRST_WEAPON_SET ? StartKitRules::SECOND_WEAPON_SET : StartKitRules::FIRST_WEAPON_SET;
		const FCrystalId OtherGem = UClassDefaultLoadoutData::GetStartSet(Pick, OtherSet).Crystal;
		for (const FCrystalId &Crystal : Gems)
		{
			const int32 *Have = OwnedGems.Find(Crystal);
			const bool bAllTaken = Crystal != Set.Crystal && (Have ? *Have : 0) <= (Crystal == OtherGem ? 1 : 0);
			if (bAllTaken || !UClassDefaultLoadoutData::CanSocketStartCrystal(Set.Weapon, Crystal))
			{
				continue;
			}
			FGateKitV5Tile &Tile = Tiles.AddDefaulted_GetRef();
			Tile.Item = Crystal;
			Tile.Name = FText::FromString(ItemIdentity::GetDisplayName(Crystal));
			Tile.Icon = WoRIcons::MakeItemEffectIcon(Crystal);
			Tile.Tier = Crystal.Tier;
			Tile.bInSet = Crystal == Set.Crystal;
		}
	}
	return Tiles;
}

bool WoRGateKitV5::PutPiece(FStartKitPick &Pick, ECharacterClass Class, const FClassStarterList &List, const FLoadoutV6Row &Row, ELoadoutV6GearSlot Slot,
							const FGateKitV5Tile &Tile)
{
	using namespace GateKitV5Build;
	UWeaponData *Weapon = Cast<UWeaponData>(Tile.Piece);
	URingData *Ring = Cast<URingData>(Tile.Piece);
	if (Row.Kind == ELoadoutV6RowKind::AddGear)
	{
		// S-33f (D-293.1): the cells buy a new set (a Generic's second weapon set)
		if (Weapon && Slot == ELoadoutV6GearSlot::MainHand && CanAddWeapon(Class, Pick))
		{
			const int32 NewSet = GetFreeSet(Pick);
			FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, NewSet);
			WoRGateKit::SetWeapon(Set, List, Weapon);
			UClassDefaultLoadoutData::PutStartSet(Pick, NewSet, Set);
			return true;
		}
		if (Ring && Slot == ELoadoutV6GearSlot::Adapter && CanAddAdapter(Class, Pick))
		{
			Pick.Adapters.Add(Ring);
			return true;
		}
		return false;
	}
	if (Row.Kind != ELoadoutV6RowKind::Entry)
	{
		return false;
	}
	// S-33f: the lit weapon set (a Generic's first or second), changed as a whole and put back
	const int32 SetIndex = GetWeaponSet(Row);
	FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, SetIndex);
	// S-33f step 2: the set's off hand and crystal: A puts one in; on the ticked one, takes just that piece out (the set stays)
	if (Slot == ELoadoutV6GearSlot::OffHand && IsWeaponEntry(Row))
	{
		const bool bPairs = Weapon && UClassDefaultLoadoutData::CanPairStartOffHand(Class, Set.Weapon, Weapon);
		Set.OffHand = Tile.bInSet ? nullptr : bPairs ? Weapon : Set.OffHand.Get();
		// S-33f step 3: the set's skill places follow its pieces; a skill it no longer takes drops
		Set.Skills = UClassDefaultLoadoutData::FitStartSetSkills(Set);
		UClassDefaultLoadoutData::PutStartSet(Pick, SetIndex, Set);
		return Tile.bInSet || bPairs;
	}
	if (Slot == ELoadoutV6GearSlot::Augment1 && IsWeaponEntry(Row))
	{
		const bool bFits = UClassDefaultLoadoutData::CanSocketStartCrystal(Set.Weapon, Tile.Item);
		Set.Crystal = Tile.bInSet ? FCrystalId() : bFits ? Tile.Item : Set.Crystal;
		Set.Skills = UClassDefaultLoadoutData::FitStartSetSkills(Set);
		UClassDefaultLoadoutData::PutStartSet(Pick, SetIndex, Set);
		return Tile.bInSet || bFits;
	}
	if (Tile.bInSet && TakesSetOut(Slot))
	{
		// S-33f: A on the main piece's tick takes the set out, freeing its cells
		if (!CanTakeOut(Class, Pick, Row))
		{
			return false;
		}
		if (IsWeaponEntry(Row))
		{
			UClassDefaultLoadoutData::PutStartSet(Pick, SetIndex, FStartKitPick());
		}
		else
		{
			Pick.Adapters.RemoveAt(Row.Index);
		}
		return true;
	}
	if (Weapon && Slot == ELoadoutV6GearSlot::MainHand && IsWeaponEntry(Row))
	{
		WoRGateKit::SetWeapon(Set, List, Weapon);
		UClassDefaultLoadoutData::PutStartSet(Pick, SetIndex, Set);
		return true;
	}
	if (Ring && Slot == ELoadoutV6GearSlot::Adapter && !IsWeaponEntry(Row) && Pick.Adapters.IsValidIndex(Row.Index))
	{
		Pick.Adapters[Row.Index] = Ring;
		return true;
	}
	return false;
}

FText WoRGateKitV5::GetTileSubLine(const FGateKitV5Tile &Tile, const FText &SlotName)
{
	TArray<FText> Parts = {WoRGameNames::GetTierLetter(Tile.Tier), SlotName};
	if (const UWeaponData *Weapon = Cast<UWeaponData>(Tile.Piece))
	{
		Parts.Add(WoRGameNames::GetHeldWeaponTypeName(Weapon));
	}
	return FText::Join(LOCTEXT("TileSubJoin", "  ·  "), Parts);
}

TArray<FLoadoutV6Stat> WoRGateKitV5::BuildTileStats(ECharacterClass Class, const FGateKitV5Tile &Tile, ELoadoutV6GearSlot Slot)
{
	using namespace GateKitV5Build;
	FLoadoutV6SetView View;  // AddStats fills its Stats
	const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
	if (UWeaponData *Weapon = Cast<UWeaponData>(Tile.Piece))
	{
		AddStats(View, WoRLoadoutV2::BuildWeaponDetails(AsOwned(Weapon), /*bSimple=*/true));
		// as Loadout v6's set numbers: a weapon's action speed bonus, "—" when it has none
		const int32 Speed = Weapon->BaseStatBonus.BonusActionSpeed;
		View.Stats.Add({LOCTEXT("StatSpeed", "Speed"), Speed > 0 ? FText::Format(LOCTEXT("StatPlus", "+{0}"), Speed) : Speed < 0 ? FText::AsNumber(Speed) : LOCTEXT("StatSpeedNone", "—")});
		// an off hand adds no cells: the pair is one slot (FLoadoutRules::SlotCost)
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(Slot == ELoadoutV6GearSlot::OffHand ? 0 : Limits.WeaponCost)});
	}
	else if (Tile.Item.Type != ECrystalType::None)
	{
		// S-33f step 2: a socket crystal's element and its cells (LoadoutConstants::LOADOUT_CRYSTAL_COST)
		View.Stats.Add({LOCTEXT("StatElement", "Element"), WoRGameNames::GetElementName(ItemIdentity::GetElement(Tile.Item))});
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(LoadoutConstants::LOADOUT_CRYSTAL_COST)});
	}
	else if (URingData *Ring = Cast<URingData>(Tile.Piece))
	{
		AddStats(View, WoRLoadoutV2::BuildAdapterDetails(AsOwned(Ring), /*bSimple=*/true));
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(Limits.AdapterCost)});
	}
	return View.Stats;
}

namespace GateKitV5Build
{
	bool IsWeaponSet(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
	{
		return Class != ECharacterClass::Caster && WoRGateKitV5::IsWeaponEntry(Row) &&
			   UClassDefaultLoadoutData::GetStartSet(Pick, WoRGateKitV5::GetWeaponSet(Row)).Weapon;
	}

	template <typename T>
	void AddSkillTabs(TArray<FLoadoutV6GearTab> &Tabs, const TArray<TObjectPtr<T>> &Picks, int32 Total, const FText &Word)
	{
		for (int32 Place = 0; Place < Total; ++Place)
		{
			const bool bEmpty = !Picks.IsValidIndex(Place) || !Picks[Place];
			Tabs.Add(MakeTab(ELoadoutV6GearSlot::MainHand, FText::Format(LOCTEXT("SkillTab", "{0} {1}"), Word, Place + 1), bEmpty));
		}
	}

	// as Loadout v6's skill tiles (S-58 step 4): its own icon, else a spell's element gem, else the stone socket
	UTexture2D *GetSkillPicture(const USkillDataBase *Skill)
	{
		const USpellData *Spell = Cast<USpellData>(Skill);
		UTexture2D *Texture = Skill->Icon.Get();
		Texture = Texture ? Texture : Spell ? WoRIcons::GetLooseGem(Spell->Element) : nullptr;
		Texture = Texture ? Texture : WoRIcons::GetStoneSocket();
		return Texture ? Texture : WoRIcons::GetEmptySocket();
	}

	// Choices: T* or TObjectPtr<T> elements
	template <typename T, typename ChoiceArray>
	void AddSkillTiles(TArray<FGateKitV5Tile> &Tiles, const ChoiceArray &Choices, const TArray<TObjectPtr<T>> &Picks, TFunctionRef<FText(const T *)> KindOf)
	{
		for (T *Skill : Choices)
		{
			if (!Skill)
			{
				continue;
			}
			FGateKitV5Tile &Tile = Tiles.AddDefaulted_GetRef();
			Tile.Skill = Skill;
			// TODO: B-127: the skill's Name becomes FText on the asset.
			Tile.Name = FText::FromString(Skill->Name);
			Tile.Picture = GetSkillPicture(Skill);
			Tile.Tier = Skill->Tier;
			Tile.Number = Picks.IndexOfByKey(Skill) + 1;
			Tile.KindLine = KindOf(Skill);
		}
	}

	// a numbered pick swaps with the place's; an empty place takes it next in line, as the saved kit keeps no gaps (FirstSet in MakeStartKit)
	template <typename ElementT, typename ValueT>
	bool PutInPlace(TArray<ElementT> &Picks, int32 Place, const ValueT &Value)
	{
		const int32 From = Picks.IndexOfByKey(Value);
		if (Place < 0 || From == Place)
		{
			return false;
		}
		if (Place >= Picks.Num())
		{
			if (From != INDEX_NONE)
			{
				return false;
			}
			Picks.Add(Value);
			return true;
		}
		if (From != INDEX_NONE)
		{
			Picks[From] = Picks[Place];
		}
		Picks[Place] = Value;
		return true;
	}
}

TArray<FLoadoutV6GearTab> WoRGateKitV5::BuildSkillTabs(ECharacterClass Class, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
{
	using namespace GateKitV5Build;
	TArray<FLoadoutV6GearTab> Tabs;
	if (Row.Kind == ELoadoutV6RowKind::Innate)
	{
		AddSkillTabs(Tabs, Pick.Spells, StartKitRules::REFRACTOR_SPELLS, LOCTEXT("SpellWord", "Spell"));
	}
	else if (IsWeaponSet(Class, Pick, Row))
	{
		const FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, GetWeaponSet(Row));
		AddSkillTabs(Tabs, Set.Skills, UClassDefaultLoadoutData::GetStartSetSkillSlots(Set), LOCTEXT("SkillWord", "Skill"));
	}
	return Tabs;
}

TArray<FGateKitV5Tile> WoRGateKitV5::BuildSkillTiles(ECharacterClass Class, const FClassStarterList &List, const FStartKitPick &Pick, const FLoadoutV6Row &Row)
{
	using namespace GateKitV5Build;
	TArray<FGateKitV5Tile> Tiles;
	if (Row.Kind == ELoadoutV6RowKind::Innate)
	{
		// 5_refractor.png: a spell's school is its source
		AddSkillTiles<USpellData>(Tiles, List.Spells, Pick.Spells,
								  [](const USpellData *Spell) { return FText::Format(LOCTEXT("SpellKind", "{0} spell"), WoRGameNames::GetSpellSchoolName(Spell->GetSchool())); });
	}
	else if (IsWeaponSet(Class, Pick, Row))
	{
		// 2_skills.png: "Skill · from Ember Crystal": every skill some place of the whole set takes (S-33f step 3, D-293.1 point 3)
		const FStartKitPick Set = UClassDefaultLoadoutData::GetStartSet(Pick, GetWeaponSet(Row));
		const int32 Places = UClassDefaultLoadoutData::GetStartSetSkillSlots(Set);
		TArray<UAbilityData *> Choices = WoRGateKit::GetSkillChoices(List, Set.Weapon);
		Choices.RemoveAll([&Set, Places](const UAbilityData *Skill)
						  {
							  for (int32 Place = 0; Place < Places; ++Place)
							  {
								  if (UClassDefaultLoadoutData::CanStartSetHoldSkill(Set, Place, Skill))
								  {
									  return false;
								  }
							  }
							  return true;
						  });
		AddSkillTiles<UAbilityData>(Tiles, Choices, Set.Skills,
									[&Set](const UAbilityData *Skill) { return FText::Format(LOCTEXT("SkillKind", "Skill · from {0}"), GetSkillSource(Set, Skill)); });
	}
	return Tiles;
}

bool WoRGateKitV5::PutSkill(FStartKitPick &Pick, ECharacterClass Class, const FLoadoutV6Row &Row, int32 Place, const FGateKitV5Tile &Tile)
{
	using namespace GateKitV5Build;
	if (Row.Kind == ELoadoutV6RowKind::Innate)
	{
		USpellData *Spell = Cast<USpellData>(Tile.Skill);
		return Spell && Place < StartKitRules::REFRACTOR_SPELLS && PutInPlace(Pick.Spells, Place, Spell);
	}
	UAbilityData *Skill = Cast<UAbilityData>(Tile.Skill);
	const int32 SetIndex = GetWeaponSet(Row);
	FStartKitPick Tried = UClassDefaultLoadoutData::GetStartSet(Pick, SetIndex);
	if (!Skill || !IsWeaponSet(Class, Pick, Row) || Place >= UClassDefaultLoadoutData::GetStartSetSkillSlots(Tried))
	{
		return false;
	}
	// S-33f step 3: a put or swap stands only when every place still takes its skill (a gem place takes its element's or none)
	if (!PutInPlace(Tried.Skills, Place, Skill))
	{
		return false;
	}
	for (int32 Each = 0; Each < Tried.Skills.Num(); ++Each)
	{
		if (Tried.Skills[Each] && !UClassDefaultLoadoutData::CanStartSetHoldSkill(Tried, Each, Tried.Skills[Each]))
		{
			return false;
		}
	}
	UClassDefaultLoadoutData::PutStartSet(Pick, SetIndex, Tried);
	return true;
}

TArray<FLoadoutV6Stat> WoRGateKitV5::BuildSkillStats(const FGateKitV5Tile &Tile)
{
	TArray<FLoadoutV6Stat> Stats;
	for (const FLoadoutV2DetailLine &Line : WoRLoadoutV2Skills::BuildSkillDetails(Tile.Skill, /*bSimple=*/true, Tile.KindLine))
	{
		if (Line.Kind == ELoadoutV2DetailKind::Stat && !Line.Value.IsEmpty())
		{
			Stats.Add({Line.Label, Line.Value});
		}
		else if (Line.Kind == ELoadoutV2DetailKind::Effect)
		{
			Stats.Add({LOCTEXT("StatEffect", "Effect"), Line.Value});
		}
	}
	return Stats;
}

TArray<FLoadoutV6GearTab> WoRGateKitV5::BuildItemTabs(const FStartKitPick &Pick)
{
	using namespace GateKitV5Build;
	TArray<FLoadoutV6GearTab> Tabs;
	for (int32 Place = 0; Place < StartKitRules::STARTER_ITEM_KINDS; ++Place)
	{
		// the slot field is the gear view's; an item tab never reads it
		Tabs.Add(MakeTab(ELoadoutV6GearSlot::MainHand, FText::Format(LOCTEXT("ItemTab", "Item {0}"), Place + 1), !Pick.Items.IsValidIndex(Place)));
	}
	return Tabs;
}

TArray<FGateKitV5Tile> WoRGateKitV5::BuildItemTiles(const TArray<FCrystalId> &Choices, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned)
{
	// a pick spent since stays, first, so it can be taken out even when the owned items fill the grid; the owned ones keep their order
	TArray<FCrystalId> Shown = Pick.Items.FilterByPredicate([&Choices](const FCrystalId &Picked) { return !Choices.Contains(Picked); });
	Shown.Append(Choices);
	TArray<FGateKitV5Tile> Tiles;
	for (const FCrystalId &Item : Shown)
	{
		FGateKitV5Tile &Tile = Tiles.AddDefaulted_GetRef();
		Tile.Item = Item;
		Tile.Name = FText::FromString(ItemIdentity::GetDisplayName(Item));
		Tile.Icon = WoRIcons::MakeItemEffectIcon(Item);
		Tile.Tier = Item.Tier;
		Tile.Number = Pick.Items.IndexOfByKey(Item) + 1;
		const int32 Count = GetItemCount(Item, Owned, Pick.ExtraItems);
		// as the overview's item rows (BUILD.md §0)
		Tile.KindLine = Count > 0 ? FText::Format(LOCTEXT("ItemTileLine", "x{0} of max {1} · from your inventory"), Count, GetItemMax(Item, Pick.ExtraItems))
								  : LOCTEXT("ItemTileNone", "None left in your inventory");
	}
	return Tiles;
}

bool WoRGateKitV5::PutItem(FStartKitPick &Pick, int32 Place, const FGateKitV5Tile &Tile)
{
	using namespace GateKitV5Build;
	if (Tile.Item.Type == ECrystalType::None || Place < 0 || Place >= StartKitRules::STARTER_ITEM_KINDS)
	{
		return false;
	}
	// the one in the lit slot comes out (the old row page's "none")
	if (Tile.Number == Place + 1)
	{
		Pick.Items.RemoveAt(Place);
		return true;
	}
	return PutInPlace(Pick.Items, Place, Tile.Item);
}

TArray<FLoadoutV6Stat> WoRGateKitV5::BuildItemStats(const FGateKitV5Tile &Tile, const TMap<FCrystalId, int32> &Owned, int32 ExtraItems)
{
	TArray<FLoadoutV6Stat> Stats;
	const int32 *Have = Owned.Find(Tile.Item);
	Stats.Add({LOCTEXT("StatBrings", "Brings"), FText::AsNumber(GetItemCount(Tile.Item, Owned, ExtraItems))});
	Stats.Add({LOCTEXT("StatMax", "Max"), FText::AsNumber(GetItemMax(Tile.Item, ExtraItems))});
	Stats.Add({LOCTEXT("StatOwned", "You own"), FText::AsNumber(Have ? *Have : 0)});
	// S-53 (Crown): a costly item can still be picked, with a note; the fight menu's own cost (FAction::GetActionCost), as the old row page
	FAction Use;
	Use.ActionType = EActionType::Item;
	Use.ItemData = Tile.Item;
	Stats.Add({LOCTEXT("StatActions", "Actions"), FText::AsNumber(Use.GetActionCost())});
	return Stats;
}

FString WoRGateKitV5::GetOverviewString(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned)
{
	FString Out;
	for (const FLoadoutV6Row &Row : BuildOverviewRows(Class, InnateElement, Pick, Owned))
	{
		Out += FString::Printf(TEXT("\n  %s%s%s%s"), *Row.Name.ToString(), Row.Line.IsEmpty() ? TEXT("") : *(TEXT(" | ") + Row.Line.ToString()),
							   Row.Chip.IsEmpty() ? TEXT("") : *(TEXT(" [") + Row.Chip.ToString() + TEXT("]")), Row.bDim ? TEXT(" (dim)") : TEXT(""));
		if (Row.Kind != ELoadoutV6RowKind::Entry && Row.Kind != ELoadoutV6RowKind::Innate)
		{
			continue;
		}
		const FLoadoutV6SetView View = BuildSetView(Class, InnateElement, Pick, Row);
		for (const FLoadoutV6SetPiece &Piece : View.Pieces)
		{
			Out += FString::Printf(TEXT("\n      %s: %s"), *Piece.Place.ToString(), Piece.bEmpty ? TEXT("(empty)") : *Piece.Name.ToString());
		}
		for (const FLoadoutV6SkillLine &Line : View.Skills)
		{
			Out += FString::Printf(TEXT("\n      %d. %s (%s, %d EP)"), Line.Number, *Line.Name.ToString(), *Line.Source.ToString(), Line.EnergyCost);
		}
		if (!View.EmptySlotsLine.IsEmpty())
		{
			Out += TEXT("\n      ") + View.EmptySlotsLine.ToString();
		}
		for (const FLoadoutV6Stat &Stat : View.Stats)
		{
			Out += FString::Printf(TEXT("\n      %s: %s"), *Stat.Label.ToString(), *Stat.Value.ToString());
		}
	}
	return Out;
}

static FAutoConsoleCommandWithWorld GGateKitV5PrintCommand(
	TEXT("wor.UI.GateKitV5.Print"),
	TEXT("S-33: print each member's Gate Starting equipment v5 overview (rows, In this set, numbers) as the model builds it."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld *World)
	{
		const UGameInstance *GI = World ? World->GetGameInstance() : nullptr;
		const UTrialRunSubsystem *TrialRun = GI ? GI->GetSubsystem<UTrialRunSubsystem>() : nullptr;
		const TOptional<FClassStarterList> List = WoRGateKit::FindStarterList(GI);
		FString Out = TEXT("[GateKitV5]");
		for (const FGateKitMember &Member : WoRGateKit::GatherMembers(World))
		{
			const FClassDefaultLoadout *Kit = TrialRun ? TrialRun->GetStartKit(Member.Key) : nullptr;
			FStartKitPick Pick = Kit ? WoRGateKit::PickFromKit(*Kit) : List ? WoRGateKit::MakeDefaultPick(Member.Class, *List) : FStartKitPick();
			Pick.ExtraCells = WoRGateKit::GetExtraCells(GI);
			Pick = WoRGateKitV5::FitPickToCells(Member.Class, Pick);  // S-33h-fix: as the screen shows it (UGateKitV5Widget::RefreshData)
			Pick.ExtraItems = WoRGateKit::GetExtraItems(GI);		  // S-76
			const TMap<FCrystalId, int32> Owned = WoRGateKit::GetOwnedItems(World, Member.Key, Pick);  // S-71, S-76: as the screen counts it
			Out += FString::Printf(TEXT("\n%s (%s, %s):%s"), *Member.Name.ToString(), *WoRGameNames::GetCharacterClassName(Member.Class).ToString(),
								   Kit ? TEXT("set") : TEXT("not set"), *WoRGateKitV5::GetOverviewString(Member.Class, Member.InnateElement, Pick, Owned));
		}
		UE_LOG(LogWoRUI, Log, TEXT("%s"), *Out);
	}));

#undef LOCTEXT_NAMESPACE
