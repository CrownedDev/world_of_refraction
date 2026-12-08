// D-225

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/CharacterData.h"
#include "Combat/Encounter/EnemyZone.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Misc/AutomationTest.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/EnemyKit.h"
#include "Trial/PrebuiltFindData.h"
#include "Trial/TrialPool.h"

BEGIN_DEFINE_SPEC(FEnemyKitSpec, "WoR.Trial.EnemyKit", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static FEnemyKitPiece MakePiece(UObject *Item, EItemTier Tier)
	{
		FEnemyKitPiece Piece;
		Piece.Item = Item;
		Piece.Tier = Tier;
		return Piece;
	}
END_DEFINE_SPEC(FEnemyKitSpec)

void FEnemyKitSpec::Define()
{
	It("S-133: shows its first always-has weapon, a prebuilt find's piece too, on a map pawn", [this]()
	{
		FEnemyKit Kit;
		TestNull(TEXT("no pieces: nothing shown"), EnemyKitRules::GetShownWeapon(Kit, ECharacterClass::Generic));
		URingData *Ring = NewObject<URingData>(GetTransientPackage());
		UWeaponData *Falchion = NewObject<UWeaponData>(GetTransientPackage());
		UWeaponData *Spare = NewObject<UWeaponData>(GetTransientPackage());
		Kit.Pieces = {MakePiece(Ring, EItemTier::F_Tier), MakePiece(Falchion, EItemTier::F_Tier), MakePiece(Spare, EItemTier::F_Tier)};
		TestTrue(TEXT("the first weapon, past an adapter"), EnemyKitRules::GetShownWeapon(Kit, ECharacterClass::Generic) == Falchion);
		Kit.Kinds = {EEnemyKitKind::Adapter};
		TestNull(TEXT("a kit limited to adapters: nothing shown"), EnemyKitRules::GetShownWeapon(Kit, ECharacterClass::Generic));
		Kit.Kinds.Reset();
		UPrebuiltFindData *Find = NewObject<UPrebuiltFindData>(GetTransientPackage());
		Find->Piece = Spare;
		Kit.Pieces = {MakePiece(Ring, EItemTier::F_Tier), MakePiece(Find, EItemTier::F_Tier)};
		TestTrue(TEXT("a prebuilt find's weapon"), EnemyKitRules::GetShownWeapon(Kit, ECharacterClass::Generic) == Spare);
		Kit.Pieces = {MakePiece(Ring, EItemTier::F_Tier)};
		TestNull(TEXT("adapters only: nothing shown"), EnemyKitRules::GetShownWeapon(Kit, ECharacterClass::Generic));
	});

	It("S-133b: a map pawn holding its inventory's placeholder weapon shows its kit's weapon; the battle stage and the party keep theirs", [this]()
	{
		UWeaponData *Placeholder = NewObject<UWeaponData>(GetTransientPackage());  // DA_Inventory_Generic's sword and shield
		UWeaponData *Falchion = NewObject<UWeaponData>(GetTransientPackage());
		UCharacterData *Enemy = NewObject<UCharacterData>(GetTransientPackage());
		Enemy->Origin = ECharacterOrigin::Enemy;
		Enemy->CharacterClass = ECharacterClass::Generic;
		Enemy->EnemyKit.Pieces = {MakePiece(Falchion, EItemTier::F_Tier)};
		TestTrue(TEXT("a map pawn (no rolled kit) shows the kit's weapon over its inventory's"), EnemyKitRules::GetPawnWeapon(Placeholder, Enemy, false) == Falchion);
		TestTrue(TEXT("on the battle stage (kit rolled) it holds its inventory's weapon"), EnemyKitRules::GetPawnWeapon(Placeholder, Enemy, true) == Placeholder);
		TestTrue(TEXT("with no inventory weapon it still shows the kit's"), EnemyKitRules::GetPawnWeapon(nullptr, Enemy, false) == Falchion);
		Enemy->EnemyKit.Pieces.Reset();
		TestTrue(TEXT("no kit pieces: the inventory's"), EnemyKitRules::GetPawnWeapon(Placeholder, Enemy, false) == Placeholder);
		// S-144: the Tidecaller, a Caster whose kit is a ring
		Enemy->CharacterClass = ECharacterClass::Caster;
		Enemy->EnemyKit.Pieces = {MakePiece(NewObject<URingData>(GetTransientPackage()), EItemTier::F_Tier)};
		TestNull(TEXT("a ring-only kit shows no weapon, not the inventory's placeholder"), EnemyKitRules::GetPawnWeapon(Placeholder, Enemy, false));
		TestTrue(TEXT("on the battle stage it still holds its inventory's"), EnemyKitRules::GetPawnWeapon(Placeholder, Enemy, true) == Placeholder);
		Enemy->CharacterClass = ECharacterClass::Generic;
		Enemy->EnemyKit.Pieces = {MakePiece(Falchion, EItemTier::F_Tier)};
		Enemy->Origin = ECharacterOrigin::Player;
		TestTrue(TEXT("a party member keeps its own weapon"), EnemyKitRules::GetPawnWeapon(Placeholder, Enemy, false) == Placeholder);
		TestNull(TEXT("no character data: nothing but the inventory's"), EnemyKitRules::GetPawnWeapon(nullptr, nullptr, false));
	});

	It("S-133c: a map pawn shows its kit's paired off hand (the stage's pairing rule); one weapon or a Warden's sword-and-shield shows none", [this]()
	{
		const auto MakeWeapon = [](EWeaponType Type, EWeaponHandling Handling)
		{
			UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Weapon->WeaponType = Type;
			Weapon->Handling = Handling;
			return Weapon;
		};
		UWeaponData *AxeA = MakeWeapon(EWeaponType::Axe, EWeaponHandling::SingleOrDual);
		UWeaponData *AxeB = MakeWeapon(EWeaponType::Axe, EWeaponHandling::SingleOrDual);
		UWeaponData *InventoryShield = MakeWeapon(EWeaponType::Shield, EWeaponHandling::SingleOnly);
		URingData *Ring = NewObject<URingData>(GetTransientPackage());
		UCharacterData *Reaver = NewObject<UCharacterData>(GetTransientPackage());
		Reaver->Origin = ECharacterOrigin::Enemy;
		Reaver->CharacterClass = ECharacterClass::Generic;
		Reaver->EnemyKit.Pieces = {MakePiece(AxeA, EItemTier::F_Tier), MakePiece(Ring, EItemTier::F_Tier), MakePiece(AxeB, EItemTier::F_Tier)};
		TestTrue(TEXT("two axes that pair: the second in the off hand"), EnemyKitRules::GetShownOffHand(Reaver->EnemyKit, ECharacterClass::Generic) == AxeB);
		TestTrue(TEXT("a map pawn shows it over the inventory's off hand"), EnemyKitRules::GetPawnOffHand(InventoryShield, Reaver, false) == AxeB);
		TestTrue(TEXT("on the battle stage the inventory's (rolled) off hand"), EnemyKitRules::GetPawnOffHand(InventoryShield, Reaver, true) == InventoryShield);
		TestNull(TEXT("a Caster holds no pair"), EnemyKitRules::GetShownOffHand(Reaver->EnemyKit, ECharacterClass::Caster));
		UPrebuiltFindData *FoundAxe = NewObject<UPrebuiltFindData>(GetTransientPackage());
		FoundAxe->Piece = AxeB;
		Reaver->EnemyKit.Pieces = {MakePiece(AxeA, EItemTier::F_Tier), MakePiece(FoundAxe, EItemTier::F_Tier)};
		TestTrue(TEXT("a prebuilt find's axe pairs as its piece"), EnemyKitRules::GetShownOffHand(Reaver->EnemyKit, ECharacterClass::Generic) == AxeB);
		Reaver->Origin = ECharacterOrigin::Player;
		TestTrue(TEXT("a player character keeps the inventory's off hand"), EnemyKitRules::GetPawnOffHand(InventoryShield, Reaver, false) == InventoryShield);
		Reaver->Origin = ECharacterOrigin::Enemy;

		UWeaponData *Single = MakeWeapon(EWeaponType::Axe, EWeaponHandling::SingleOnly);
		Reaver->EnemyKit.Pieces = {MakePiece(AxeA, EItemTier::F_Tier), MakePiece(Single, EItemTier::F_Tier)};
		TestNull(TEXT("a second weapon that doesn't pair: none"), EnemyKitRules::GetShownOffHand(Reaver->EnemyKit, ECharacterClass::Generic));
		Reaver->EnemyKit.Pieces = {MakePiece(AxeA, EItemTier::F_Tier)};
		TestNull(TEXT("one weapon (a Duelist, a Warden's Gladius & Scutum): no kit off hand"), EnemyKitRules::GetPawnOffHand(InventoryShield, Reaver, false));
		Reaver->EnemyKit.Pieces.Reset();
		TestTrue(TEXT("no kit pieces: the inventory's off hand stays"), EnemyKitRules::GetPawnOffHand(InventoryShield, Reaver, false) == InventoryShield);
		Reaver->EnemyKit.Pieces = {MakePiece(Ring, EItemTier::F_Tier)};
		TestNull(TEXT("S-144: kit pieces but no weapon: no off hand, not the inventory's shield"), EnemyKitRules::GetPawnOffHand(InventoryShield, Reaver, false));
	});

	It("leaves everything to the class, the slots and the zone when nothing is set", [this]()
	{
		const FEnemyKit Kit;
		TestEqual(TEXT("a Generic: 2 weapons"), EnemyKitRules::GetMostOfKind(Kit, ECharacterClass::Generic, EEnemyKitKind::Weapon), 2);
		TestEqual(TEXT("a Generic: 1 adapter"), EnemyKitRules::GetMostOfKind(Kit, ECharacterClass::Generic, EEnemyKitKind::Adapter), 1);
		TestEqual(TEXT("a Generic: 3 pieces"), EnemyKitRules::GetMostGear(Kit, ECharacterClass::Generic), 3);
		TestEqual(TEXT("a Resonator: 5 adapters"), EnemyKitRules::GetMostOfKind(Kit, ECharacterClass::Resonator, EEnemyKitKind::Adapter), 5);
		TestEqual(TEXT("a Resonator: 6 pieces (1 weapon, 5 adapters)"), EnemyKitRules::GetMostGear(Kit, ECharacterClass::Resonator), 6);
		TestEqual(TEXT("a Refractor: 1 piece"), EnemyKitRules::GetMostGear(Kit, ECharacterClass::Caster), 1);
		TestTrue(TEXT("any kind, an evolution too"), EnemyKitRules::AllowsKind(Kit, EEnemyKitKind::Evolution));
		TestEqual(TEXT("skills: every slot a piece has"), EnemyKitRules::GetMostSkillsOnPiece(Kit, 12), 12);
		TestEqual(TEXT("innate budget at 0 / 0 / 0: 3"), EnemyKitRules::GetInnateBudget(0, 0, 0, false), EnemyKitRules::INNATE_BUDGET_BASE);
		TestEqual(TEXT("at 1 / 7 / 1: 3 + 9"), EnemyKitRules::GetInnateBudget(1, 7, 1, false), 12);
		TestEqual(TEXT("at 7 / 7 / 7: the full 24"), EnemyKitRules::GetInnateBudget(7, 7, 7, false), 24);
		TestEqual(TEXT("Broken Darkness at 0 / 0 / 0: the same 3"), EnemyKitRules::GetInnateBudget(0, 0, 0, true), 3);
		TestEqual(TEXT("Broken Darkness at 1 / 7 / 1: 3 + 2 + 15 + 2"), EnemyKitRules::GetInnateBudget(1, 7, 1, true), 22);
		TestEqual(TEXT("Broken Darkness at 6 / 6 / 6: 3 + 36"), EnemyKitRules::GetInnateBudget(6, 6, 6, true), 39);
		TestEqual(TEXT("Broken Darkness at 7 / 7 / 7: the full 48"), EnemyKitRules::GetInnateBudget(7, 7, 7, true), 48);
		TestTrue(TEXT("any weapon type"), EnemyKitRules::AllowsWeaponType(Kit, EWeaponType::Axe));
		TestTrue(TEXT("any element"), EnemyKitRules::AllowsElement(Kit, ESpellElement::Water));
		const FTrialTierRange Zone = TrialPool::GetZoneTierRange(2);
		const FTrialTierRange Range = EnemyKitRules::GetTierRange(Kit, Zone);
		TestTrue(TEXT("the zone's tiers"), Range.Min == Zone.Min && Range.Max == Zone.Max);
	});

	It("narrows with its own limits, never past the class or the slots", [this]()
	{
		FEnemyKit Kit;
		Kit.bLimitGear = true;
		Kit.MostGear = 1;
		TestEqual(TEXT("most gear 1"), EnemyKitRules::GetMostGear(Kit, ECharacterClass::Generic), 1);
		Kit.MostGear = 9;
		TestEqual(TEXT("the class still caps it"), EnemyKitRules::GetMostGear(Kit, ECharacterClass::Generic), 3);
		Kit.Kinds = {EEnemyKitKind::Weapon};
		TestEqual(TEXT("weapons only: no adapter"), EnemyKitRules::GetMostOfKind(Kit, ECharacterClass::Generic, EEnemyKitKind::Adapter), 0);
		TestFalse(TEXT("weapons only: no evolution"), EnemyKitRules::AllowsKind(Kit, EEnemyKitKind::Evolution));
		Kit.bLimitSkillsPerPiece = true;
		Kit.MostSkillsPerPiece = 2;
		TestEqual(TEXT("two skills on a piece of 6"), EnemyKitRules::GetMostSkillsOnPiece(Kit, 6), 2);
		TestEqual(TEXT("never more than the piece's slots"), EnemyKitRules::GetMostSkillsOnPiece(Kit, 1), 1);
		Kit.WeaponTypes = {EWeaponType::Sword};
		TestFalse(TEXT("only swords"), EnemyKitRules::AllowsWeaponType(Kit, EWeaponType::Axe));
		Kit.bLimitTiers = true;
		Kit.MinTier = EItemTier::D_Tier;
		Kit.MaxTier = EItemTier::S_Tier;
		const FTrialTierRange Range = EnemyKitRules::GetTierRange(Kit, TrialPool::GetZoneTierRange(4));
		TestTrue(TEXT("D to A inside zone 4"), Range.Min == EItemTier::D_Tier && Range.Max == EItemTier::A_Tier);
		const FTrialTierRange None = EnemyKitRules::GetTierRange(Kit, TrialPool::GetZoneTierRange(0));
		TestTrue(TEXT("no meeting: nothing to take"), None.Min > None.Max);
	});

	It("gives an enemy its innate budget by its own levels, unless its kit limits it", [this]()
	{
		UCharacterData *Enemy = NewObject<UCharacterData>();
		Enemy->WorldMindLevel = 1;
		Enemy->WorldBodyLevel = 7;
		Enemy->WorldSpiritLevel = 1;
		TestEqual(TEXT("1 / 7 / 1: 3 + 9"), EnemyKitRules::GetMostInnate(*Enemy), 12);
		Enemy->EnemyKit.bLimitInnate = true;
		Enemy->EnemyKit.MostInnate = 5;
		TestEqual(TEXT("its own limit"), EnemyKitRules::GetMostInnate(*Enemy), 5);
	});

	It("keeps the innate spells that fit the budget, in order, by their tier cost", [this]()
	{
		const auto MakeSpell = [](EItemTier Tier)
		{
			USpellData *Spell = NewObject<USpellData>();
			Spell->Tier = Tier;
			return Spell;
		};
		USpellData *C = MakeSpell(EItemTier::C_Tier);
		USpellData *A = MakeSpell(EItemTier::A_Tier);
		USpellData *F = MakeSpell(EItemTier::F_Tier);
		const TArray<USpellData *> Spells = {C, A, F};
		int32 Spent = 0;
		const TArray<USpellData *> Kept = EnemyKitRules::FitInnateBudget(Spells, 5, 0, Spent);
		TestTrue(TEXT("C and F fit 5; A is skipped"), Kept.Num() == 2 && Kept[0] == C && Kept[1] == F);
		TestEqual(TEXT("5 spent"), Spent, 5);
		Spent = 0;
		TestEqual(TEXT("a discount of 1 lets C and A fit 8 (3 + 5)"), EnemyKitRules::FitInnateBudget(Spells, 8, 1, Spent).Num(), 2);
	});

	It("checks the always-has list against the class", [this]()
	{
		UWeaponData *Sword = NewObject<UWeaponData>();
		URingData *Ring = NewObject<URingData>();
		FEnemyKit Kit;
		Kit.Pieces = {MakePiece(Sword, EItemTier::D_Tier), MakePiece(Ring, EItemTier::F_Tier)};
		TestEqual(TEXT("a Generic: a sword and a ring fit"), EnemyKitRules::CheckAlwaysHas(Kit, ECharacterClass::Generic).Num(), 0);
		TestTrue(TEXT("a Refractor carries one item"), EnemyKitRules::CheckAlwaysHas(Kit, ECharacterClass::Caster).Num() > 0);
		Kit.Pieces.Add(MakePiece(Sword, EItemTier::F_Tier));
		Kit.Pieces.Add(MakePiece(Sword, EItemTier::F_Tier));
		TestTrue(TEXT("a Generic: three weapons are too many"), EnemyKitRules::CheckAlwaysHas(Kit, ECharacterClass::Generic).Num() > 0);
		Kit.Pieces = {MakePiece(nullptr, EItemTier::F_Tier)};
		TestTrue(TEXT("an empty piece"), EnemyKitRules::CheckAlwaysHas(Kit, ECharacterClass::Generic).Num() > 0);
		Kit.Pieces = {MakePiece(Sword, EItemTier::D_Tier)};
		Kit.bLimitGear = true;
		Kit.MostGear = 0;
		TestTrue(TEXT("an always-has sword past its own most gear"), EnemyKitRules::CheckAlwaysHas(Kit, ECharacterClass::Generic).Num() > 0);
		Kit.bLimitGear = false;
		Kit.Kinds = {EEnemyKitKind::Adapter};
		TestTrue(TEXT("an always-has sword of a kind it leaves out"), EnemyKitRules::CheckAlwaysHas(Kit, ECharacterClass::Generic).Num() > 0);
	});

	It("warns when a given tier is outside the zone's range, and keeps it", [this]()
	{
		UCharacterData *Enemy = NewObject<UCharacterData>();
		Enemy->EnemyKit.Pieces = {MakePiece(NewObject<UWeaponData>(), EItemTier::D_Tier)};
		FEncounterZoneInfo Zone;
		Zone.Tier = 0;
		TArray<UCharacterData *> Roster = {Enemy};
		TestFalse(TEXT("zone 0: warned"), EnemyKitRules::DescribeOutsideZoneRange(TEXT("Bandits"), Zone, Roster).IsEmpty());
		Zone.Tier = 1;
		TestTrue(TEXT("zone 1: fits"), EnemyKitRules::DescribeOutsideZoneRange(TEXT("Bandits"), Zone, Roster).IsEmpty());
		TestTrue(TEXT("the tier is untouched"), Enemy->EnemyKit.Pieces[0].Tier == EItemTier::D_Tier);
	});
}

#endif
