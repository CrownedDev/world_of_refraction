#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Rings/RingData.h"
#include "WoRGameNames.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/SpellPoolConstants.h"
#include "Skills/Definitions/SpellData.h"
#include "UI/Menus/LoadoutV6Model.h"

namespace
{
	constexpr int32 V6_SKILL_ROWS = 4;
	constexpr int32 V6_SKILL_EP = 25;
	constexpr int32 V6_ITEMS = 3;
	constexpr int32 V6_ITEM_SLOTS = 10;
	constexpr int32 V6_SCHOOLS = 6;
	constexpr int32 V6_FIRE_OWN = 5;

	USpellData *V6Spell(ESpellElement Element, ESpellSchool School = ESpellSchool::Destruction)
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Element = Element;
		Spell->School = School;
		Spell->BaseEnergyCost = V6_SKILL_EP;
		return Spell;
	}

	// The evolution line, then a primary weapon whose tab has two skills in four slots
	void V6Pages(FLoadoutV2WeaponsPage &Weapons, FLoadoutV2SkillsPage &Skills)
	{
		FLoadoutV2Entry &Evolution = Weapons.Entries.AddDefaulted_GetRef();
		Evolution.Kind = ELoadoutV2EntryKind::Evolution;
		Evolution.Place = ELoadoutV2Place::Seat;
		Evolution.Name = FText::FromString(TEXT("Ironheart"));
		FLoadoutV2Entry &Blade = Weapons.Entries.AddDefaulted_GetRef();
		Blade.Kind = ELoadoutV2EntryKind::Weapon;
		Blade.Place = ELoadoutV2Place::Primary;
		Blade.Name = FText::FromString(TEXT("Ashen Blade"));

		FLoadoutSkillsPage Source;
		FLoadoutSkillTab &Tab = Source.Tabs.AddDefaulted_GetRef();
		Tab.List = ELoadoutSkillList::WeaponSkills;
		Tab.Gear.Place = ELoadoutScreenPlace::Primary;
		Tab.Title = Blade.Name;
		Tab.Rows.SetNum(V6_SKILL_ROWS);
		for (int32 Row = 0; Row < 2; ++Row)
		{
			Tab.Rows[Row].Kind = ELoadoutScreenRowKind::Skill;
			Tab.Rows[Row].Name = FText::FromString(Row == 0 ? TEXT("Quick Strike") : TEXT("Cleave"));
			Tab.Rows[Row].Skill = V6Spell(ESpellElement::Generic);
		}
		for (int32 Row = 2; Row < V6_SKILL_ROWS; ++Row)
		{
			Tab.Rows[Row].Kind = ELoadoutScreenRowKind::EmptySkill;
		}
		Tab.Filled = 2;
		Skills = WoRLoadoutV2Skills::Build(Source, Weapons);
	}
}

BEGIN_DEFINE_SPEC(FLoadoutV6ModelSpec, "WoR.UI.LoadoutV6Model", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLoadoutV6ModelSpec)

