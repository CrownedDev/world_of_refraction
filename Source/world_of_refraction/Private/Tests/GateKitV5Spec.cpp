// S-33 step 1: the Gate Starting equipment v5 model (run/gate/kit/v5/BUILD.md) over today's start-kit rules

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Equipment/Crystals/ItemIdentity.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/WornGear.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "UI/Trial/GateKitModel.h"
#include "UI/Trial/GateKitV5Model.h"
#include "Loadout/WeaponSetRules.h"

BEGIN_DEFINE_SPEC(FGateKitV5Spec, "WoR.UI.GateKitV5", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FStartKitPick Pick;
	TMap<FCrystalId, int32> Owned;

	const FLoadoutV6Row *FindRow(const TArray<FLoadoutV6Row> &Rows, ELoadoutV6RowKind Kind, int32 Nth = 0)
	{
		for (const FLoadoutV6Row &Row : Rows)
		{
			if (Row.Kind == Kind && Nth-- == 0)
			{
				return &Row;
			}
		}
		return nullptr;
	}

	template <typename T>
	T *NewNamed(const TCHAR *Name)
	{
		T *Asset = NewObject<T>(GetTransientPackage());
		Asset->Name = Name;
		return Asset;
	}
END_DEFINE_SPEC(FGateKitV5Spec)

void FGateKitV5Spec::Define()
{
	BeforeEach([this]()
	{
		Pick = FStartKitPick();
		Owned.Reset();
	});

	It("shows a Generic's weapon set: its cells, Skills n/m, the set's pieces and numbered skills", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Starter Sword"));
		Sword->WeaponType = EWeaponType::Sword;
		Pick.Weapon = Sword;
		Pick.Skills = {NewNamed<UAbilityData>(TEXT("Slash")), nullptr};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);

		const int32 WeaponCells = LoadoutClassTable::Get(ECharacterClass::Generic).WeaponCost;
		TestEqual(TEXT("the weapon's cells"), WoRGateKitV5::GetCellsUsed(ECharacterClass::Generic, Pick), WeaponCells);
		const FLoadoutV6Row *Gear = FindRow(Rows, ELoadoutV6RowKind::GearHeader);
		TestTrue(TEXT("Gear is the first row"), Gear == &Rows[0]);
		TestEqual(TEXT("D-306: one diamond per cell of the budget, 1 with no rank bought"), Gear ? Gear->Chip.ToString().Len() : 0, StartKitRules::GATE_BASE_CELLS);
		TestTrue(TEXT("D-306: the sword spends the only cell, so + Add gear dims"), FindRow(Rows, ELoadoutV6RowKind::AddGear) && FindRow(Rows, ELoadoutV6RowKind::AddGear)->bDim);
		Pick.ExtraCells = LoadoutConstants::LOADOUT_TOTAL_BUDGET - StartKitRules::GATE_BASE_CELLS;  // every Starting Cells rank bought
		const TArray<FLoadoutV6Row> FullRows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *FullGear = FindRow(FullRows, ELoadoutV6RowKind::GearHeader);
		TestEqual(TEXT("every rank bought: the class's full budget"), FullGear ? FullGear->Chip.ToString().Len() : 0, LoadoutConstants::LOADOUT_TOTAL_BUDGET);

		const FLoadoutV6Row *Entry = FindRow(Rows, ELoadoutV6RowKind::Entry);
		if (!TestNotNull(TEXT("the weapon entry"), Entry))
		{
			return;
		}
		TestEqual(TEXT("its name"), Entry->Name.ToString(), FString(TEXT("Starter Sword")));
		TestEqual(TEXT("one of two skills picked"), Entry->Chip.ToString(), FString::Printf(TEXT("Skills 1/%d"), StartKitRules::GENERIC_SKILLS));
		const FLoadoutV6Row *AddGear = FindRow(FullRows, ELoadoutV6RowKind::AddGear);
		// S-33f (D-293.1): cells buy starting gear; a ring still fits a Generic's cells left
		TestTrue(TEXT("+ Add gear is open while the cells buy more gear"), AddGear && !AddGear->bDim);

		const FLoadoutV6SetView View = WoRGateKitV5::BuildSetView(ECharacterClass::Generic, ESpellElement::None, Pick, *Entry);
		TestEqual(TEXT("Main hand, Off hand, Augment, Augment"), View.Pieces.Num(), 4);
		TestTrue(TEXT("the main hand holds the sword, the rest are empty"), View.Pieces.Num() == 4 && !View.Pieces[0].bEmpty && View.Pieces[1].bEmpty && View.Pieces[2].bEmpty && View.Pieces[3].bEmpty);
		TestTrue(TEXT("skill 1 is Slash, from the sword"), View.Skills.Num() == 1 && View.Skills[0].Number == 1 && View.Skills[0].Name.ToString() == TEXT("Slash") &&
															 View.Skills[0].Source.ToString() == TEXT("Starter Sword"));
		TestEqual(TEXT("the empty slot's line"), View.EmptySlotsLine.ToString(), FString(TEXT("Skill slot 2 empty")));
		TestTrue(TEXT("the numbers list the cells"), View.Stats.ContainsByPredicate([WeaponCells](const FLoadoutV6Stat &Stat)
			{ return Stat.Label.ToString() == TEXT("Cells") && Stat.Value.ToString() == FString::FromInt(WeaponCells); }));
	});

	It("shows each of a Resonator's rings as a set with its crystal place", [this]()
	{
		Pick.Adapters = {NewNamed<URingData>(TEXT("Ring A")), NewNamed<URingData>(TEXT("Ring B"))};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Resonator, ESpellElement::None, Pick, Owned);
		TestEqual(TEXT("two adapters' cells"), WoRGateKitV5::GetCellsUsed(ECharacterClass::Resonator, Pick), 2 * LoadoutClassTable::Get(ECharacterClass::Resonator).AdapterCost);
		const FLoadoutV6Row *Second = FindRow(Rows, ELoadoutV6RowKind::Entry, 1);
		if (!TestNotNull(TEXT("the second ring's entry"), Second))
		{
			return;
		}
		TestEqual(TEXT("its pick index"), Second->Index, 1);
		const FLoadoutV6SetView View = WoRGateKitV5::BuildSetView(ECharacterClass::Resonator, ESpellElement::None, Pick, *Second);
		TestTrue(TEXT("Adapter: Ring B, Crystal empty"), View.Pieces.Num() == 2 && View.Pieces[0].Name.ToString() == TEXT("Ring B") && View.Pieces[1].bEmpty);
	});

	It("shows a Caster's Innate entry first with its spells numbered and no gear cells", [this]()
	{
		Pick.Spells = {NewNamed<USpellData>(TEXT("Ember")), NewNamed<USpellData>(TEXT("Flare"))};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Caster, ESpellElement::Fire, Pick, Owned);
		TestEqual(TEXT("spells cost no cells"), WoRGateKitV5::GetCellsUsed(ECharacterClass::Caster, Pick), 0);
		if (!TestTrue(TEXT("the Innate entry right under Gear"), Rows.Num() > 1 && Rows[1].Kind == ELoadoutV6RowKind::Innate))
		{
			return;
		}
		TestEqual(TEXT("Innate: Fire"), Rows[1].Name.ToString(), FString(TEXT("Innate: Fire")));
		TestEqual(TEXT("two of three spells"), Rows[1].Chip.ToString(), FString::Printf(TEXT("Spells 2/%d"), StartKitRules::REFRACTOR_SPELLS));
		const FLoadoutV6Row *AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		TestTrue(TEXT("+ Add gear is locked, saying why"), AddGear && AddGear->bDim && !AddGear->Line.IsEmpty());
		const FLoadoutV6SetView View = WoRGateKitV5::BuildSetView(ECharacterClass::Caster, ESpellElement::Fire, Pick, Rows[1]);
		TestTrue(TEXT("no pieces, the spells numbered 1 and 2"), View.Pieces.IsEmpty() && View.Skills.Num() == 2 && View.Skills[1].Number == 2);
		TestEqual(TEXT("slot 3 empty"), View.EmptySlotsLine.ToString(), FString(TEXT("Skill slot 3 empty")));
	});

	It("shows a picked item's count capped by its tier and by what is owned, and hides + Add item when the slots are full", [this]()
	{
		const FCrystalId Potion(ECrystalType::HealthPotion, EItemTier::F_Tier);
		const FCrystalId Rare(ECrystalType::EnergyPotion, EItemTier::S_Tier);
		Owned.Add(Potion, 1);
		Owned.Add(Rare, 5);
		TestEqual(TEXT("owned 1 of a cap 3: brings 1"), WoRGateKitV5::GetItemCount(Potion, Owned), 1);
		TestEqual(TEXT("owned 5 of an S cap: brings the cap"), WoRGateKitV5::GetItemCount(Rare, Owned), StartKitRules::GetStartItemCap(EItemTier::S_Tier));

		Pick.Items = {Potion};
		TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Item = FindRow(Rows, ELoadoutV6RowKind::Item);
		TestTrue(TEXT("the line reads x1 of max 3"), Item && Item->Line.ToString().StartsWith(FString::Printf(TEXT("x1 of max %d"), StartKitRules::START_ITEM_CAP_F)));
		TestNotNull(TEXT("+ Add item while a slot is free"), FindRow(Rows, ELoadoutV6RowKind::AddItem));

		Pick.Items = {Potion, Rare};
		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		TestNull(TEXT("no + Add item when full"), FindRow(Rows, ELoadoutV6RowKind::AddItem));

		Owned.Remove(Potion);
		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		Item = FindRow(Rows, ELoadoutV6RowKind::Item);
		TestTrue(TEXT("a pick no longer owned reads none left, dim"), Item && Item->bDim && Item->Line.ToString() == TEXT("None left in your inventory"));
		const FLoadoutV6Row *Header = FindRow(Rows, ELoadoutV6RowKind::ItemsHeader);
		TestEqual(TEXT("Items · 2 of 2 slots"), Header ? Header->Chip.ToString() : FString(), FString::Printf(TEXT("2 of %d slots"), StartKitRules::STARTER_ITEM_KINDS));
	});

	It("S-33 step 3: a Generic's gear view lists the starter weapons for Main hand, ticks the one in the set, and a new one keeps only its skills", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Sword"));
		Sword->WeaponType = EWeaponType::Sword;
		UWeaponData *Axe = NewNamed<UWeaponData>(TEXT("Axe"));
		Axe->WeaponType = EWeaponType::Axe;
		UAbilityData *Slash = NewNamed<UAbilityData>(TEXT("Slash"));
		Slash->RequiredWeaponType = EWeaponType::Sword;
		UAbilityData *Chop = NewNamed<UAbilityData>(TEXT("Chop"));
		Chop->RequiredWeaponType = EWeaponType::Axe;
		FClassStarterList List;
		List.Weapons = {Sword, Axe};
		List.Abilities = {Slash, Chop};
		Pick.Weapon = Sword;
		Pick.Skills = {Slash};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Entry = FindRow(Rows, ELoadoutV6RowKind::Entry);
		if (!TestNotNull(TEXT("the weapon entry"), Entry))
		{
			return;
		}
		const TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, *Entry);
		TestTrue(TEXT("Main hand filled; Off hand, Augment, Augment dim"), Tabs.Num() == 4 && !Tabs[0].bEmpty && Tabs[1].bEmpty && Tabs[2].bEmpty && Tabs[3].bEmpty);
		TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *Entry, ELoadoutV6GearSlot::MainHand);
		TestTrue(TEXT("both starter weapons, the sword ticked"), Tiles.Num() == 2 && Tiles[0].bInSet && !Tiles[1].bInSet);
		TestTrue(TEXT("no off hand choices: these starter weapons can't pair (single only)"), WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *Entry, ELoadoutV6GearSlot::OffHand).IsEmpty());
		TestFalse(TEXT("putting in the one in the set changes nothing"), WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *Entry, ELoadoutV6GearSlot::MainHand, Tiles[0]));
		TestTrue(TEXT("the axe goes in"), WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *Entry, ELoadoutV6GearSlot::MainHand, Tiles[1]));
		TestTrue(TEXT("the axe in hand with the axe's skill only"), Pick.Weapon == Axe && Pick.Skills.Num() == 1 && Pick.Skills[0] == Chop);
		const TArray<FLoadoutV6Stat> Stats = WoRGateKitV5::BuildTileStats(ECharacterClass::Generic, Tiles[1], ELoadoutV6GearSlot::MainHand);
		TestTrue(TEXT("its numbers list Speed and Cells"), Stats.ContainsByPredicate([](const FLoadoutV6Stat &Stat) { return Stat.Label.ToString() == TEXT("Speed"); }) &&
															 Stats.ContainsByPredicate([](const FLoadoutV6Stat &Stat) { return Stat.Label.ToString() == TEXT("Cells"); }));
	});

	It("S-33 step 3: a ring's gear view swaps that ring only; the Innate entry has no gear view", [this]()
	{
		URingData *RingA = NewNamed<URingData>(TEXT("Ring A"));
		URingData *RingB = NewNamed<URingData>(TEXT("Ring B"));
		FClassStarterList List;
		List.Adapters = {RingA, RingB};
		Pick.Adapters = {RingA, RingA};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Resonator, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Second = FindRow(Rows, ELoadoutV6RowKind::Entry, 1);
		if (!TestNotNull(TEXT("the second ring"), Second))
		{
			return;
		}
		const TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildGearTabs(ECharacterClass::Resonator, Pick, *Second);
		TestTrue(TEXT("Adapter, Crystal (dim)"), Tabs.Num() == 2 && Tabs[0].Slot == ELoadoutV6GearSlot::Adapter && Tabs[1].bEmpty);
		const TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Resonator, List, Pick, *Second, ELoadoutV6GearSlot::Adapter);
		TestTrue(TEXT("put in Ring B"), Tiles.Num() == 2 && WoRGateKitV5::PutPiece(Pick, ECharacterClass::Resonator, List, *Second, ELoadoutV6GearSlot::Adapter, Tiles[1]));
		TestTrue(TEXT("only the second ring changed"), Pick.Adapters[0] == RingA && Pick.Adapters[1] == RingB);

		Pick = FStartKitPick();
		const TArray<FLoadoutV6Row> CasterRows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Caster, ESpellElement::Fire, Pick, Owned);
		const FLoadoutV6Row *Innate = FindRow(CasterRows, ELoadoutV6RowKind::Innate);
		TestTrue(TEXT("no tabs for the Innate entry"), Innate && WoRGateKitV5::BuildGearTabs(ECharacterClass::Caster, Pick, *Innate).IsEmpty());
	});

	It("S-33 step 4: a weapon set's skills view lists the skills its weapon slots, numbered; A fills an empty place and swaps a numbered one", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Sword"));
		Sword->WeaponType = EWeaponType::Sword;
		UAbilityData *Slash = NewNamed<UAbilityData>(TEXT("Slash"));
		Slash->RequiredWeaponType = EWeaponType::Sword;
		UAbilityData *Parry = NewNamed<UAbilityData>(TEXT("Parry"));
		Parry->RequiredWeaponType = EWeaponType::Sword;
		UAbilityData *Chop = NewNamed<UAbilityData>(TEXT("Chop"));
		Chop->RequiredWeaponType = EWeaponType::Axe;
		FClassStarterList List;
		List.Weapons = {Sword};
		List.Abilities = {Slash, Chop, Parry};
		Pick.Weapon = Sword;
		Pick.Skills = {Slash};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Entry = FindRow(Rows, ELoadoutV6RowKind::Entry);
		if (!TestNotNull(TEXT("the weapon entry"), Entry))
		{
			return;
		}
		const TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildSkillTabs(ECharacterClass::Generic, Pick, *Entry);
		TestTrue(TEXT("Skill 1 filled, Skill 2 dim"), Tabs.Num() == StartKitRules::GENERIC_SKILLS && Tabs[0].Label.ToString() == TEXT("Skill 1") && !Tabs[0].bEmpty && Tabs[1].bEmpty);
		TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildSkillTiles(ECharacterClass::Generic, List, Pick, *Entry);
		if (!TestTrue(TEXT("the sword's two skills, not the axe's; Slash is number 1"), Tiles.Num() == 2 && Tiles[0].Skill == Slash && Tiles[0].Number == 1 &&
															 Tiles[1].Skill == Parry && Tiles[1].Number == 0))
		{
			return;
		}
		TestEqual(TEXT("its kind line names the weapon"), Tiles[1].KindLine.ToString(), FString(TEXT("Skill · from Sword")));
		TestTrue(TEXT("its numbers list EP"), WoRGateKitV5::BuildSkillStats(Tiles[1]).ContainsByPredicate([](const FLoadoutV6Stat &Stat) { return Stat.Label.ToString() == TEXT("EP"); }));

		TestTrue(TEXT("Parry goes in Skill 2"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, *Entry, 1, Tiles[1]));
		TestTrue(TEXT("Slash, Parry"), Pick.Skills.Num() == 2 && Pick.Skills[0] == Slash && Pick.Skills[1] == Parry);
		Tiles = WoRGateKitV5::BuildSkillTiles(ECharacterClass::Generic, List, Pick, *Entry);
		TestFalse(TEXT("Parry in its own place changes nothing"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, *Entry, 1, Tiles[1]));
		TestTrue(TEXT("Parry swaps into Skill 1"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, *Entry, 0, Tiles[1]));
		TestTrue(TEXT("Parry, Slash"), Pick.Skills.Num() == 2 && Pick.Skills[0] == Parry && Pick.Skills[1] == Slash);
		TestFalse(TEXT("no place past the weapon's skills"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, *Entry, StartKitRules::GENERIC_SKILLS, Tiles[0]));
		TestFalse(TEXT("the axe's skill is no choice here"), WoRGateKitV5::BuildSkillTiles(ECharacterClass::Generic, List, Pick, *Entry).ContainsByPredicate([Chop](const FGateKitV5Tile &Tile) { return Tile.Skill == Chop; }));
	});

	It("S-33f step 3: a set's skill places and choices are the whole set's; its gem's place takes its element; a piece out drops what no longer fits", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Sword"));
		Sword->WeaponType = EWeaponType::Sword;
		Sword->Tier = EItemTier::F_Tier;
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const ESpellElement GemElement = ItemIdentity::GetElement(Garnet);
		UAbilityData *Slash = NewNamed<UAbilityData>(TEXT("Slash"));
		Slash->RequiredWeaponType = EWeaponType::Sword;
		UAbilityData *Flame = NewNamed<UAbilityData>(TEXT("Flame"));
		Flame->RequiredWeaponType = EWeaponType::Sword;
		Flame->Element = GemElement;
		UAbilityData *Splash = NewNamed<UAbilityData>(TEXT("Splash"));
		Splash->RequiredWeaponType = EWeaponType::Sword;
		Splash->Element = GemElement == ESpellElement::Water ? ESpellElement::Fire : ESpellElement::Water;
		FClassStarterList List;
		List.Weapons = {Sword};
		List.Abilities = {Slash, Flame, Splash};
		Pick.Weapon = Sword;
		Pick.Skills = {Splash, Slash};  // D-305: an F starting set's two tier places, so the gem's place comes next
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Entry = FindRow(Rows, ELoadoutV6RowKind::Entry);
		if (!TestNotNull(TEXT("the weapon entry"), Entry))
		{
			return;
		}
		const FLoadoutV6Row Set = *Entry;
		const int32 Alone = UClassDefaultLoadoutData::GetStartSetSkillSlots(Pick);
		TestEqual(TEXT("D-305: an F starting set has the floor's places"), Alone, WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS);
		TestEqual(TEXT("an F sword alone: one tab per place"), WoRGateKitV5::BuildSkillTabs(ECharacterClass::Generic, Pick, Set).Num(), Alone);
		TestEqual(TEXT("the chip counts the set's places"), Set.Chip.ToString(), FString::Printf(TEXT("Skills %d/%d"), Pick.Skills.Num(), Alone));
		FStartKitPick OldSave = Pick;
		OldSave.Skills.Add(Flame);
		const TArray<FLoadoutV6Row> OldRows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, OldSave, Owned);
		const FLoadoutV6Row *OldEntry = FindRow(OldRows, ELoadoutV6RowKind::Entry);
		TestEqual(TEXT("S-71: an old save's extra skill counts as the places, never past them"), OldEntry ? OldEntry->Chip.ToString() : FString(),
				  FString::Printf(TEXT("Skills %d/%d"), Alone, Alone));

		Pick.Crystal = Garnet;
		const int32 WithGem = UClassDefaultLoadoutData::GetStartSetSkillSlots(Pick);
		TestTrue(TEXT("the gem adds a place"), WithGem > Alone && WoRGateKitV5::BuildSkillTabs(ECharacterClass::Generic, Pick, Set).Num() == WithGem);
		TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildSkillTiles(ECharacterClass::Generic, List, Pick, Set);
		const FGateKitV5Tile *FlameTile = Tiles.FindByPredicate([Flame](const FGateKitV5Tile &Tile) { return Tile.Skill == Flame; });
		const FGateKitV5Tile *SplashTile = Tiles.FindByPredicate([Splash](const FGateKitV5Tile &Tile) { return Tile.Skill == Splash; });
		if (!TestTrue(TEXT("the gem's element skill and the others are choices"), FlameTile && SplashTile))
		{
			return;
		}
		TestEqual(TEXT("the element skill comes from the gem"), FlameTile->KindLine.ToString(), FString::Printf(TEXT("Skill · from %s"), *ItemIdentity::GetDisplayName(Garnet)));
		TestFalse(TEXT("another element can't go in the gem's place"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, Set, Alone, *SplashTile));
		TestFalse(TEXT("nor swap into it"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, Set, Alone, *FlameTile) &&
												  WoRGateKitV5::PutSkill(Pick, ECharacterClass::Generic, Set, Alone, *SplashTile));
		TestTrue(TEXT("the gem's element skill sits in the gem's place"), Pick.Skills.Num() == WithGem && Pick.Skills[Alone] == Flame);

		FGateKitV5Tile GemTile;
		GemTile.Item = Garnet;
		GemTile.bInSet = true;
		TestTrue(TEXT("taking the gem out drops the skill in its place"),
				 WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, Set, ELoadoutV6GearSlot::Augment1, GemTile) && Pick.Skills.Num() == Alone && Pick.Skills[0] == Splash);
	});

	It("S-33 step 4: the Innate entry's skills view picks the starter spells; a ring has none yet", [this]()
	{
		USpellData *Ember = NewNamed<USpellData>(TEXT("Ember"));
		USpellData *Flare = NewNamed<USpellData>(TEXT("Flare"));
		USpellData *Spark = NewNamed<USpellData>(TEXT("Spark"));
		USpellData *Glow = NewNamed<USpellData>(TEXT("Glow"));
		FClassStarterList List;
		List.Spells = {Ember, Flare, Spark, Glow};
		Pick.Spells = {Ember, Flare, Spark};
		const TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Caster, ESpellElement::Fire, Pick, Owned);
		const FLoadoutV6Row *Innate = FindRow(Rows, ELoadoutV6RowKind::Innate);
		if (!TestNotNull(TEXT("the Innate entry"), Innate))
		{
			return;
		}
		const TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildSkillTabs(ECharacterClass::Caster, Pick, *Innate);
		TestTrue(TEXT("Spell 1 to Spell 3, all filled"), Tabs.Num() == StartKitRules::REFRACTOR_SPELLS && Tabs.Last().Label.ToString() == TEXT("Spell 3") && !Tabs.Last().bEmpty);
		const TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildSkillTiles(ECharacterClass::Caster, List, Pick, *Innate);
		if (!TestTrue(TEXT("every starter spell, the picked ones numbered"), Tiles.Num() == 4 && Tiles[2].Number == 3 && Tiles[3].Number == 0))
		{
			return;
		}
		TestTrue(TEXT("Glow takes Spell 3's place"), WoRGateKitV5::PutSkill(Pick, ECharacterClass::Caster, *Innate, 2, Tiles[3]));
		TestTrue(TEXT("Ember, Flare, Glow"), Pick.Spells.Num() == 3 && Pick.Spells[2] == Glow);

		Pick = FStartKitPick();
		Pick.Adapters = {NewNamed<URingData>(TEXT("Ring A"))};
		const TArray<FLoadoutV6Row> RingRows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Resonator, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Ring = FindRow(RingRows, ELoadoutV6RowKind::Entry);
		TestTrue(TEXT("a ring has no skills view yet"), Ring && WoRGateKitV5::BuildSkillTabs(ECharacterClass::Resonator, Pick, *Ring).IsEmpty());
	});

	It("S-33 step 5: the item picker lists the owned fight items numbered by slot; A puts in, swaps slots, or takes the lit slot's out", [this]()
	{
		const FCrystalId Potion(ECrystalType::HealthPotion, EItemTier::F_Tier);
		const FCrystalId Ether(ECrystalType::EnergyPotion, EItemTier::F_Tier);
		const FCrystalId Spent(ECrystalType::HealthPotion, EItemTier::D_Tier);
		Owned.Add(Potion, 2);
		Owned.Add(Ether, 5);
		Pick.Items = {Spent};
		const TArray<FCrystalId> Choices = {Potion, Ether};

		TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildItemTabs(Pick);
		TestTrue(TEXT("Item 1 filled, Item 2 dim"), Tabs.Num() == StartKitRules::STARTER_ITEM_KINDS && Tabs[0].Label.ToString() == TEXT("Item 1") && !Tabs[0].bEmpty && Tabs[1].bEmpty);
		TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildItemTiles(Choices, Pick, Owned);
		if (!TestTrue(TEXT("the spent pick first, numbered 1, then both owned items"), Tiles.Num() == 3 && Tiles[0].Item == Spent && Tiles[0].Number == 1 && Tiles[1].Item == Potion && Tiles[1].Number == 0))
		{
			return;
		}
		TestEqual(TEXT("an owned one reads as the overview's row"), Tiles[1].KindLine.ToString(), FString::Printf(TEXT("x2 of max %d · from your inventory"), StartKitRules::START_ITEM_CAP_F));
		TestEqual(TEXT("the spent pick reads none left"), Tiles[0].KindLine.ToString(), FString(TEXT("None left in your inventory")));
		TestTrue(TEXT("its numbers list Brings and You own"), WoRGateKitV5::BuildItemStats(Tiles[2], Owned).ContainsByPredicate([](const FLoadoutV6Stat &Stat) { return Stat.Label.ToString() == TEXT("You own") && Stat.Value.ToString() == TEXT("5"); }));

		TestTrue(TEXT("the potion replaces the spent pick in Item 1"), WoRGateKitV5::PutItem(Pick, 0, Tiles[1]));
		TestTrue(TEXT("Item 1: potion"), Pick.Items.Num() == 1 && Pick.Items[0] == Potion);
		Tiles = WoRGateKitV5::BuildItemTiles(Choices, Pick, Owned);
		TestTrue(TEXT("the ether goes in the empty Item 2"), WoRGateKitV5::PutItem(Pick, 1, Tiles[1]));
		Tiles = WoRGateKitV5::BuildItemTiles(Choices, Pick, Owned);
		TestTrue(TEXT("the ether, numbered 2, swaps into Item 1"), WoRGateKitV5::PutItem(Pick, 0, Tiles[1]));
		TestTrue(TEXT("ether, potion"), Pick.Items.Num() == 2 && Pick.Items[0] == Ether && Pick.Items[1] == Potion);
		Tiles = WoRGateKitV5::BuildItemTiles(Choices, Pick, Owned);
		TestTrue(TEXT("A on the lit slot's own item takes it out"), WoRGateKitV5::PutItem(Pick, 0, Tiles[1]));
		TestTrue(TEXT("potion left"), Pick.Items.Num() == 1 && Pick.Items[0] == Potion);
		TestFalse(TEXT("no slot past the item slots"), WoRGateKitV5::PutItem(Pick, StartKitRules::STARTER_ITEM_KINDS, Tiles[1]));
	});

	It("S-33f: + Add gear buys a set with the cells left, within the class's limits; A on a set's ticked piece takes it out, never the last", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Sword"));
		URingData *RingA = NewNamed<URingData>(TEXT("Ring A"));
		FClassStarterList List;
		List.Weapons = {Sword};
		List.Adapters = {RingA};
		Pick.Weapon = Sword;
		const int32 AllRanks = LoadoutConstants::LOADOUT_TOTAL_BUDGET - StartKitRules::GATE_BASE_CELLS;  // D-306: every Starting Cells rank bought
		Pick.ExtraCells = AllRanks;
		const FLoadoutClassLimits Generic = LoadoutClassTable::Get(ECharacterClass::Generic);
		TestEqual(TEXT("cells left: the budget less the sword"), WoRGateKitV5::GetCellsLeft(ECharacterClass::Generic, Pick), Generic.Budget - Generic.WeaponCost);

		TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		if (!TestNotNull(TEXT("+ Add gear"), AddGear))
		{
			return;
		}
		TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, *AddGear);
		// S-33f: a Generic carries 2 weapon sets (D-287), so Weapon buys its second
		if (!TestTrue(TEXT("two tabs: Weapon (a second set), Adapter"), Tabs.Num() == 2 && Tabs[0].Slot == ELoadoutV6GearSlot::MainHand &&
					  Tabs[1].Slot == ELoadoutV6GearSlot::Adapter))
		{
			return;
		}
		const TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *AddGear, ELoadoutV6GearSlot::Adapter);
		TestTrue(TEXT("the starter ring, not ticked"), Tiles.Num() == 1 && !Tiles[0].bInSet);
		TestTrue(TEXT("the ring is bought"), Tiles.Num() == 1 && WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *AddGear, ELoadoutV6GearSlot::Adapter, Tiles[0]));
		TestEqual(TEXT("its cells spent"), WoRGateKitV5::GetCellsUsed(ECharacterClass::Generic, Pick), Generic.WeaponCost + Generic.AdapterCost);

		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		TestTrue(TEXT("+ Add gear stays open for the second weapon set only: a Generic carries one ring"), AddGear && !AddGear->bDim &&
				 WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, *AddGear).Num() == 1 &&
				 WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, *AddGear)[0].Slot == ELoadoutV6GearSlot::MainHand);
		const FLoadoutV6Row *Weapon = FindRow(Rows, ELoadoutV6RowKind::Entry);
		const FLoadoutV6Row *Ring = FindRow(Rows, ELoadoutV6RowKind::Entry, 1);
		if (!TestTrue(TEXT("the weapon set, then the ring set"), Weapon && Ring && WoRGateKitV5::IsWeaponEntry(*Weapon) && !WoRGateKitV5::IsWeaponEntry(*Ring)))
		{
			return;
		}
		TestTrue(TEXT("a Generic's ring set shows Adapter and Crystal"), WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, *Ring).Num() == 2);
		const TArray<FGateKitV5Tile> WeaponTiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *Weapon, ELoadoutV6GearSlot::MainHand);
		TestFalse(TEXT("a Generic's weapon set can't be taken out"), WeaponTiles.Num() == 1 && WeaponTiles[0].bInSet &&
				  WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *Weapon, ELoadoutV6GearSlot::MainHand, WeaponTiles[0]));
		const TArray<FGateKitV5Tile> RingTiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *Ring, ELoadoutV6GearSlot::Adapter);
		TestTrue(TEXT("A on the ticked ring takes the ring set out"), RingTiles.Num() == 1 && RingTiles[0].bInSet &&
				 WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *Ring, ELoadoutV6GearSlot::Adapter, RingTiles[0]));
		TestTrue(TEXT("the weapon stays, the ring goes, its cells free"), Pick.Weapon == Sword && Pick.Adapters.IsEmpty() &&
				 WoRGateKitV5::GetCellsLeft(ECharacterClass::Generic, Pick) == Generic.Budget - Generic.WeaponCost);

		// a Resonator: rings at one cell each until the cells run out; its weapon may go, its last ring stays
		Pick = FStartKitPick();
		const FLoadoutClassLimits Resonator = LoadoutClassTable::Get(ECharacterClass::Resonator);
		Pick.Weapon = Sword;
		Pick.Adapters = {RingA};
		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Resonator, ESpellElement::None, Pick, Owned);
		Weapon = FindRow(Rows, ELoadoutV6RowKind::Entry);
		Ring = FindRow(Rows, ELoadoutV6RowKind::Entry, 1);
		TestTrue(TEXT("a Resonator's weapon set can go, its last ring can't"), Weapon && Ring && WoRGateKitV5::CanTakeOut(ECharacterClass::Resonator, Pick, *Weapon) &&
				 !WoRGateKitV5::CanTakeOut(ECharacterClass::Resonator, Pick, *Ring));
		Pick = FStartKitPick();
		Pick.ExtraCells = AllRanks;
		while (Pick.Adapters.Num() < Resonator.Budget)
		{
			Pick.Adapters.Add(RingA);
		}
		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Resonator, ESpellElement::None, Pick, Owned);
		AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		TestEqual(TEXT("no cells left"), WoRGateKitV5::GetCellsLeft(ECharacterClass::Resonator, Pick), 0);
		TestTrue(TEXT("+ Add gear dims with no tabs"), AddGear && AddGear->bDim && WoRGateKitV5::BuildGearTabs(ECharacterClass::Resonator, Pick, *AddGear).IsEmpty());
		Pick = FStartKitPick();
		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Caster, ESpellElement::Fire, Pick, Owned);
		AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		TestTrue(TEXT("a Caster's + Add gear stays locked"), AddGear && AddGear->bDim && WoRGateKitV5::BuildGearTabs(ECharacterClass::Caster, Pick, *AddGear).IsEmpty());
	});

	It("S-33f step 2: a Generic set's Off hand lists the weapons that pair and its Augment the gems that fit; A puts one in or takes just it out", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Sword"));
		Sword->WeaponType = EWeaponType::Sword;
		Sword->Handling = EWeaponHandling::SingleOrDual;
		Sword->AcceptedCrystalType = ECrystalType::Garnet;
		UWeaponData *Axe = NewNamed<UWeaponData>(TEXT("Axe"));
		Axe->WeaponType = EWeaponType::Axe;
		Axe->Handling = EWeaponHandling::SingleOrDual;
		Axe->AcceptedCrystalType = ECrystalType::Sapphire;
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		const FCrystalId Sapphire(ECrystalType::Sapphire, EItemTier::F_Tier);
		const FCrystalId Potion(ECrystalType::HealthPotion, EItemTier::F_Tier);
		FClassStarterList List;
		List.Weapons = {Sword, Axe};
		List.Items = {Garnet, Sapphire, Potion};
		Pick.Weapon = Sword;
		TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *Entry = FindRow(Rows, ELoadoutV6RowKind::Entry);
		if (!TestNotNull(TEXT("the weapon set"), Entry))
		{
			return;
		}
		const FLoadoutV6Row Set = *Entry;
		TArray<FGateKitV5Tile> OffHands = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, Set, ELoadoutV6GearSlot::OffHand);
		if (!TestTrue(TEXT("Off hand: the sword pairs, the axe doesn't"), OffHands.Num() == 1 && OffHands[0].Piece == Sword && !OffHands[0].bInSet))
		{
			return;
		}
		TestTrue(TEXT("a Resonator's weapon set has no off hand"), WoRGateKitV5::BuildGearTiles(ECharacterClass::Resonator, List, Pick, Set, ELoadoutV6GearSlot::OffHand).IsEmpty());
		TestTrue(TEXT("the off hand goes in"), WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, Set, ELoadoutV6GearSlot::OffHand, OffHands[0]) && Pick.OffHand == Sword);
		TestTrue(TEXT("an off hand adds no cells"), WoRGateKitV5::GetCellsUsed(ECharacterClass::Generic, Pick) == LoadoutClassTable::Get(ECharacterClass::Generic).WeaponCost &&
				 WoRGateKitV5::BuildTileStats(ECharacterClass::Generic, OffHands[0], ELoadoutV6GearSlot::OffHand).ContainsByPredicate([](const FLoadoutV6Stat &Stat)
					 { return Stat.Label.ToString() == TEXT("Cells") && Stat.Value.ToString() == TEXT("0"); }));

		TestTrue(TEXT("Q-S33 point 10: no gem owned, nothing to pick (the starter list's gems aren't offered)"),
				 WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, Set, ELoadoutV6GearSlot::Augment1).IsEmpty());
		const TMap<FCrystalId, int32> OwnedGems = {{Garnet, 1}, {Sapphire, 2}, {Potion, 3}};
		TArray<FGateKitV5Tile> Gems = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, Set, ELoadoutV6GearSlot::Augment1, OwnedGems);
		if (!TestTrue(TEXT("Augment: only the owned garnet (the socket's gem; no sapphire, no potion)"), Gems.Num() == 1 && Gems[0].Item == Garnet))
		{
			return;
		}
		TestTrue(TEXT("the garnet goes in"), WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, Set, ELoadoutV6GearSlot::Augment1, Gems[0]) && Pick.Crystal == Garnet);
		const TArray<FLoadoutV6GearTab> Tabs = WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, Set);
		TestTrue(TEXT("Off hand and the first Augment filled, the second dim"), Tabs.Num() == 4 && !Tabs[1].bEmpty && !Tabs[2].bEmpty && Tabs[3].bEmpty);
		const FLoadoutV6SetView View = WoRGateKitV5::BuildSetView(ECharacterClass::Generic, ESpellElement::None, Pick, Set);
		TestTrue(TEXT("In this set lists the off hand and the garnet"), View.Pieces.Num() == 4 && View.Pieces[1].Name.ToString() == TEXT("Sword") && !View.Pieces[2].bEmpty && View.Pieces[3].bEmpty);
		TestTrue(TEXT("S-71: the Augment carries the gem's icon; the hands show the entry's"), View.Pieces.Num() == 4 && View.Pieces[2].Icon.Kind != EWoRIconKind::None &&
				 View.Pieces[2].Icon.Element == ItemIdentity::GetElement(Garnet) && View.Pieces[0].Icon.Kind == EWoRIconKind::None);

		Gems = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, Set, ELoadoutV6GearSlot::Augment1);
		TestTrue(TEXT("the picked garnet stays listed once spent, and A on it takes just it out"), Gems.Num() == 1 && Gems[0].bInSet &&
				 WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, Set, ELoadoutV6GearSlot::Augment1, Gems[0]) && Pick.Crystal.Type == ECrystalType::None && Pick.Weapon == Sword);
		TestFalse(TEXT("an off hand or crystal is not the set"), WoRGateKitV5::TakesSetOut(ELoadoutV6GearSlot::OffHand) || WoRGateKitV5::TakesSetOut(ELoadoutV6GearSlot::Augment1));

		Pick.Crystal = Garnet;
		WoRGateKit::SetWeapon(Pick, List, Axe);
		TestTrue(TEXT("a new main hand drops the off hand and crystal it can't keep"), Pick.OffHand == nullptr && Pick.Crystal.Type == ECrystalType::None);
	});

	It("S-33f: a Generic buys a second weapon set with + Add gear, with its own pieces and skills; it can go, the first can't", [this]()
	{
		UWeaponData *Sword = NewNamed<UWeaponData>(TEXT("Sword"));
		Sword->WeaponType = EWeaponType::Sword;
		UWeaponData *Axe = NewNamed<UWeaponData>(TEXT("Axe"));
		Axe->WeaponType = EWeaponType::Axe;
		UAbilityData *Slash = NewNamed<UAbilityData>(TEXT("Slash"));
		Slash->RequiredWeaponType = EWeaponType::Sword;
		UAbilityData *Chop = NewNamed<UAbilityData>(TEXT("Chop"));
		Chop->RequiredWeaponType = EWeaponType::Axe;
		FClassStarterList List;
		List.Weapons = {Sword, Axe};
		List.Abilities = {Slash, Chop};
		Pick.Weapon = Sword;
		Pick.Skills = {Slash};
		Pick.ExtraCells = LoadoutConstants::LOADOUT_TOTAL_BUDGET - StartKitRules::GATE_BASE_CELLS;  // D-306: every Starting Cells rank bought
		const FLoadoutClassLimits Generic = LoadoutClassTable::Get(ECharacterClass::Generic);

		TArray<FLoadoutV6Row> Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		if (!TestNotNull(TEXT("+ Add gear"), AddGear))
		{
			return;
		}
		const TArray<FGateKitV5Tile> Tiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *AddGear, ELoadoutV6GearSlot::MainHand);
		const FGateKitV5Tile *AxeTile = Tiles.FindByPredicate([Axe](const FGateKitV5Tile &Tile) { return Tile.Piece == Axe; });
		TestTrue(TEXT("the axe is bought as a second set"), AxeTile && !AxeTile->bInSet &&
				 WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *AddGear, ELoadoutV6GearSlot::MainHand, *AxeTile));
		TestTrue(TEXT("the first set stays, the second has the axe and its own skills"), Pick.Weapon == Sword && Pick.Skills.Num() == 1 && Pick.Skills[0] == Slash &&
				 Pick.SecondSet.Weapon == Axe && Pick.SecondSet.Skills.Contains(Chop) && !Pick.SecondSet.Skills.Contains(Slash));
		TestEqual(TEXT("both weapons' cells"), WoRGateKitV5::GetCellsUsed(ECharacterClass::Generic, Pick), 2 * Generic.WeaponCost);

		Rows = WoRGateKitV5::BuildOverviewRows(ECharacterClass::Generic, ESpellElement::None, Pick, Owned);
		const FLoadoutV6Row *First = FindRow(Rows, ELoadoutV6RowKind::Entry);
		const FLoadoutV6Row *Second = FindRow(Rows, ELoadoutV6RowKind::Entry, 1);
		if (!TestTrue(TEXT("two weapon entries, the sword first"), First && Second && WoRGateKitV5::GetWeaponSet(*First) == StartKitRules::FIRST_WEAPON_SET &&
					  WoRGateKitV5::GetWeaponSet(*Second) == StartKitRules::SECOND_WEAPON_SET && Second->Name.ToString() == TEXT("Axe")))
		{
			return;
		}
		AddGear = FindRow(Rows, ELoadoutV6RowKind::AddGear);
		TestTrue(TEXT("no third weapon: + Add gear offers no Weapon tab"), AddGear && !WoRGateKitV5::BuildGearTabs(ECharacterClass::Generic, Pick, *AddGear).ContainsByPredicate(
			[](const FLoadoutV6GearTab &Tab) { return Tab.Slot == ELoadoutV6GearSlot::MainHand; }));
		const FLoadoutV6SetView View = WoRGateKitV5::BuildSetView(ECharacterClass::Generic, ESpellElement::None, Pick, *Second);
		TestTrue(TEXT("the second set's view shows the axe and Chop"), !View.Pieces.IsEmpty() && View.Pieces[0].Name.ToString() == TEXT("Axe") &&
				 View.Skills.ContainsByPredicate([](const FLoadoutV6SkillLine &Line) { return Line.Name.ToString() == TEXT("Chop"); }));
		const TArray<FGateKitV5Tile> SkillTiles = WoRGateKitV5::BuildSkillTiles(ECharacterClass::Generic, List, Pick, *Second);
		TestTrue(TEXT("its skills view lists the axe's skills only"), SkillTiles.Num() == 1 && SkillTiles[0].Skill == Chop && SkillTiles[0].Number == 1);

		// the start kit wears it in the second weapon place, and the pick reads back the same
		const FClassDefaultLoadout Kit = UClassDefaultLoadoutData::MakeStartKit(ECharacterClass::Generic, Pick);
		TestTrue(TEXT("the kit: the sword first, the axe second"), Kit.Pieces.IsValidIndex(WornGearLayout::SECONDARY_INDEX) &&
				 Kit.Pieces[WornGearLayout::PRIMARY_INDEX].Piece == Sword && Kit.Pieces[WornGearLayout::SECONDARY_INDEX].Piece == Axe &&
				 Kit.Pieces[WornGearLayout::SECONDARY_INDEX].SkillPicks.Contains(Chop) && Kit.ActiveIndex == WornGearLayout::PRIMARY_INDEX);
		const FStartKitPick Back = WoRGateKit::PickFromKit(Kit);
		TestTrue(TEXT("a saved kit reads back both sets"), Back.Weapon == Sword && Back.SecondSet.Weapon == Axe && Back.SecondSet.Skills == Pick.SecondSet.Skills);

		// one gem owned: the set holding it keeps it listed, the other set doesn't offer it
		const FCrystalId Garnet(ECrystalType::Garnet, EItemTier::F_Tier);
		Sword->AcceptedCrystalType = ECrystalType::Garnet;
		Axe->AcceptedCrystalType = ECrystalType::Garnet;
		Pick.Crystal = Garnet;
		const TMap<FCrystalId, int32> OneGem = {{Garnet, 1}};
		const auto Offers = [&](const FLoadoutV6Row &Row)
		{
			return WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, Row, ELoadoutV6GearSlot::Augment1, OneGem)
				.ContainsByPredicate([&Garnet](const FGateKitV5Tile &Tile) { return Tile.Item == Garnet; });
		};
		TestTrue(TEXT("the sword's set still lists its gem"), Offers(*First));
		TestFalse(TEXT("the axe's set can't take the one gem the sword holds"), Offers(*Second));
		Pick.Crystal = FCrystalId();
		TestTrue(TEXT("once the sword gives it up, the axe's set may take it"), Offers(*Second));

		TestFalse(TEXT("the first set can't go"), WoRGateKitV5::CanTakeOut(ECharacterClass::Generic, Pick, *First));
		const TArray<FGateKitV5Tile> SecondTiles = WoRGateKitV5::BuildGearTiles(ECharacterClass::Generic, List, Pick, *Second, ELoadoutV6GearSlot::MainHand);
		const FGateKitV5Tile *Ticked = SecondTiles.FindByPredicate([](const FGateKitV5Tile &Tile) { return Tile.bInSet; });
		TestTrue(TEXT("A on the ticked axe takes the second set out, its cells free"), Ticked && Ticked->Piece == Axe &&
				 WoRGateKitV5::PutPiece(Pick, ECharacterClass::Generic, List, *Second, ELoadoutV6GearSlot::MainHand, *Ticked) && !Pick.SecondSet.Weapon &&
				 Pick.SecondSet.Skills.IsEmpty() && Pick.Weapon == Sword && WoRGateKitV5::GetCellsUsed(ECharacterClass::Generic, Pick) == Generic.WeaponCost);
	});

	It("S-33 step 2: maps each v5 row to the old row page's row for the same pick", [this]()
	{
		Pick.Items = {FCrystalId(ECrystalType::HealthPotion, EItemTier::F_Tier)};
		FLoadoutV6Row Row;
		// the old page: Generic weapon + GENERIC_SKILLS, Resonator RESONATOR_ADAPTERS, Caster REFRACTOR_SPELLS gear rows, then the items
		Row.Kind = ELoadoutV6RowKind::Item;
		Row.Index = 0;
		TestEqual(TEXT("a Generic's first item"), WoRGateKitV5::GetOldRow(ECharacterClass::Generic, Pick, Row), 1 + StartKitRules::GENERIC_SKILLS);
		TestEqual(TEXT("a Caster's first item"), WoRGateKitV5::GetOldRow(ECharacterClass::Caster, Pick, Row), StartKitRules::REFRACTOR_SPELLS);
		Row.Kind = ELoadoutV6RowKind::AddItem;
		TestEqual(TEXT("+ Add item after the one item"), WoRGateKitV5::GetOldRow(ECharacterClass::Resonator, Pick, Row), StartKitRules::RESONATOR_ADAPTERS + 1);
		Row.Kind = ELoadoutV6RowKind::Entry;
		Row.Index = 1;
		TestEqual(TEXT("a Resonator's second ring"), WoRGateKitV5::GetOldRow(ECharacterClass::Resonator, Pick, Row), 1);
		Row.Index = 0;
		TestEqual(TEXT("a Generic's weapon"), WoRGateKitV5::GetOldRow(ECharacterClass::Generic, Pick, Row), 0);
		Row.Kind = ELoadoutV6RowKind::Innate;
		TestEqual(TEXT("a Caster's first spell"), WoRGateKitV5::GetOldRow(ECharacterClass::Caster, Pick, Row), 0);
	});
}

#endif
