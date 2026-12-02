#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/SpellPoolConstants.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "UI/Menus/LoadoutV6SkillsModel.h"

namespace
{
	constexpr int32 V6S_GEAR_ROWS = 4;
	constexpr int32 V6S_PLACED = 2;
	constexpr int32 V6S_BUDGET = 3;
	constexpr int32 V6S_FIRE_OWN = 5;

	USpellData *V6SSpell(ESpellElement Element, ESpellSchool School = ESpellSchool::Destruction, EItemTier Tier = EItemTier::F_Tier)
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Element = Element;
		Spell->School = School;
		Spell->Tier = Tier;
		return Spell;
	}

	// A Generic member: one weapon entry whose list has two skills in four slots
	FLoadoutV6MemberPages V6SGearPages()
	{
		FLoadoutV6MemberPages Pages;
		FLoadoutV2Entry &Blade = Pages.Weapons.Entries.AddDefaulted_GetRef();
		Blade.Kind = ELoadoutV2EntryKind::Weapon;
		Blade.Name = FText::FromString(TEXT("Ashen Blade"));
		FLoadoutSkillsPage Source;
		FLoadoutSkillTab &Tab = Source.Tabs.AddDefaulted_GetRef();
		Tab.List = ELoadoutSkillList::WeaponSkills;
		Tab.Gear.Place = ELoadoutScreenPlace::Primary;
		// as BuildSkillsPage's FSkillGearHost::FromWeapon: an ability needs a weapon host (D-224)
		Tab.Host.Kind = ESkillGearKind::Weapon;
		Tab.Title = Blade.Name;
		Tab.Rows.SetNum(V6S_GEAR_ROWS);
		for (int32 Row = 0; Row < V6S_GEAR_ROWS; ++Row)
		{
			Tab.Rows[Row].SkillSlot = Row;
			Tab.Rows[Row].Kind = Row < V6S_PLACED ? ELoadoutScreenRowKind::Skill : ELoadoutScreenRowKind::EmptySkill;
			Tab.Rows[Row].Skill = Row < V6S_PLACED ? NewObject<UAbilityData>(GetTransientPackage()) : nullptr;
		}
		Tab.Filled = V6S_PLACED;
		Pages.Skills = WoRLoadoutV2Skills::Build(Source, Pages.Weapons);
		return Pages;
	}

	FLoadoutV6MemberPages V6SRefractorPages()
	{
		FLoadoutV6MemberPages Pages;
		Pages.Class = ECharacterClass::Caster;
		Pages.Weapons.bHasInnate = true;
		Pages.Weapons.InnateElement = ESpellElement::Fire;
		Pages.Skills.Source.MaxPoints = V6S_BUDGET;
		Pages.Loadout.InnateSpells = {V6SSpell(ESpellElement::Fire), V6SSpell(ESpellElement::Fire)};
		return Pages;
	}

	int32 V6STabFor(const FLoadoutV6SkillsView &View, ESpellSchool School)
	{
		return View.Tabs.IndexOfByPredicate([School](const FLoadoutV6SkillTab &Tab) { return Tab.Kind == ELoadoutV6SkillTabKind::School && Tab.School == School; });
	}
}

BEGIN_DEFINE_SPEC(FLoadoutV6SkillsModelSpec, "WoR.UI.LoadoutV6Skills", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLoadoutV6SkillsModelSpec)

