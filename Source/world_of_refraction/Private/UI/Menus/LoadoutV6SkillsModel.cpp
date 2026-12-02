#include "UI/Menus/LoadoutV6SkillsModel.h"

#include "Engine/World.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/SpellPoolConstants.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/ElementHelpers.h"
#include "Skills/Definitions/SpellData.h"
#include "WoRGameNames.h"
#include "WoRLog.h"

#define LOCTEXT_NAMESPACE "WoRLoadoutV6Skills"

namespace LoadoutV6SkillsBuild
{
	FLoadoutV6SkillTile MakeTile(USkillDataBase *Skill, const FText &KindLine, int32 Number, int32 Cost)
	{
		FLoadoutV6SkillTile Tile;
		Tile.Skill = Skill;
		// TODO: B-127: the skill's Name becomes FText on the asset.
		Tile.Name = FText::FromString(Skill->Name);
		Tile.KindLine = KindLine;
		Tile.Number = Number;
		Tile.Cost = Cost;
		return Tile;
	}

	// 3_skills.png: "Fire spell · from Garnet"; a gear skill's own element, the piece's name
	FText GetGearKindLine(const USkillDataBase *Skill, const FText &From)
	{
		const USpellData *Spell = Cast<USpellData>(Skill);
		const FText Kind = Spell ? FText::Format(LOCTEXT("GearSpellKind", "{0} spell"), WoRGameNames::GetElementName(Spell->Element)) : LOCTEXT("GearSkillKind", "Skill");
		return FText::Format(LOCTEXT("GearKind", "{0} · from {1}"), Kind, From);
	}

	// bd/: "Destruction spell · cost 1"; §3b, the tab names the school or pool, not the spell's element
	FText GetInnateKindLine(const FText &PlaceWord, int32 Cost)
	{
		return FText::Format(LOCTEXT("InnateKind", "{0} spell · cost {1}"), PlaceWord, Cost);
	}

	int32 GetCost(const USkillDataBase *Skill, int32 Discount)
	{
		return SpellPoolConstants::SpellSlotEffectiveCost(Skill->Tier, Discount);
	}

	FText NoEmptyPlace()
	{
		return LOCTEXT("NoEmptyPlace", "No empty place: pick a numbered one to swap.");
	}

	// the edit that puts Skill (null: nothing) in place Number of the view
	bool MakePlaceEdit(const FLoadoutV6SkillsView &View, int32 Number, USkillDataBase *Skill, FLoadoutV6SkillEdit &OutEdit, FText &OutRefusal);

