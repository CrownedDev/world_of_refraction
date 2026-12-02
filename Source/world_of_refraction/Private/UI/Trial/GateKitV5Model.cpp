// S-33 step 1

#include "UI/Trial/GateKitV5Model.h"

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
#include "UI/Trial/GateKitModel.h"
#include "UI/WoRIconTable.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRGateKitV5"

namespace GateKitV5Build
{
	// A Generic's one weapon set, a Resonator's ring by its pick index, a Caster's innate spells
	constexpr int32 WEAPON_ENTRY = 0;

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
	const FLoadoutClassLimits Limits = LoadoutClassTable::Get(Class);
	switch (Class)
	{
	case ECharacterClass::Generic:
		return Pick.Weapon ? Limits.WeaponCost : 0;
	case ECharacterClass::Resonator:
		return Pick.Adapters.FilterByPredicate([](const TObjectPtr<URingData> &Ring) { return Ring != nullptr; }).Num() * Limits.AdapterCost;
	default:
		return 0;  // a Caster's spells cost points, not cells (D-240)
	}
}

int32 WoRGateKitV5::GetItemCount(const FCrystalId &Item, const TMap<FCrystalId, int32> &Owned)
{
	const int32 *Have = Owned.Find(Item);
	return FMath::Min(StartKitRules::GetStartItemCap(Item.Tier), Have ? *Have : 0);
}

TArray<FLoadoutV6Row> WoRGateKitV5::BuildOverviewRows(ECharacterClass Class, ESpellElement InnateElement, const FStartKitPick &Pick, const TMap<FCrystalId, int32> &Owned)
{
	using namespace GateKitV5Build;
	TArray<FLoadoutV6Row> Rows;
	FLoadoutV6Row &Gear = Rows.AddDefaulted_GetRef();
	Gear.Kind = ELoadoutV6RowKind::GearHeader;
	Gear.Name = LOCTEXT("GearHeader", "Gear");
	const int32 Used = GetCellsUsed(Class, Pick);
	Gear.Line = FText::Format(LOCTEXT("GearCells", "Cells {0}/{1}"), Used, LoadoutConstants::LOADOUT_TOTAL_BUDGET);
	FString Diamonds;  // glyphs only, as Loadout v6's Gear line (D-061)
	for (int32 Cell = 0; Cell < LoadoutConstants::LOADOUT_TOTAL_BUDGET; ++Cell)
	{
		Diamonds += Cell < Used ? TEXT("◆") : TEXT("◇");
	}
	Gear.Chip = FText::AsCultureInvariant(Diamonds);

	if (Class == ECharacterClass::Generic && Pick.Weapon)
	{
		FLoadoutV6Row &Row = Rows.AddDefaulted_GetRef();
		Row.Kind = ELoadoutV6RowKind::Entry;
		Row.Index = WEAPON_ENTRY;
		Row.Name = FText::FromString(Pick.Weapon->GetDisplayName());
		Row.Icon.Kind = ELoadoutV2IconKind::WeaponType;
		Row.Icon.WeaponType = Pick.Weapon->WeaponType;
		Row.Icon.Name = WoRGameNames::GetHeldWeaponTypeName(Pick.Weapon);
		// "kind · element": a start weapon has no crystal yet, so no element
		Row.Line = WoRGameNames::GetHeldWeaponTypeName(Pick.Weapon);
		Row.Chip = MakeChip(LOCTEXT("SkillsChip", "Skills {0}/{1}"), CountFilled(Pick.Skills), StartKitRules::GENERIC_SKILLS);
	}
	else if (Class == ECharacterClass::Resonator)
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
	else if (Class == ECharacterClass::Caster)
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
	// TODO: S-33 (D-293.1): open while cells are left, once cells buy starting gear; today a class's start gear is fixed (D-288)
	AddGear.bDim = true;
	AddGear.Line = Class == ECharacterClass::Caster ? LOCTEXT("AddGearCaster", "No gear needed: your spells come from your innate element")
												   : LOCTEXT("AddGearLater", "More starting gear comes later");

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
		const int32 Count = GetItemCount(Item, Owned);
		// a saved pick spent since: the run starts with none of it (MakeStartKit keeps the pick)
		Row.Line = Count > 0 ? FText::Format(LOCTEXT("ItemLine", "x{0} of max {1} · from your inventory"), Count, StartKitRules::GetStartItemCap(Item.Tier))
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
	if (Class == ECharacterClass::Generic && Pick.Weapon)
	{
		// TODO: S-33 (D-293.1 point 4): the off hand and augments are picked here once a Generic start set has them; shown empty until then
		AddPiece(View, LOCTEXT("PlaceMainHand", "Main hand"), FText::FromString(Pick.Weapon->GetDisplayName()));
		AddPiece(View, LOCTEXT("PlaceOffHand", "Off hand"), FText::GetEmpty());
		AddPiece(View, LOCTEXT("PlaceAugment", "Augment"), FText::GetEmpty());
		AddPiece(View, LOCTEXT("PlaceAugment", "Augment"), FText::GetEmpty());
		AddStats(View, WoRLoadoutV2::BuildWeaponDetails(AsOwned(Pick.Weapon), /*bSimple=*/true));
		View.Stats.Add({LOCTEXT("StatElement", "Element"), WoRGameNames::GetElementName(ESpellElement::None)});
		View.Stats.Add({LOCTEXT("StatCells", "Cells"), FText::AsNumber(Limits.WeaponCost)});
		const FText Source = FText::FromString(Pick.Weapon->GetDisplayName());
		AddSkills<UAbilityData>(View, Pick.Skills, StartKitRules::GENERIC_SKILLS, [&Source](const UAbilityData *) { return Source; });
		return View;
	}
	URingData *Ring = Class == ECharacterClass::Resonator && Pick.Adapters.IsValidIndex(Row.Index) ? Pick.Adapters[Row.Index].Get() : nullptr;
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
		return Class == ECharacterClass::Resonator ? Row.Index : 0;  // a Generic's weapon row; a Resonator's ring rows by pick
	default:
		return 0;
	}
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
		const UPoolSubsystem *Pool = GI ? GI->GetSubsystem<UPoolSubsystem>() : nullptr;
		const TOptional<FClassStarterList> List = WoRGateKit::FindStarterList(GI);
		FString Out = TEXT("[GateKitV5]");
		for (const FGateKitMember &Member : WoRGateKit::GatherMembers(World))
		{
			const FClassDefaultLoadout *Kit = TrialRun ? TrialRun->GetStartKit(Member.Key) : nullptr;
			const FStartKitPick Pick = Kit ? WoRGateKit::PickFromKit(*Kit) : List ? WoRGateKit::MakeDefaultPick(Member.Class, *List) : FStartKitPick();
			const TMap<FCrystalId, int32> Owned = Pool ? Pool->GetPouch(Member.Key).Stacks : TMap<FCrystalId, int32>();
			Out += FString::Printf(TEXT("\n%s (%s, %s):%s"), *Member.Name.ToString(), *WoRGameNames::GetCharacterClassName(Member.Class).ToString(),
								   Kit ? TEXT("set") : TEXT("not set"), *WoRGateKitV5::GetOverviewString(Member.Class, Member.InnateElement, Pick, Owned));
		}
		UE_LOG(LogWoRUI, Log, TEXT("%s"), *Out);
	}));

#undef LOCTEXT_NAMESPACE