void FLoadoutV6ModelSpec::Define()
{
	It("S-58: the empty skill slots read as one dim line, with runs", [this]()
	{
		TestTrue(TEXT("none, no line"), WoRLoadoutV6::GetEmptySlotsLine({}).IsEmpty());
		TestEqual(TEXT("one"), WoRLoadoutV6::GetEmptySlotsLine({3}).ToString(), FString(TEXT("Skill slot 3 empty")));
		TestEqual(TEXT("a run"), WoRLoadoutV6::GetEmptySlotsLine({5, 6, 7, 8, 9}).ToString(), FString(TEXT("Skill slots 5 – 9 empty")));
		TestEqual(TEXT("a single and a run"), WoRLoadoutV6::GetEmptySlotsLine({2, 5, 6}).ToString(), FString(TEXT("Skill slots 2, 5 – 6 empty")));
	});

	It("S-58: an entry's chip, its set (pieces, numbered skills, empty slots) and the Items line", [this]()
	{
		FLoadoutV2WeaponsPage Weapons;
		FLoadoutV2SkillsPage Skills;
		V6Pages(Weapons, Skills);
		const FCombatLoadout Loadout;

		TestTrue(TEXT("the evolution line has no chip"), WoRLoadoutV6::GetSkillsChip(Skills, 0).IsEmpty());
		TestEqual(TEXT("the blade's chip"), WoRLoadoutV6::GetSkillsChip(Skills, 1).ToString(), FString(TEXT("Skills 2/4")));

		const FLoadoutV6SetView Generic = WoRLoadoutV6::BuildSetView(Loadout, ECharacterClass::Generic, Weapons, Skills, 1);
		if (!TestEqual(TEXT("Generic: main hand, off hand, two augments"), Generic.Pieces.Num(), 4))
		{
			return;
		}
		TestTrue(TEXT("an empty piece is dim"), Generic.Pieces[1].bEmpty && Generic.Pieces[1].Place.ToString() == TEXT("Off hand"));
		TestEqual(TEXT("a caster has no off hand"), WoRLoadoutV6::BuildSetView(Loadout, ECharacterClass::Caster, Weapons, Skills, 1).Pieces.Num(), 3);
		TestEqual(TEXT("skills line"), Generic.SkillsLine.ToString(), FString(TEXT("Skills 2 / 4")));
		if (!TestEqual(TEXT("two skill lines"), Generic.Skills.Num(), 2))
		{
			return;
		}
		TestEqual(TEXT("numbered from 1"), Generic.Skills[1].Number, 2);
		TestEqual(TEXT("its name"), Generic.Skills[1].Name.ToString(), FString(TEXT("Cleave")));
		TestEqual(TEXT("its source"), Generic.Skills[1].Source.ToString(), FString(TEXT("Ashen Blade")));
		TestEqual(TEXT("its EP"), Generic.Skills[1].EnergyCost, V6_SKILL_EP);
		TestEqual(TEXT("the empty slots"), Generic.EmptySlotsLine.ToString(), FString(TEXT("Skill slots 3 – 4 empty")));
		TestEqual(TEXT("the empty line's number box: the first empty slot (step 2c)"), Generic.FirstEmptyNumber, 3);
		TArray<FString> StatLabels;
		for (const FLoadoutV6Stat &Stat : Generic.Stats)
		{
			StatLabels.Add(Stat.Label.ToString());
		}
		TestEqual(TEXT("an entry with no weapon in it: Element, Cells, Skills; no skill slots line (step 2c)"), FString::Join(StatLabels, TEXT(",")), FString(TEXT("Element,Cells,Skills")));
		TestTrue(TEXT("... no element, no cells, the skills"), Generic.Stats.Num() == 3 && Generic.Stats[0].Value.ToString() == TEXT("None") &&
																	Generic.Stats[1].Value.ToString() == TEXT("0") && Generic.Stats[2].Value.ToString() == TEXT("2 of 4"));

		const FLoadoutV6SetView Evolution = WoRLoadoutV6::BuildSetView(Loadout, ECharacterClass::Generic, Weapons, Skills, 0);
		TestTrue(TEXT("the evolution: its seat, no skills"), Evolution.Pieces.Num() == 1 && Evolution.Skills.IsEmpty() && Evolution.SkillsLine.IsEmpty());
		TestTrue(TEXT("a bad entry is empty"), WoRLoadoutV6::BuildSetView(Loadout, ECharacterClass::Generic, Weapons, Skills, 2).Pieces.IsEmpty());

		Weapons.Items.SetNum(V6_ITEMS);
		Weapons.ItemSlots = V6_ITEM_SLOTS;
		TestEqual(TEXT("Items line"), WoRLoadoutV6::GetItemsLine(Weapons).ToString(), FString(TEXT("Items · 3 of 10")));
	});

	It("S-58 step 2c: a weapon's numbers (Power, Speed, Element, Cells) and every entry's cells add up to the Gear total", [this]()
	{
		constexpr int32 V6_POWER = 12;
		constexpr int32 V6_SPEED = 2;
		UWeaponData *Blade = NewObject<UWeaponData>(GetTransientPackage());
		Blade->Power = V6_POWER;
		Blade->BaseStatBonus.BonusActionSpeed = V6_SPEED;
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon.WeaponEntry.Weapon = Blade;
		Loadout.SecondarySlotType = ESecondarySlotType::Weapon;
		Loadout.SecondaryWeapon.WeaponEntry.Weapon = NewObject<UWeaponData>(GetTransientPackage());
		FRingLoadoutEntry &Ring = Loadout.RingLoadout.AddDefaulted_GetRef();
		Ring.RingEntry.Ring = NewObject<URingData>(GetTransientPackage());
		const FLoadoutV2WeaponsPage Weapons = WoRLoadoutV2::BuildWeaponsPage(Loadout, ECharacterClass::Generic);
		if (!TestEqual(TEXT("two weapons and an adapter"), Weapons.Entries.Num(), 3))
		{
			return;
		}
		int32 Cells = 0;
		for (const FLoadoutV2Entry &Entry : Weapons.Entries)
		{
			const int32 EntryCells = WoRLoadoutV6::GetEntryCells(Loadout, ECharacterClass::Generic, Entry);
			TestTrue(TEXT("each entry costs cells"), EntryCells > 0);
			Cells += EntryCells;
		}
		TestEqual(TEXT("the entries' cells are the Gear total (v2's CellsUsed)"), Cells, Weapons.CellsUsed);

		const FLoadoutV6SetView View = WoRLoadoutV6::BuildSetView(Loadout, ECharacterClass::Generic, Weapons, FLoadoutV2SkillsPage(), 0);
		TArray<FString> Shown;
		for (const FLoadoutV6Stat &Stat : View.Stats)
		{
			Shown.Add(FString::Printf(TEXT("%s=%s"), *Stat.Label.ToString(), *Stat.Value.ToString()));
		}
		TestEqual(TEXT("the main weapon's numbers, in the mockup's order"), FString::Join(Shown, TEXT(",")),
				  FString::Printf(TEXT("Power=%d,Speed=+%d,Element=None,Cells=%d"), V6_POWER, V6_SPEED, WoRLoadoutV6::GetEntryCells(Loadout, ECharacterClass::Generic, Weapons.Entries[0])));
		const FLoadoutV6SetView Plain = WoRLoadoutV6::BuildSetView(Loadout, ECharacterClass::Generic, Weapons, FLoadoutV2SkillsPage(), 1);
		const FLoadoutV6Stat *PlainSpeed = Plain.Stats.FindByPredicate([](const FLoadoutV6Stat &Stat) { return Stat.Label.ToString() == TEXT("Speed"); });
		TestTrue(TEXT("step 3 (2c PIE): a weapon with no speed bonus reads a dash, not 0"), PlainSpeed && PlainSpeed->Value.ToString() == TEXT("—"));
	});

	It("S-58 5b PIE: an evolution's overview row has its element gem and names its crystal once", [this]()
	{
		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Evolution;
		UEvolutionItemData *Ironheart = NewObject<UEvolutionItemData>(GetTransientPackage());
		Ironheart->ItemName = TEXT("Ironheart");
		Ironheart->CrystalType = ECrystalType::Citrine;
		Loadout.PrimaryEvolution.Item = Ironheart;
		Loadout.PrimaryEvolution.Tier = EItemTier::A_Tier;
		const FLoadoutV2WeaponsPage Weapons = WoRLoadoutV2::BuildWeaponsPage(Loadout, ECharacterClass::Caster);
		const TArray<FLoadoutV6Row> Rows = WoRLoadoutV6::BuildOverviewRows(Weapons, FLoadoutV2SkillsPage());
		const FLoadoutV6Row *Row = Rows.FindByPredicate([](const FLoadoutV6Row &Each) { return Each.Kind == ELoadoutV6RowKind::Entry; });
		if (!TestNotNull(TEXT("the evolution row"), Row)) return;
		TestTrue(TEXT("its element gem"), Row->Icon.Kind == ELoadoutV2IconKind::Element && Row->Icon.Element == Ironheart->GetAssociatedElement());
		const FString Crystal = FString::Printf(TEXT("%s (%s)"), *WoRGameNames::GetCrystalTypeName(ECrystalType::Citrine).ToString(), *WoRGameNames::GetTierLetter(EItemTier::A_Tier).ToString());
		const FString Line = Row->Line.ToString();
		TestEqual(TEXT("the kind, then the crystal once, then the element"), Line,
				  FString::Printf(TEXT("Evolution · %s · %s"), *Crystal, *WoRGameNames::GetElementName(Ironheart->GetAssociatedElement()).ToString()));
	});

	It("S-58 step 2: the overview's left list: Gear with its cells, entries with their chips, Add gear, Items, item rows, Add item", [this]()
	{
		FLoadoutV2WeaponsPage Weapons;
		FLoadoutV2SkillsPage Skills;
		V6Pages(Weapons, Skills);
		Weapons.Entries[1].TypeIcon.Name = FText::FromString(TEXT("Dual blade"));
		FLoadoutV2Icon &Crystal = Weapons.Entries[1].SocketBadges.AddDefaulted_GetRef();
		Crystal.Kind = ELoadoutV2IconKind::Element;
		Crystal.Element = ESpellElement::Fire;
		Weapons.CellsUsed = 3;
		Weapons.CellsBudget = 5;
		Weapons.ItemSlots = V6_ITEM_SLOTS;
		FLoadoutV2ItemRow &Potion = Weapons.Items.AddDefaulted_GetRef();
		Potion.Name = FText::FromString(TEXT("Health Potion x3"));
		Potion.PlainName = FText::FromString(TEXT("Health Potion"));
		Potion.Count = V6_ITEMS;
		Potion.Piece.Crystal.Id.Type = ECrystalType::HealthPotion;

		const TArray<FLoadoutV6Row> Rows = WoRLoadoutV6::BuildOverviewRows(Weapons, Skills);
		const TArray<ELoadoutV6RowKind> Kinds = {ELoadoutV6RowKind::GearHeader, ELoadoutV6RowKind::Entry, ELoadoutV6RowKind::Entry, ELoadoutV6RowKind::AddGear,
												 ELoadoutV6RowKind::ItemsHeader, ELoadoutV6RowKind::Item, ELoadoutV6RowKind::AddItem};
		if (!TestEqual(TEXT("seven rows"), Rows.Num(), Kinds.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Kinds.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("row %d's kind"), Index), Rows[Index].Kind == Kinds[Index]);
		}
		TestEqual(TEXT("Gear carries the cells"), Rows[0].Line.ToString(), FString(TEXT("Cells 3/5")));
		TestTrue(TEXT("no chip on the evolution line"), Rows[1].Chip.IsEmpty());
		TestEqual(TEXT("the blade's chip"), Rows[2].Chip.ToString(), FString(TEXT("Skills 2/4")));
		TestEqual(TEXT("the lone blade's line: type, element, active (step 2c: in hand though v2 marks none active)"), Rows[2].Line.ToString(), FString(TEXT("Dual blade · Fire · active")));
		TestTrue(TEXT("... the same in hand Set active reads"), WoRLoadoutV6::IsInHand(Weapons, 1));
		TestFalse(TEXT("the evolution line is never in hand"), WoRLoadoutV6::IsInHand(Weapons, 0));
		TestEqual(TEXT("Gear's cells as diamonds (step 2b), alone: the screen labels them (step 3)"), Rows[0].Chip.ToString(), FString(TEXT("◆◆◆◇◇")));
		TestTrue(TEXT("Add gear dim when nothing can be added"), Rows[3].bDim);
		TestEqual(TEXT("Items header"), Rows[4].Name.ToString(), FString(TEXT("Items")));
		TestEqual(TEXT("Items header's count"), Rows[4].Chip.ToString(), FString(TEXT("1 of 10")));
		TestTrue(TEXT("the item row and its count"), Rows[5].Index == 0 && Rows[5].Line.ToString() == TEXT("x3"));
		TestEqual(TEXT("the count once: not in the name (step 2b)"), Rows[5].Name.ToString(), FString(TEXT("Health Potion")));
		TestFalse(TEXT("Add item lit while the pouch has room"), Rows[6].bDim);
		TestTrue(TEXT("headers aren't rows to land on"), Rows[0].IsHeader() && Rows[4].IsHeader() && !Rows[3].IsHeader());
		TestTrue(TEXT("an item's fallback icon is its effect's (step 2c)"), Rows[5].FallbackIcon.Kind == EWoRIconKind::Effect);

		// step 2c: with two weapons v2's mark rules; an adapter has its word and element, never active
		FLoadoutV2Entry &Second = Weapons.Entries.AddDefaulted_GetRef();
		Second.Kind = ELoadoutV2EntryKind::Weapon;
		Second.Place = ELoadoutV2Place::Secondary;
		Second.bActive = true;
		FLoadoutV2Entry &Ring = Weapons.Entries.AddDefaulted_GetRef();
		Ring.Kind = ELoadoutV2EntryKind::Adapter;
		Ring.Place = ELoadoutV2Place::Adapter;
		FLoadoutV2Icon &RingCrystal = Ring.SocketBadges.AddDefaulted_GetRef();
		RingCrystal.Kind = ELoadoutV2IconKind::Element;
		RingCrystal.Element = ESpellElement::Water;
		TestFalse(TEXT("the blade not in hand when the other weapon is"), WoRLoadoutV6::IsInHand(Weapons, 1));
		TestTrue(TEXT("the other weapon in hand"), WoRLoadoutV6::IsInHand(Weapons, 2));
		const TArray<FLoadoutV6Row> Again = WoRLoadoutV6::BuildOverviewRows(Weapons, Skills);
		if (TestTrue(TEXT("four entries"), Again.Num() > 4 && Again[4].Kind == ELoadoutV6RowKind::Entry))
		{
			TestEqual(TEXT("the blade not active"), Again[2].Line.ToString(), FString(TEXT("Dual blade · Fire · not active")));
			TestEqual(TEXT("the adapter's line"), Again[4].Line.ToString(), FString(TEXT("Adapter · Water")));
		}
	});

	It("S-58 (BUILD.md 3b): the skills view's tab row by class", [this]()
	{
		FCombatLoadout Loadout;
		Loadout.InnateSpells = {V6Spell(ESpellElement::Generic), V6Spell(ESpellElement::Generic, ESpellSchool::Restoration), V6Spell(ESpellElement::Darkness)};
		TestTrue(TEXT("Generic: no tab row"), WoRLoadoutV6::BuildSkillTabs(Loadout, ECharacterClass::Generic, false).IsEmpty());
		TestTrue(TEXT("Resonator: no tab row"), WoRLoadoutV6::BuildSkillTabs(Loadout, ECharacterClass::Resonator, false).IsEmpty());

		const TArray<FLoadoutV6SkillTab> Schools = WoRLoadoutV6::BuildSkillTabs(Loadout, ECharacterClass::Caster, false);
		if (!TestEqual(TEXT("Refractor: every school"), Schools.Num(), V6_SCHOOLS))
		{
			return;
		}
		TestEqual(TEXT("Destruction first, with its space used"), Schools[0].Label.ToString(), FString(TEXT("Destruction 2/6")));
		TestEqual(TEXT("an empty school still shows"), Schools[3].Used, 0);

		FBDElementSpellPool &Fire = Loadout.BDSpellPools.AddDefaulted_GetRef();
		Fire.Element = ESpellElement::Fire;
		for (int32 Index = 0; Index < V6_FIRE_OWN; ++Index)
		{
			Fire.Spells.Add(V6Spell(ESpellElement::Fire));
		}
		Loadout.BDSpellPools.AddDefaulted_GetRef().Element = ESpellElement::Water;
		FBDElementSpellPool &Earth = Loadout.BDSpellPools.AddDefaulted_GetRef();
		Earth.Element = ESpellElement::Earth;
		for (int32 Index = 0; Index < SpellPoolConstants::MAX_EQUIPPED_SLOT_POOL; ++Index)
		{
			Earth.Spells.Add(V6Spell(ESpellElement::Earth));
		}
		const TArray<FLoadoutV6SkillTab> Pools = WoRLoadoutV6::BuildSkillTabs(Loadout, ECharacterClass::Caster, true);
		if (!TestEqual(TEXT("Broken Darkness: Darkness, then each pool"), Pools.Num(), 1 + Loadout.BDSpellPools.Num()))
		{
			return;
		}
		TestEqual(TEXT("Darkness counts its own"), Pools[0].Label.ToString(), FString(TEXT("Darkness 3/6")));
		TestEqual(TEXT("Fire counts its own, not the copies"), Pools[1].Label.ToString(), FString(TEXT("Fire 5/6")));
		TestEqual(TEXT("D-301.2b: copies fill only Fire's free place"), Pools[1].Copies, 1);
		TestEqual(TEXT("both Generic spells copied into the empty Water pool"), Pools[2].Copies, 2);
		TestEqual(TEXT("a full pool takes no copies"), Pools[3].Copies, 0);
		TestTrue(TEXT("pools, not schools"), Pools[2].Kind == ELoadoutV6SkillTabKind::Pool && Pools[2].Element == ESpellElement::Water);
	});

	It("S-58 step 4: a Refractor's Innate row first under Gear, its D-240 points and its set; Broken Darkness counts its pools", [this]()
	{
		constexpr int32 Budget = 24;
		FLoadoutV6MemberPages Pages;
		Pages.Class = ECharacterClass::Caster;
		Pages.Weapons.bHasInnate = true;
		Pages.Weapons.InnateElement = ESpellElement::Fire;
		Pages.Skills.Source.MaxPoints = Budget;
		Pages.Loadout.InnateSpells = {V6Spell(ESpellElement::Fire), V6Spell(ESpellElement::Fire, ESpellSchool::Enhancement)};
		TArray<FLoadoutV6Row> Rows = WoRLoadoutV6::BuildOverviewRows(Pages);
		if (!TestTrue(TEXT("the Innate row right under Gear"), Rows.Num() > 1 && Rows[1].Kind == ELoadoutV6RowKind::Innate))
		{
			return;
		}
		// two F-tier spells cost 1 point each (SPELL_SLOT_COST[0]); six schools of 6
		TestEqual(TEXT("its name"), Rows[1].Name.ToString(), FString(TEXT("Innate: Fire")));
		TestEqual(TEXT("its points"), Rows[1].Line.ToString(), FString(TEXT("Refractions · 2 / 24 points")));
		TestEqual(TEXT("its chip counts every school's room"), Rows[1].Chip.ToString(), FString(TEXT("Skills 2/36")));
		TestEqual(TEXT("the skills view's points line"), WoRLoadoutV6::GetInnatePointsLine(Pages).ToString(), FString(TEXT("Innate · 2 / 24 points")));
		const FLoadoutV6SetView Set = WoRLoadoutV6::BuildInnateSetView(Pages);
		if (TestEqual(TEXT("both spells numbered"), Set.Skills.Num(), 2))
		{
			TestEqual(TEXT("the school is the source"), Set.Skills[1].Source.ToString(), FString(TEXT("Enhancement")));
			TestEqual(TEXT("numbered from 1"), Set.Skills[1].Number, 2);
		}

		Pages.bBrokenDarkness = true;
		FBDElementSpellPool &Fire = Pages.Loadout.BDSpellPools.AddDefaulted_GetRef();
		Fire.Element = ESpellElement::Fire;
		Fire.Spells.Add(V6Spell(ESpellElement::Fire));
		TestEqual(TEXT("D-240 / CL-35: a pool's spell uses points too"), WoRLoadoutV6::GetInnatePoints(Pages), 3);
		TestEqual(TEXT("Crown's name for its row"), WoRLoadoutV6::GetInnateName(Pages).ToString(), FString(TEXT("Innate: Broken")));
		TestEqual(TEXT("Broken Darkness's sources are its pools"), WoRLoadoutV6::BuildInnateSetView(Pages).Skills.Last().Source.ToString(), FString(TEXT("Fire")));

		Pages.Class = ECharacterClass::Generic;
		Pages.bBrokenDarkness = false;
		TestFalse(TEXT("a Generic member has no Innate row"),
				  WoRLoadoutV6::BuildOverviewRows(Pages).ContainsByPredicate([](const FLoadoutV6Row &Row) { return Row.Kind == ELoadoutV6RowKind::Innate; }));
	});
}

#endif