	// The innate list (a Refractor's school, Broken Darkness's Darkness pool) or an element pool: its own spells, then empty places to 6
	void AddInnatePlaces(FLoadoutV6SkillsView &View, const FCombatLoadout &Loadout, const FLoadoutV6SkillTab &Lit, int32 Discount)
	{
		const bool bPool = Lit.Kind == ELoadoutV6SkillTabKind::Pool;
		if (bPool && Lit.Element != ESpellElement::Darkness)
		{
			View.Pool = Loadout.BDSpellPools.IndexOfByPredicate([&Lit](const FBDElementSpellPool &Pool) { return Pool.Element == Lit.Element; });
		}
		const TArray<USpellData *> &Held = View.Pool != INDEX_NONE ? Loadout.BDSpellPools[View.Pool].Spells : Loadout.InnateSpells;
		for (int32 Index = 0; Index < Held.Num(); ++Index)
		{
			USpellData *Spell = Held[Index];
			if (Spell && (bPool || Spell->GetSchool() == Lit.School))
			{
				FLoadoutV6SkillPlace &Place = View.Places.AddDefaulted_GetRef();
				Place.Skill = Spell;
				Place.Index = Index;
				Place.Cost = GetCost(Spell, Discount);
			}
		}
		while (View.Places.Num() < SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
		{
			View.Places.AddDefaulted();
		}
	}

	// D-301.2b, as FCombatLoadout::GetBDCastPool: the Darkness pool's Generic picks, in pick order, in the pool's free places only
	void AddCopies(FLoadoutV6SkillsView &View, const FCombatLoadout &Loadout, TSet<const USkillDataBase *> &Shown)
	{
		int32 InPool = Shown.Num();
		for (USpellData *Spell : Loadout.InnateSpells)
		{
			if (InPool >= SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
			{
				break;
			}
			if (Spell && Spell->Element == ESpellElement::Generic && !Shown.Contains(Spell))
			{
				++InPool;
				FLoadoutV6SkillTile Copy = MakeTile(Spell, FText::Format(LOCTEXT("CopyKind", "Copy · {0} spell"), View.PlaceWord), InPool, 0);
				Copy.bCopy = true;
				Copy.Refusal = LOCTEXT("CopyRefusal", "A free copy of a Darkness pick: a spell you put in this pool takes its place.");
				View.Tiles.Add(Copy);
				Shown.Add(Spell);
			}
		}
	}

	// A gear list: what the target slot's piece can hold, as v2's choices (D-224: every learned skill, with the reason one can't go)
	void AddGearChoices(FLoadoutV6SkillsView &View, const TArray<UAbilityData *> &LearnedAbilities, const TArray<USpellData *> &LearnedSpells,
						TSet<const USkillDataBase *> &Shown)
	{
		const FLoadoutV6SkillPlace *For = View.Places.IsValidIndex(View.Target - 1) ? &View.Places[View.Target - 1] : View.Places.IsEmpty() ? nullptr : &View.Places[0];
		if (!For || !View.Source.Tabs.IsValidIndex(For->SourceTab) || !View.Source.Tabs[For->SourceTab].Rows.IsValidIndex(For->SourceRow))
		{
			return;
		}
		const FLoadoutSkillTab &Tab = View.Source.Tabs[For->SourceTab];
		for (const FLoadoutScreenChoice &Choice : WoRLoadoutSkills::BuildSkillChoices(View.Source, For->SourceTab, Tab.Rows[For->SourceRow], LearnedAbilities,
																					  LearnedSpells, TArray<UAbilityData *>(), /*bAllLearned=*/true))
		{
			USkillDataBase *Skill = Choice.Row.Skill;
			if (!Skill || Choice.bSlotted || Shown.Contains(Skill))
			{
				continue;
			}
			Shown.Add(Skill);
			FLoadoutV6SkillTile Tile = MakeTile(Skill, GetGearKindLine(Skill, Tab.Title), 0, 0);
			Tile.Refusal = View.Target > 0 ? Choice.Refusal : NoEmptyPlace();
			View.Tiles.Add(Tile);
		}
	}

	// The innate list or a pool: the learned spells of the lit school, or that fit the pool's element, with the points check
	void AddSpellChoices(FLoadoutV6SkillsView &View, const FCombatLoadout &Loadout, const FLoadoutV6SkillTab &Lit, int32 Discount,
						 const TArray<USpellData *> &LearnedSpells, TSet<const USkillDataBase *> &Shown)
	{
		const bool bPool = Lit.Kind == ELoadoutV6SkillTabKind::Pool;
		// as v2: a spell already anywhere in the innate list (or in this pool) isn't offered again
		const TArray<USpellData *> &Held = View.Pool != INDEX_NONE ? Loadout.BDSpellPools[View.Pool].Spells : Loadout.InnateSpells;
		const int32 Replaced = View.Places.IsValidIndex(View.Target - 1) ? View.Places[View.Target - 1].Cost : 0;
		for (USpellData *Spell : LearnedSpells)
		{
			const bool bFits = Spell && (bPool ? ElementHelpers::SpellElementMatchesHost(Spell->Element, Lit.Element) : Spell->GetSchool() == Lit.School);
			if (!bFits || Held.Contains(Spell) || Shown.Contains(Spell))
			{
				continue;
			}
			Shown.Add(Spell);
			const int32 Cost = GetCost(Spell, Discount);
			FLoadoutV6SkillTile Tile = MakeTile(Spell, GetInnateKindLine(View.PlaceWord, Cost), 0, Cost);
			const int32 NewSpent = View.Points - Replaced + Cost;
			// D-240, as v2's BuildSkillChoices (Q-S59): over the budget after a wipe, a swap that spends no more is allowed
			Tile.Refusal = View.Target <= 0									 ? NoEmptyPlace()
						   : NewSpent > View.MaxPoints && NewSpent > View.Points ? FText::Format(LOCTEXT("OverPoints", "Over the points: {0} of {1}."), NewSpent, View.MaxPoints)
																				 : FText::GetEmpty();
			View.Tiles.Add(Tile);
		}
	}
}

FLoadoutV6SkillsView WoRLoadoutV6Skills::BuildView(const FLoadoutV6MemberPages &Pages, int32 WeaponEntry, int32 TabIndex, int32 Armed,
												   const TArray<UAbilityData *> &LearnedAbilities, const TArray<USpellData *> &LearnedSpells)
{
	using namespace LoadoutV6SkillsBuild;
	FLoadoutV6SkillsView View;
	View.Source = Pages.Skills.Source;
	View.bInnate = WeaponEntry == INNATE_ENTRY;
	View.Points = WoRLoadoutV6::GetInnatePoints(Pages);
	View.MaxPoints = View.Source.MaxPoints;
	const int32 Discount = View.Source.Discount;
	if (View.bInnate)
	{
		View.Tabs = WoRLoadoutV6::BuildSkillTabs(Pages.Loadout, Pages.Class, Pages.bBrokenDarkness);
		if (View.Tabs.IsEmpty())
		{
			return View;
		}
		View.Tab = FMath::Clamp(TabIndex, 0, View.Tabs.Num() - 1);
		const FLoadoutV6SkillTab &Lit = View.Tabs[View.Tab];
		View.Title = WoRLoadoutV6::GetInnateName(Pages);
		View.Count = WoRLoadoutV6::GetInnatePointsLine(Pages);
		View.PlaceWord = Lit.Kind == ELoadoutV6SkillTabKind::Pool ? WoRGameNames::GetElementName(Lit.Element) : WoRGameNames::GetSpellSchoolName(Lit.School);
		AddInnatePlaces(View, Pages.Loadout, Lit, Discount);
	}
	else
	{
		const int32 Entry = WoRLoadoutV2Skills::FindEntryFor(Pages.Skills, WeaponEntry);
		if (!Pages.Skills.Entries.IsValidIndex(Entry) || !Pages.Weapons.Entries.IsValidIndex(WeaponEntry))
		{
			return View;
		}
		View.Title = Pages.Weapons.Entries[WeaponEntry].Name;
		View.PlaceWord = LOCTEXT("PlaceSkill", "Skill");
		int32 Filled = 0;
		// a pair's two lists run on, as the overview numbers them (D-211)
		for (const FLoadoutV2SkillRowRef &Ref : WoRLoadoutV2Skills::GetRows(Pages.Skills, Entry))
		{
			if (const FLoadoutScreenRow *Row = WoRLoadoutV2Skills::FindRow(Pages.Skills, Ref))
			{
				FLoadoutV6SkillPlace &Place = View.Places.AddDefaulted_GetRef();
				Place.Skill = Row->Skill;
				Place.SourceTab = Ref.Tab;
				Place.SourceRow = Ref.Row;
				Filled += Row->Skill ? 1 : 0;
			}
		}
		View.Count = FText::Format(LOCTEXT("GearCount", "{0} / {1} skills"), Filled, View.Places.Num());
	}

	// the target: the picked place, else the first empty one (none when every place is full)
	View.Armed = View.Places.IsValidIndex(Armed - 1) && View.Places[Armed - 1].Skill ? Armed : 0;
	View.Target = View.Armed > 0 ? View.Armed : View.Places.IndexOfByPredicate([](const FLoadoutV6SkillPlace &Place) { return !Place.Skill; }) + 1;

	TSet<const USkillDataBase *> Shown;
	for (int32 Index = 0; Index < View.Places.Num(); ++Index)
	{
		const FLoadoutV6SkillPlace &Place = View.Places[Index];
		if (!Place.Skill)
		{
			continue;
		}
		const FText Kind = View.bInnate ? GetInnateKindLine(View.PlaceWord, Place.Cost) : GetGearKindLine(Place.Skill, View.Source.Tabs[Place.SourceTab].Title);
		View.Tiles.Add(MakeTile(Place.Skill, Kind, Index + 1, Place.Cost));
		Shown.Add(Place.Skill);
	}
	if (View.Pool != INDEX_NONE)
	{
		AddCopies(View, Pages.Loadout, Shown);
	}
	if (View.bInnate)
	{
		AddSpellChoices(View, Pages.Loadout, View.Tabs[View.Tab], Discount, LearnedSpells, Shown);
	}
	else
	{
		AddGearChoices(View, LearnedAbilities, LearnedSpells, Shown);
	}

	// named, so the key tokens ({Confirm}) stay for WoRKeyHints::SetHint (an ordered Format reads a name as a position)
	FFormatNamedArguments Args;
	Args.Add(TEXT("Place"), GetPlaceName(View, View.Armed > 0 ? View.Armed : View.Target));
	// an empty list says so once, on the grid's own empty line (step 4 PIE: it showed twice)
	View.Hint = View.Tiles.IsEmpty() ? FText::GetEmpty()
				: View.Armed > 0	 ? FText::Format(LOCTEXT("HintArmed", "{Place} picked: {Confirm} on another puts it there (a numbered one swaps with it); {Confirm} on it again takes it off."), Args)
				: View.Target > 0	 ? FText::Format(LOCTEXT("HintEmpty", "{Place} is empty. {Confirm} puts a skill there; on a numbered one, {Confirm} picks it to swap."), Args)
									 : LOCTEXT("HintFull", "Every place is full. {Confirm} on a numbered one picks it to swap.");
	return View;
}

FLoadoutV6SkillsView WoRLoadoutV6Skills::BuildView(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV6MemberPages &Pages, int32 WeaponEntry,
												   int32 Tab, int32 Armed)
{
	UInventoryComponent *Inventory = nullptr;
	TArray<UAbilityData *> Abilities;
	TArray<USpellData *> Spells;
	if (WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory) && Inventory)
	{
		for (const FAbilityInstance &Instance : Inventory->Abilities.LearnedAbilities)
		{
			Abilities.Add(Instance.Ability);
		}
		for (const FSpellInstance &Instance : Inventory->Spells.LearnedSpells)
		{
			Spells.Add(Instance.Spell);
		}
	}
	return BuildView(Pages, WeaponEntry, Tab, Armed, Abilities, Spells);
}

FText WoRLoadoutV6Skills::GetPlaceName(const FLoadoutV6SkillsView &View, int32 Number)
{
	return FText::Format(LOCTEXT("PlaceName", "{0} {1}"), View.PlaceWord, Number);
}

bool WoRLoadoutV6Skills::MakeEdit(const FLoadoutV6SkillsView &View, const FLoadoutV6SkillTile &Tile, FLoadoutV6SkillEdit &OutEdit, FText &OutRefusal)
{
	OutEdit = FLoadoutV6SkillEdit();
	if (Tile.bCopy || (!Tile.IsPlaced() && !Tile.Refusal.IsEmpty()))
	{
		OutRefusal = Tile.Refusal;
		return false;
	}
	return LoadoutV6SkillsBuild::MakePlaceEdit(View, Tile.IsPlaced() ? Tile.Number : View.Target, Tile.IsPlaced() ? nullptr : Tile.Skill, OutEdit, OutRefusal);
}

bool WoRLoadoutV6Skills::MakeSwap(const FLoadoutV6SkillsView &View, int32 Picked, int32 Other, TArray<FLoadoutV6SkillEdit> &OutEdits, FText &OutRefusal)
{
	OutEdits.Reset();
	if (Picked == Other || !View.Places.IsValidIndex(Picked - 1) || !View.Places.IsValidIndex(Other - 1) || !View.Places[Picked - 1].Skill || !View.Places[Other - 1].Skill)
	{
		OutRefusal = LOCTEXT("SwapNeedsTwo", "Pick two numbered skills to swap.");
		return false;
	}
	OutEdits.SetNum(2);
	return LoadoutV6SkillsBuild::MakePlaceEdit(View, Picked, View.Places[Other - 1].Skill, OutEdits[0], OutRefusal) &&
		   LoadoutV6SkillsBuild::MakePlaceEdit(View, Other, View.Places[Picked - 1].Skill, OutEdits[1], OutRefusal);
}

bool LoadoutV6SkillsBuild::MakePlaceEdit(const FLoadoutV6SkillsView &View, int32 Number, USkillDataBase *Skill, FLoadoutV6SkillEdit &OutEdit, FText &OutRefusal)
{
	if (!View.Places.IsValidIndex(Number - 1))
	{
		OutRefusal = NoEmptyPlace();
		return false;
	}
	const FLoadoutV6SkillPlace &Place = View.Places[Number - 1];
	OutEdit.Skill = Skill;
	OutEdit.Pool = View.Pool;
	if (View.bInnate)
	{
		OutEdit.Tab.List = ELoadoutSkillList::Innate;
		OutEdit.Tab.Title = View.PlaceWord;
		// INDEX_NONE: a new place (PutSkill fills a gap or adds)
		OutEdit.Row.SkillSlot = Place.Index;
		OutEdit.Row.Skill = Place.Skill;
		OutEdit.Row.Cost = Place.Cost;
		return true;
	}
	if (!View.Source.Tabs.IsValidIndex(Place.SourceTab) || !View.Source.Tabs[Place.SourceTab].Rows.IsValidIndex(Place.SourceRow))
	{
		OutRefusal = NoEmptyPlace();
		return false;
	}
	OutEdit.Tab = View.Source.Tabs[Place.SourceTab];
	OutEdit.Row = OutEdit.Tab.Rows[Place.SourceRow];
	return true;
}

bool WoRLoadoutV6Skills::PutEdit(FCombatLoadout &Loadout, ECharacterClass Class, const FLoadoutV6SkillEdit &Edit, FText &OutRefusal)
{
	if (Edit.Pool == INDEX_NONE)
	{
		return WoRLoadoutSkills::PutSkill(Loadout, Class, Edit.Tab, Edit.Row, Edit.Skill, OutRefusal);
	}
	// a Broken Darkness element pool, as PutSkill's innate case (v2 edits no pool)
	if (!Loadout.BDSpellPools.IsValidIndex(Edit.Pool))
	{
		OutRefusal = LOCTEXT("NoPool", "That pool isn't there.");
		return false;
	}
	TArray<USpellData *> &Spells = Loadout.BDSpellPools[Edit.Pool].Spells;
	const int32 Slot = Edit.Row.SkillSlot;
	USpellData *Spell = Cast<USpellData>(Edit.Skill);
	if (Edit.Skill && !Spell)
	{
		OutRefusal = LOCTEXT("NotASpell", "Only a spell goes here.");
		return false;
	}
	if (!Spell)
	{
		if (!Spells.IsValidIndex(Slot) || !Spells[Slot])
		{
			OutRefusal = LOCTEXT("PlaceEmpty", "This place is empty.");
			return false;
		}
		Spells.RemoveAt(Slot);
		return true;
	}
	if (Spells.IsValidIndex(Slot))
	{
		Spells[Slot] = Spell;
	}
	else if (const int32 Gap = Spells.Find(nullptr); Gap != INDEX_NONE)
	{
		Spells[Gap] = Spell;
	}
	else if (Spells.Num() < SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL)
	{
		Spells.Add(Spell);
	}
	else
	{
		OutRefusal = LOCTEXT("PoolFull", "This pool is full.");
		return false;
	}
	return true;
}

FText WoRLoadoutV6Skills::Apply(UWorld *World, const FLoadoutScreenMember &Member, const FLoadoutV6SkillEdit &Edit)
{
	if (Edit.Pool == INDEX_NONE)
	{
		return WoRLoadoutSkills::ApplySkill(World, Member, Edit.Tab, Edit.Row, Edit.Skill);
	}
	return ApplyAll(World, Member, {Edit});
}

FText WoRLoadoutV6Skills::ApplyAll(UWorld *World, const FLoadoutScreenMember &Member, const TArray<FLoadoutV6SkillEdit> &Edits)
{
	UInventoryComponent *Inventory = nullptr;
	ULoadoutComponent *Loadout = WoRLoadoutScreen::FindMemberLoadout(World, Member, Inventory);
	if (!Loadout || !Inventory || !Inventory->SavedLoadouts.IsValidIndex(Inventory->ActiveLoadoutIndex))
	{
		return FText::Format(LOCTEXT("NotHere", "{0} isn't here."), Member.Name);
	}
	const int32 Index = Inventory->ActiveLoadoutIndex;
	FText Refusal;
	FCombatLoadout Probe = Inventory->SavedLoadouts[Index];
	for (const FLoadoutV6SkillEdit &Edit : Edits)
	{
		if (!PutEdit(Probe, Member.Class, Edit, Refusal))
		{
			return Refusal;
		}
	}
	// the rule check (the pool's element, its 6, the D-240 budget) refuses what it newly finds; every edit goes in as one change
	const bool bChanged = Loadout->TryChangeGear(Index, [&Edits, &Member](FCombatLoadout &Changed)
												 {
													 FText Ignored;
													 for (const FLoadoutV6SkillEdit &Edit : Edits)
													 {
														 PutEdit(Changed, Member.Class, Edit, Ignored);
													 }
												 },
												 Refusal);
	if (bChanged && Edits.ContainsByPredicate([](const FLoadoutV6SkillEdit &Edit) { return Edit.Pool == INDEX_NONE; }))
	{
		Inventory->WriteLoadoutToOwned(Index);  // D-224, as ApplySkill
	}
	for (const FLoadoutV6SkillEdit &Edit : Edits)
	{
		UE_CLOG(bChanged, LogWoRLoadout, Log, TEXT("%s: %s %s pool %d place %d"), *Member.Key.ToString(), Edit.Skill ? TEXT("put in") : TEXT("took off"),
				*Edit.Tab.Title.ToString(), Edit.Pool, Edit.Row.SkillSlot);
	}
	return Refusal;
}

TArray<FLoadoutV2DetailLine> WoRLoadoutV6Skills::BuildTileDetails(const FLoadoutV6SkillTile &Tile)
{
	TArray<FLoadoutV2DetailLine> Lines = WoRLoadoutV2Skills::BuildSkillDetails(Tile.Skill, /*bSimple=*/true, Tile.KindLine);
	if (Tile.Cost > 0)
	{
		FLoadoutV2DetailLine &Points = Lines.AddDefaulted_GetRef();
		Points.Kind = ELoadoutV2DetailKind::Stat;
		Points.Label = LOCTEXT("DetailPoints", "Points");
		Points.Value = FText::AsNumber(Tile.Cost);
	}
	return Lines;
}

FString WoRLoadoutV6Skills::GetViewString(const FLoadoutV6SkillsView &View)
{
	TArray<FString> Tabs;
	for (int32 Index = 0; Index < View.Tabs.Num(); ++Index)
	{
		Tabs.Add(Index == View.Tab ? FString::Printf(TEXT("[%s]"), *View.Tabs[Index].Label.ToString()) : View.Tabs[Index].Label.ToString());
	}
	FString Out = FString::Printf(TEXT("%s · %s%s · target %d"), *View.Title.ToString(), *View.Count.ToString(),
								  Tabs.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" · %s"), *FString::Join(Tabs, TEXT(" "))), View.Target);
	for (const FLoadoutV6SkillTile &Tile : View.Tiles)
	{
		Out += FString::Printf(TEXT("\n  %s %s (%s)%s"), Tile.Number > 0 ? *FString::FromInt(Tile.Number) : TEXT("-"), *Tile.Name.ToString(), *Tile.KindLine.ToString(),
							   Tile.bCopy ? TEXT(" copy") : Tile.Refusal.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" locked: %s"), *Tile.Refusal.ToString()));
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
