// LoadoutV2SkillsModel.cpp

#include "UI/Menus/LoadoutV2SkillsModel.h"

#include "Algo/Count.h"
#include "Combat/TargetType.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Effects/EffectText.h"
#include "WoRGameNames.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV2Skills"

namespace
{
	ELoadoutScreenPlace ToScreenPlace(ELoadoutV2Place Place)
	{
		switch (Place)
		{
		case ELoadoutV2Place::Primary:
			return ELoadoutScreenPlace::Primary;
		case ELoadoutV2Place::Secondary:
			return ELoadoutScreenPlace::Secondary;
		case ELoadoutV2Place::Adapter:
			return ELoadoutScreenPlace::Adapter;
		case ELoadoutV2Place::Seat:
		default:
			return ELoadoutScreenPlace::None;
		}
	}

	/** The Skills page's tab for a Weapons tab entry: its weapon's or adapter's list. */
	int32 FindTab(const FLoadoutSkillsPage &Source, const FLoadoutV2Entry &Entry)
	{
		const ELoadoutScreenPlace Place = ToScreenPlace(Entry.Place);
		for (int32 Index = 0; Index < Source.Tabs.Num(); ++Index)
		{
			const FLoadoutSkillTab &Tab = Source.Tabs[Index];
			if (Tab.List == ELoadoutSkillList::Innate || Tab.Gear.Place != Place)
			{
				continue;
			}
			if (Place != ELoadoutScreenPlace::Adapter || Tab.Gear.AdapterIndex == Entry.AdapterIndex)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	void AddDetail(TArray<FLoadoutV2DetailLine> &Lines, ELoadoutV2DetailKind Kind, const FText &Label, const FText &Value, int32 Depth = 0)
	{
		FLoadoutV2DetailLine Line;
		Line.Kind = Kind;
		Line.Label = Label;
		Line.Value = Value;
		Line.Depth = Depth;
		Lines.Add(MoveTemp(Line));
	}

	FText GetTargetsText(const USkillDataBase &Skill)
	{
		switch (Skill.TargetCount)
		{
		case ETargetCount::All:
			return LOCTEXT("TargetsAll", "All");
		case ETargetCount::Double:
			return LOCTEXT("TargetsTwo", "Two");
		case ETargetCount::Single:
		default:
			return LOCTEXT("TargetsOne", "One");
		}
	}
}

FLoadoutV2SkillsPage WoRLoadoutV2Skills::Build(const FLoadoutSkillsPage &Source, const FLoadoutV2WeaponsPage &Weapons)
{
	FLoadoutV2SkillsPage Page;
	Page.Source = Source;
	for (int32 WeaponIndex = 0; WeaponIndex < Weapons.Entries.Num(); ++WeaponIndex)
	{
		const FLoadoutV2Entry &Weapon = Weapons.Entries[WeaponIndex];
		if (Weapon.Kind == ELoadoutV2EntryKind::Evolution)
		{
			continue; // the character's evolution has no skill slots
		}
		const int32 Tab = FindTab(Source, Weapon);
		if (Tab == INDEX_NONE)
		{
			continue;
		}
		FLoadoutV2SkillEntry Entry;
		Entry.Name = Weapon.Name;
		Entry.WeaponEntry = WeaponIndex;
		Entry.Tabs.Add(Tab);
		Entry.Filled = Source.Tabs[Tab].Filled;
		Entry.Total = Source.Tabs[Tab].Rows.Num();
		Entry.Header = FText::Format(LOCTEXT("EntryHeader", "{0} \u00B7 {1}/{2} skills"), Weapon.Name, Entry.Filled, Entry.Total);
		Page.Entries.Add(MoveTemp(Entry));
	}
	FLoadoutV2SkillEntry Innate;
	Innate.bInnate = true;
	Innate.Name = LOCTEXT("InnateSpells", "Innate spells");
	for (int32 Index = 0; Index < Source.Tabs.Num(); ++Index)
	{
		if (Source.Tabs[Index].List == ELoadoutSkillList::Innate)
		{
			Innate.Tabs.Add(Index);
			Innate.Filled += Source.Tabs[Index].Filled;
			Innate.Total += Source.Tabs[Index].Rows.Num();
		}
	}
	if (!Innate.Tabs.IsEmpty())
	{
		Innate.Header = FText::Format(LOCTEXT("InnateHeader", "Innate spells \u00B7 {0}/{1} points"), Source.Points, Source.MaxPoints);
		Page.Entries.Add(MoveTemp(Innate));
	}
	return Page;
}

int32 WoRLoadoutV2Skills::FindEntryFor(const FLoadoutV2SkillsPage &Page, int32 WeaponEntry)
{
	if (WeaponEntry == INDEX_NONE)
	{
		return INDEX_NONE; // Innate spells stands for no Weapons entry
	}
	return Page.Entries.IndexOfByPredicate([WeaponEntry](const FLoadoutV2SkillEntry &Entry) { return Entry.WeaponEntry == WeaponEntry; });
}

TArray<FLoadoutV2SkillRowRef> WoRLoadoutV2Skills::GetRows(const FLoadoutV2SkillsPage &Page, int32 Entry)
{
	TArray<FLoadoutV2SkillRowRef> Rows;
	if (!Page.Entries.IsValidIndex(Entry))
	{
		return Rows;
	}
	for (const int32 Tab : Page.Entries[Entry].Tabs)
	{
		if (!Page.Source.Tabs.IsValidIndex(Tab))
		{
			continue;
		}
		for (int32 Row = 0; Row < Page.Source.Tabs[Tab].Rows.Num(); ++Row)
		{
			Rows.Add({Tab, Row, false, Entry});
		}
	}
	return Rows;
}

TArray<FLoadoutV2SkillRowRef> WoRLoadoutV2Skills::GetShownRows(const FLoadoutV2SkillsPage &Page, int32 Entry)
{
	TArray<FLoadoutV2SkillRowRef> Shown;
	const TArray<FLoadoutV2SkillRowRef> All = GetRows(Page, Entry);
	if (All.IsEmpty())
	{
		return Shown;
	}
	const bool bPerSchool = Page.Entries[Entry].bInnate; // a school's picker offers only its school
	FLoadoutV2SkillRowRef Add;
	Add.bAdd = true;
	Add.Entry = Entry;
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		const FLoadoutV2SkillRowRef &Ref = All[Index];
		if (Add.Tab == INDEX_NONE)
		{
			Add.Tab = Ref.Tab; // an Add line with no free slot still belongs to its tab
		}
		const FLoadoutScreenRow *Row = FindRow(Page, Ref);
		if (Row && Row->Skill)
		{
			Shown.Add(Ref);
		}
		else if (Add.Row == INDEX_NONE)
		{
			Add.Row = Ref.Row; // the first free slot is the one Add fills
		}
		const bool bTabEnds = !All.IsValidIndex(Index + 1) || All[Index + 1].Tab != Ref.Tab;
		if (bPerSchool && bTabEnds)
		{
			Shown.Add(Add);
			Add = FLoadoutV2SkillRowRef();
			Add.bAdd = true;
			Add.Entry = Entry;
		}
	}
	if (!bPerSchool)
	{
		Shown.Add(Add);
	}
	return Shown;
}

TArray<FLoadoutV2SkillRowRef> WoRLoadoutV2Skills::GetSectionRows(const FLoadoutV2SkillsPage &Page, const TSet<int32> &ClosedEntries)
{
	TArray<FLoadoutV2SkillRowRef> Rows;
	for (int32 Entry = 0; Entry < Page.Entries.Num(); ++Entry)
	{
		FLoadoutV2SkillRowRef Header;
		Header.Entry = Entry;
		Header.bHeader = true;
		Rows.Add(Header);
		if (!ClosedEntries.Contains(Entry))
		{
			Rows.Append(GetShownRows(Page, Entry));
		}
	}
	return Rows;
}

FText WoRLoadoutV2Skills::GetAddRowLine(const FLoadoutV2SkillsPage &Page, int32 Entry, const FLoadoutV2SkillRowRef &Add)
{
	TArray<FLoadoutV2SkillRowRef> Counted = GetRows(Page, Entry);
	const bool bSchool = Page.Entries.IsValidIndex(Entry) && Page.Entries[Entry].bInnate && Page.Source.Tabs.IsValidIndex(Add.Tab);
	if (bSchool)
	{
		Counted.RemoveAll([&Add](const FLoadoutV2SkillRowRef &Ref) { return Ref.Tab != Add.Tab; });
	}
	const int32 Free = Algo::CountIf(Counted, [&Page](const FLoadoutV2SkillRowRef &Ref)
									 {
										 const FLoadoutScreenRow *Row = FindRow(Page, Ref);
										 return !Row || !Row->Skill;
									 });
	const FText Count = Free > 0 ? FText::Format(LOCTEXT("AddSkillFree", "{0} of {1} free"), Free, Counted.Num())
								 : FText::Format(LOCTEXT("AddSkillFull", "all {0} slots used"), Counted.Num());
	return bSchool ? FText::Format(LOCTEXT("AddSkillSchool", "{0} \u00B7 {1}"), Page.Source.Tabs[Add.Tab].Title, Count) : Count;
}

int32 WoRLoadoutV2Skills::GetSlotNumber(const FLoadoutV2SkillsPage &Page, int32 Entry, const FLoadoutV2SkillRowRef &Slot)
{
	const int32 Index = GetRows(Page, Entry).IndexOfByPredicate([&Slot](const FLoadoutV2SkillRowRef &Ref) { return Ref.Tab == Slot.Tab && Ref.Row == Slot.Row; });
	return Index == INDEX_NONE ? INDEX_NONE : Index + 1;
}

int32 WoRLoadoutV2Skills::FindShownLine(const TArray<FLoadoutV2SkillRowRef> &Shown, const FLoadoutV2SkillRowRef &Slot)
{
	return Shown.IndexOfByPredicate([&Slot](const FLoadoutV2SkillRowRef &Ref) { return !Ref.bAdd && Ref.Tab == Slot.Tab && Ref.Row == Slot.Row; });
}

const FLoadoutScreenRow *WoRLoadoutV2Skills::FindRow(const FLoadoutV2SkillsPage &Page, const FLoadoutV2SkillRowRef &Ref)
{
	return Page.Source.Tabs.IsValidIndex(Ref.Tab) && Page.Source.Tabs[Ref.Tab].Rows.IsValidIndex(Ref.Row) ? &Page.Source.Tabs[Ref.Tab].Rows[Ref.Row] : nullptr;
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV2Skills::BuildSkillDetails(const USkillDataBase *Skill, bool bSimple, const FText &KindLine)
{
	TArray<FLoadoutV2DetailLine> Lines;
	if (!Skill)
	{
		return Lines;
	}
	// TODO: B-127: the skill's Name becomes FText on the asset.
	AddDetail(Lines, ELoadoutV2DetailKind::Piece, FText::FromString(Skill->Name), WoRGameNames::GetTierLetter(Skill->Tier));
	// B-487b's header, as a piece on the Weapons tab: the kind on a quiet line, then the name and its tier badge.
	Lines[0].TypeName = KindLine;
	Lines[0].bHasTier = true;
	Lines[0].Tier = Skill->Tier;
	AddDetail(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("EP", "EP"), FText::AsNumber(Skill->BaseEnergyCost));
	if (Skill->BaseDamage > 0)
	{
		AddDetail(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("Power", "Power"), FText::AsNumber(Skill->BaseDamage));
	}
	AddDetail(Lines, ELoadoutV2DetailKind::Stat, LOCTEXT("Targets", "Targets"), GetTargetsText(*Skill));
	const TArray<FSkillEffect> Effects = Skill->GetAllEffects();
	if (bSimple)
	{
		for (const FText &Short : EffectText::BuildShortForm(Effects, EEffectTextSource::Skill))
		{
			AddDetail(Lines, ELoadoutV2DetailKind::Effect, FText::GetEmpty(), Short);
		}
		return Lines;
	}
	for (const FEffectTextLine &Line : EffectText::BuildTree(Effects, EEffectTextSource::Skill))
	{
		AddDetail(Lines, ELoadoutV2DetailKind::Effect, FText::GetEmpty(), Line.Text, Line.Depth);
	}
	return Lines;
}

TArray<FLoadoutScreenDetail> WoRLoadoutV2Skills::BuildEntryFacts(const FLoadoutV2SkillsPage &Page, int32 Entry)
{
	TArray<FLoadoutScreenDetail> Facts;
	if (!Page.Entries.IsValidIndex(Entry))
	{
		return Facts;
	}
	const FLoadoutV2SkillEntry &Shown = Page.Entries[Entry];
	Facts.Add({LOCTEXT("FactSlots", "Slots"), FText::AsNumber(Shown.Total)});
	Facts.Add({LOCTEXT("FactUsed", "Used"), FText::AsNumber(Shown.Filled)});
	Facts.Add({LOCTEXT("FactFree", "Free"), FText::AsNumber(Shown.Total - Shown.Filled)});
	if (Shown.bInnate)
	{
		Facts.Add({LOCTEXT("FactPoints", "Points"), FText::Format(LOCTEXT("FactPointsValue", "{0} / {1}"), Page.Source.Points, Page.Source.MaxPoints)});
	}
	return Facts;
}

FString WoRLoadoutV2Skills::GetSkillsString(const FLoadoutV2SkillsPage &Page)
{
	TArray<FString> Lines;
	for (int32 Entry = 0; Entry < Page.Entries.Num(); ++Entry)
	{
		TArray<FString> Rows;
		for (const FLoadoutV2SkillRowRef &Ref : GetRows(Page, Entry))
		{
			const FLoadoutScreenRow *Row = FindRow(Page, Ref);
			Rows.Add(Row && Row->Skill ? Row->Name.ToString() : TEXT("(empty)"));
		}
		Lines.Add(FString::Printf(TEXT("%s: %s"), *Page.Entries[Entry].Header.ToString(), *FString::Join(Rows, TEXT(", "))));
	}
	return FString::Printf(TEXT("[LoadoutV2 Skills] %s"), Lines.IsEmpty() ? TEXT("no entries") : *FString::Join(Lines, TEXT(" | ")));
}

#undef LOCTEXT_NAMESPACE