void FLoadoutV6SkillsModelSpec::Define()
{
	It("S-58 step 4 (3b, Generic): an entry's list, no tabs, the placed ones numbered, A puts in the first empty slot or the picked one", [this]()
	{
		const FLoadoutV6MemberPages Pages = V6SGearPages();
		UAbilityData *Learned = NewObject<UAbilityData>(GetTransientPackage());
		const FLoadoutV6SkillsView View = WoRLoadoutV6Skills::BuildView(Pages, 0, 0, 0, {Learned}, {});
		TestTrue(TEXT("Generic: no tab row"), View.Tabs.IsEmpty());
		TestEqual(TEXT("the count"), View.Count.ToString(), FString(TEXT("2 / 4 skills")));
		TestEqual(TEXT("the first empty slot is the target"), View.Target, V6S_PLACED + 1);
		if (!TestEqual(TEXT("the two placed, then the learned one"), View.Tiles.Num(), V6S_PLACED + 1))
		{
			return;
		}
		TestEqual(TEXT("placed ones carry their number"), View.Tiles[1].Number, 2);
		TestTrue(TEXT("the learned one isn't in"), View.Tiles[2].Number == 0 && View.Tiles[2].Refusal.IsEmpty());
		TestEqual(TEXT("from the piece"), View.Tiles[2].KindLine.ToString(), FString(TEXT("Skill · from Ashen Blade")));
		FLoadoutV6SkillEdit Edit;
		FText Refusal;
		TestTrue(TEXT("A puts it in"), WoRLoadoutV6Skills::MakeEdit(View, View.Tiles[2], Edit, Refusal));
		TestTrue(TEXT("into slot 3 of the entry's list"), Edit.Tab.List == ELoadoutSkillList::WeaponSkills && Edit.Row.SkillSlot == V6S_PLACED && Edit.Skill == Learned);

		const FLoadoutV6SkillsView Picked = WoRLoadoutV6Skills::BuildView(Pages, 0, 0, 1, {Learned}, {});
		TestEqual(TEXT("a numbered one picked: it's the target"), Picked.Target, 1);
		TestTrue(TEXT("A swaps it in"), WoRLoadoutV6Skills::MakeEdit(Picked, Picked.Tiles[2], Edit, Refusal) && Edit.Row.SkillSlot == 0);
		TestTrue(TEXT("A on a placed one takes it off"), WoRLoadoutV6Skills::MakeEdit(Picked, Picked.Tiles[0], Edit, Refusal) && !Edit.Skill && Edit.Row.SkillSlot == 0);
		TestEqual(TEXT("an empty picked number is ignored"), WoRLoadoutV6Skills::BuildView(Pages, 0, 0, V6S_GEAR_ROWS, {Learned}, {}).Armed, 0);
	});

	It("S-58 step 4 (3b, Refractor): school tabs, the D-240 points line and check, A adds to the school or swaps", [this]()
	{
		FLoadoutV6MemberPages Pages = V6SRefractorPages();
		USpellData *Cheap = V6SSpell(ESpellElement::Fire);
		USpellData *Dear = V6SSpell(ESpellElement::Fire, ESpellSchool::Destruction, EItemTier::E_Tier);
		USpellData *OtherSchool = V6SSpell(ESpellElement::Fire, ESpellSchool::Enhancement);
		const TArray<USpellData *> Learned = {Cheap, Dear, OtherSchool};
		const FLoadoutV6SkillsView First = WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, 0, 0, {}, Learned);
		const int32 Destruction = V6STabFor(First, ESpellSchool::Destruction);
		if (!TestTrue(TEXT("every school is a tab"), First.Tabs.Num() == 6 && Destruction != INDEX_NONE))
		{
			return;
		}
		const FLoadoutV6SkillsView View = WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, Destruction, 0, {}, Learned);
		TestEqual(TEXT("the title"), View.Title.ToString(), FString(TEXT("Innate: Fire")));
		TestEqual(TEXT("the points line"), View.Count.ToString(), FString(TEXT("Innate · 2 / 3 points")));
		TestEqual(TEXT("six places"), View.Places.Num(), SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL);
		if (!TestEqual(TEXT("two placed, two learned of this school"), View.Tiles.Num(), 4))
		{
			return;
		}
		TestEqual(TEXT("the kind line names the school and the cost"), View.Tiles[2].KindLine.ToString(), FString(TEXT("Destruction spell · cost 1")));
		TestTrue(TEXT("1 more point fits the 3"), View.Tiles[2].Refusal.IsEmpty());
		TestEqual(TEXT("2 more points don't"), View.Tiles[3].Refusal.ToString(), FString(TEXT("Over the points: 4 of 3.")));
		TestEqual(TEXT("the target's name"), WoRLoadoutV6Skills::GetPlaceName(View, View.Target).ToString(), FString(TEXT("Destruction 3")));
		TestEqual(TEXT("the hint keeps its key tokens"), View.Hint.ToString(),
				  FString(TEXT("Destruction 3 is empty. {Confirm} puts a skill there; on a numbered one, {Confirm} picks it to swap.")));

		FLoadoutV6SkillEdit Edit;
		FText Refusal;
		FCombatLoadout Changed = Pages.Loadout;
		TestTrue(TEXT("A adds it"), WoRLoadoutV6Skills::MakeEdit(View, View.Tiles[2], Edit, Refusal) &&
										 WoRLoadoutV6Skills::PutEdit(Changed, Pages.Class, Edit, Refusal));
		TestTrue(TEXT("a new innate place"), Changed.InnateSpells.Num() == 3 && Changed.InnateSpells.Last() == Cheap);

		const FLoadoutV6SkillsView Picked = WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, Destruction, 1, {}, Learned);
		TestTrue(TEXT("a swap that frees a point: the dear one fits now"), Picked.Tiles[3].Refusal.IsEmpty());
		Changed = Pages.Loadout;
		TestTrue(TEXT("A swaps it into place 1"), WoRLoadoutV6Skills::MakeEdit(Picked, Picked.Tiles[3], Edit, Refusal) &&
													   WoRLoadoutV6Skills::PutEdit(Changed, Pages.Class, Edit, Refusal));
		TestTrue(TEXT("place 1 holds it"), Changed.InnateSpells.Num() == 2 && Changed.InnateSpells[0] == Dear);
		Changed = Pages.Loadout;
		TestTrue(TEXT("A on a placed one takes it off"), WoRLoadoutV6Skills::MakeEdit(Picked, Picked.Tiles[1], Edit, Refusal) &&
															 WoRLoadoutV6Skills::PutEdit(Changed, Pages.Class, Edit, Refusal));
		TestEqual(TEXT("one left"), Changed.InnateSpells.Num(), 1);

		// S-58 3c (step 4 PIE check 50): with place 1 picked, A on place 2 swaps the two
		Changed = Pages.Loadout;
		TArray<FLoadoutV6SkillEdit> Swap;
		TestTrue(TEXT("a swap is two edits"), WoRLoadoutV6Skills::MakeSwap(Picked, 1, 2, Swap, Refusal) && Swap.Num() == 2 &&
												  WoRLoadoutV6Skills::PutEdit(Changed, Pages.Class, Swap[0], Refusal) &&
												  WoRLoadoutV6Skills::PutEdit(Changed, Pages.Class, Swap[1], Refusal));
		TestTrue(TEXT("the two traded places"), Changed.InnateSpells.Num() == 2 && Changed.InnateSpells[0] == Pages.Loadout.InnateSpells[1] &&
													Changed.InnateSpells[1] == Pages.Loadout.InnateSpells[0]);
		TestFalse(TEXT("a place can't swap with itself"), WoRLoadoutV6Skills::MakeSwap(Picked, 1, 1, Swap, Refusal));
	});

	It("S-58 step 4 (3b, Broken Darkness): pool tabs, D-301.2b copies only in free places, A puts a spell in a pool", [this]()
	{
		FLoadoutV6MemberPages Pages = V6SRefractorPages();
		Pages.bBrokenDarkness = true;
		Pages.Weapons.InnateElement = ESpellElement::Darkness;
		Pages.Skills.Source.MaxPoints = SpellPoolConstants::BD_SPELL_BUDGET;
		USpellData *FirstPick = V6SSpell(ESpellElement::Generic);
		USpellData *SecondPick = V6SSpell(ESpellElement::Generic);
		Pages.Loadout.InnateSpells = {FirstPick, SecondPick, V6SSpell(ESpellElement::Darkness)};
		FBDElementSpellPool &Fire = Pages.Loadout.BDSpellPools.AddDefaulted_GetRef();
		Fire.Element = ESpellElement::Fire;
		for (int32 Index = 0; Index < V6S_FIRE_OWN; ++Index)
		{
			Fire.Spells.Add(V6SSpell(ESpellElement::Fire));
		}
		Pages.Loadout.BDSpellPools.AddDefaulted_GetRef().Element = ESpellElement::Water;
		USpellData *NewFire = V6SSpell(ESpellElement::Fire);
		const TArray<USpellData *> Learned = {NewFire, V6SSpell(ESpellElement::Earth)};

		const FLoadoutV6SkillsView Darkness = WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, 0, 0, {}, Learned);
		TestEqual(TEXT("Darkness first"), Darkness.PlaceWord.ToString(), FString(TEXT("Darkness")));
		TestEqual(TEXT("the pools count toward the points"), Darkness.Count.ToString(), FString(TEXT("Innate · 8 / 48 points")));
		TestFalse(TEXT("the picks themselves are no copies"), Darkness.Tiles.ContainsByPredicate([](const FLoadoutV6SkillTile &Tile) { return Tile.bCopy; }));

		const FLoadoutV6SkillsView FireView = WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, 1, 0, {}, Learned);
		if (!TestEqual(TEXT("5 own, 1 copy, the learned Fire spell (not the Earth one)"), FireView.Tiles.Num(), V6S_FIRE_OWN + 2))
		{
			return;
		}
		const FLoadoutV6SkillTile &Copy = FireView.Tiles[V6S_FIRE_OWN];
		TestTrue(TEXT("the first pick's copy in the free place"), Copy.bCopy && Copy.Skill == FirstPick && Copy.Number == V6S_FIRE_OWN + 1);
		FLoadoutV6SkillEdit Edit;
		FText Refusal;
		TestFalse(TEXT("a copy can't be moved"), WoRLoadoutV6Skills::MakeEdit(FireView, Copy, Edit, Refusal));
		FCombatLoadout Changed = Pages.Loadout;
		TestTrue(TEXT("A puts the new spell in the pool"), WoRLoadoutV6Skills::MakeEdit(FireView, FireView.Tiles.Last(), Edit, Refusal) &&
																WoRLoadoutV6Skills::PutEdit(Changed, Pages.Class, Edit, Refusal));
		TestTrue(TEXT("the Fire pool, not the innate list"), Changed.BDSpellPools[0].Spells.Num() == SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL && Changed.InnateSpells.Num() == 3);

		// S-58 3c: a swap inside a pool trades the two pool places, the innate list untouched
		FCombatLoadout Swapped = Pages.Loadout;
		TArray<FLoadoutV6SkillEdit> Swap;
		TestTrue(TEXT("pool places 1 and 2 swap"), WoRLoadoutV6Skills::MakeSwap(FireView, 1, 2, Swap, Refusal) &&
													   WoRLoadoutV6Skills::PutEdit(Swapped, Pages.Class, Swap[0], Refusal) &&
													   WoRLoadoutV6Skills::PutEdit(Swapped, Pages.Class, Swap[1], Refusal));
		const TArray<USpellData *> &Before = Pages.Loadout.BDSpellPools[0].Spells;
		TestTrue(TEXT("they traded in the pool"), Swapped.BDSpellPools[0].Spells[0] == Before[1] && Swapped.BDSpellPools[0].Spells[1] == Before[0] &&
													  Swapped.InnateSpells == Pages.Loadout.InnateSpells);
		TestFalse(TEXT("a copy's place isn't a numbered skill to swap"), WoRLoadoutV6Skills::MakeSwap(FireView, 1, Copy.Number, Swap, Refusal));
		Pages.Loadout = Changed;
		TestFalse(TEXT("a full pool shows no copies"), WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, 1, 0, {}, {}).Tiles.ContainsByPredicate(
														   [](const FLoadoutV6SkillTile &Tile) { return Tile.bCopy; }));

		const FLoadoutV6SkillsView Water = WoRLoadoutV6Skills::BuildView(Pages, WoRLoadoutV6Skills::INNATE_ENTRY, 2, 0, {}, {});
		TestTrue(TEXT("both picks copied into the empty pool, in pick order"), Water.Tiles.Num() == 2 && Water.Tiles[1].Skill == SecondPick && Water.Tiles[1].Number == 2);
	});
}

#endif
