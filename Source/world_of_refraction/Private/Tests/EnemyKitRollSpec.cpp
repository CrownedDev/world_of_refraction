// D-225

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/CharacterData.h"
#include "Equipment/Crystals/CrystalTypeHelpers.h"
#include "Equipment/Rings/RingData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryData.h"
#include "Loadout/WeaponSetRules.h"
#include "Algo/Accumulate.h"
#include "Misc/AutomationTest.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Trial/EnemyKitRoll.h"

BEGIN_DEFINE_SPEC(FEnemyKitRollSpec, "WoR.Trial.EnemyKitRoll", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr int32 RUN_SEED = 1234;
	static constexpr int32 TRIES = 20;

	UCharacterData *Enemy = nullptr;
	UWeaponData *Sword = nullptr;
	UWeaponData *Axe = nullptr;
	URingData *Adapter = nullptr;
	UAbilityData *SwordSkill = nullptr;
	UAbilityData *AxeSkill = nullptr;
	USpellData *FireSpell = nullptr;
	FEnemyKitRollInput Input;

	int32 CountWeapons(const FRolledEnemyKit &Kit) const
	{
		return Kit.Pieces.FilterByPredicate([](const FRolledKitPiece &Piece) { return Cast<UWeaponData>(Piece.Piece) != nullptr; }).Num();
	}
END_DEFINE_SPEC(FEnemyKitRollSpec)

void FEnemyKitRollSpec::Define()
{
	BeforeEach([this]()
	{
		Enemy = NewObject<UCharacterData>();
		Enemy->CharacterClass = ECharacterClass::Generic;
		Sword = NewObject<UWeaponData>();
		Sword->WeaponType = EWeaponType::Sword;
		Axe = NewObject<UWeaponData>();
		Axe->WeaponType = EWeaponType::Axe;
		Adapter = NewObject<URingData>();
		SwordSkill = NewObject<UAbilityData>();
		SwordSkill->RequiredWeaponType = EWeaponType::Sword;
		AxeSkill = NewObject<UAbilityData>();
		AxeSkill->RequiredWeaponType = EWeaponType::Axe;
		FireSpell = NewObject<USpellData>();
		FireSpell->Element = ESpellElement::Fire;
		Input = FEnemyKitRollInput();
		Input.Pool = {Sword, Axe, Adapter, SwordSkill, AxeSkill, FireSpell};
		Input.TrialElement = ESpellElement::Fire;
		Input.ZoneRange = TrialPool::GetZoneTierRange(2);
	});

	It("gives the same kit for the same seed, and a different one per enemy of the type", [this]()
	{
		Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, EnemyKitRoll::MakeEncounterKey({TEXT("B"), TEXT("A")}), Enemy, 0);
		const FString First = EnemyKitRoll::GetRolledKitString(EnemyKitRoll::Roll(*Enemy, Input));
		TestEqual(TEXT("rolled again"), EnemyKitRoll::GetRolledKitString(EnemyKitRoll::Roll(*Enemy, Input)), First);
		TestEqual(TEXT("the encounters in any order"), EnemyKitRoll::MakeEncounterKey({TEXT("A"), TEXT("B")}), EnemyKitRoll::MakeEncounterKey({TEXT("B"), TEXT("A")}));
		bool bAnyDiffers = false;
		for (int32 Occurrence = 1; Occurrence < TRIES && !bAnyDiffers; ++Occurrence)
		{
			Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, EnemyKitRoll::MakeEncounterKey({TEXT("A"), TEXT("B")}), Enemy, Occurrence);
			bAnyDiffers = EnemyKitRoll::GetRolledKitString(EnemyKitRoll::Roll(*Enemy, Input)) != First;
		}
		TestTrue(TEXT("another bandit rolls its own open part"), bAnyDiffers);
	});

	It("keeps the always-has part on every enemy of the type, and stays inside its limits", [this]()
	{
		FEnemyKitPiece Given;
		Given.Item = Sword;
		Given.Tier = EItemTier::D_Tier;
		Enemy->EnemyKit.Pieces = {Given};
		Enemy->EnemyKit.Skills = {SwordSkill};
		Enemy->EnemyKit.bLimitGear = true;
		Enemy->EnemyKit.MostGear = 1;
		Enemy->EnemyKit.Kinds = {EEnemyKitKind::Weapon};
		for (int32 Occurrence = 0; Occurrence < TRIES; ++Occurrence)
		{
			Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, TEXT("A"), Enemy, Occurrence);
			const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
			TestTrue(TEXT("the sword at D, first"), Kit.Pieces.Num() > 0 && Kit.Pieces[0].Piece == Sword && Kit.Pieces[0].Tier == EItemTier::D_Tier && Kit.Pieces[0].bAlwaysHas);
			TestEqual(TEXT("most gear 1: the sword alone"), Kit.Pieces.Num(), 1);
			TestTrue(TEXT("the always-has skill first"), Kit.Abilities.Num() > 0 && Kit.Abilities[0] == SwordSkill);
			TestFalse(TEXT("no axe skill without an axe"), Kit.Abilities.Contains(AxeSkill));
			for (const FRolledKitPiece &Piece : Kit.Pieces)
			{
				TestTrue(TEXT("each piece holds at most its slots"), Piece.Abilities.Num() + Piece.Spells.Num() <= EnemyKitRoll::GetPieceSlots(Piece));
			}
		}
	});

	It("fills what its class carries when nothing is set, and takes only the kinds it lists", [this]()
	{
		for (int32 Occurrence = 0; Occurrence < TRIES; ++Occurrence)
		{
			Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, TEXT("A"), Enemy, Occurrence);
			const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
			TestEqual(TEXT("a Generic: 3 pieces"), Kit.Pieces.Num(), 3);
			TestTrue(TEXT("at most 2 weapons"), CountWeapons(Kit) <= 2);
		}
		Enemy->EnemyKit.Kinds = {EEnemyKitKind::Adapter};
		Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, TEXT("A"), Enemy, 0);
		const FRolledEnemyKit Adapters = EnemyKitRoll::Roll(*Enemy, Input);
		TestEqual(TEXT("adapters only: its class's one adapter, no weapon"), Adapters.Pieces.Num(), 1);
		TestEqual(TEXT("no weapon"), CountWeapons(Adapters), 0);
	});

	It("holds at most its per-piece limit on each piece, and its spells only on adapters of their element", [this]()
	{
		USpellData *WaterSpell = NewObject<USpellData>();
		WaterSpell->Element = ESpellElement::Water;
		USpellData *OtherWater = NewObject<USpellData>();
		OtherWater->Element = ESpellElement::Water;
		UAbilityData *OtherSword = NewObject<UAbilityData>();
		Input.Pool.Append({WaterSpell, OtherWater, OtherSword});
		Enemy->EnemyKit.Elements = {ESpellElement::Water};
		Enemy->EnemyKit.bLimitSkillsPerPiece = true;
		Enemy->EnemyKit.MostSkillsPerPiece = 1;
		for (int32 Occurrence = 0; Occurrence < TRIES; ++Occurrence)
		{
			Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, TEXT("A"), Enemy, Occurrence);
			const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
			for (const FRolledKitPiece &Piece : Kit.Pieces)
			{
				TestTrue(TEXT("one skill a piece"), Piece.Abilities.Num() + Piece.Spells.Num() <= 1);
				const bool bWeapon = Cast<UWeaponData>(Piece.Piece) != nullptr;
				TestTrue(TEXT("spells only on adapters"), bWeapon ? Piece.Spells.IsEmpty() : Piece.Abilities.IsEmpty());
			}
			TestEqual(TEXT("the kit lists what its pieces hold"), Kit.Abilities.Num() + Kit.Spells.Num(),
					  Kit.Pieces.Num() > 0 ? Algo::TransformAccumulate(Kit.Pieces, [](const FRolledKitPiece &Piece) { return Piece.Abilities.Num() + Piece.Spells.Num(); }, 0) : 0);
		}
	});

	It("socketing only crystals of its elements, and spells only through them", [this]()
	{
		Enemy->EnemyKit.Elements = {ESpellElement::Water};
		for (int32 Occurrence = 0; Occurrence < TRIES; ++Occurrence)
		{
			Input.Seed = EnemyKitRoll::MakeSeed(RUN_SEED, TEXT("A"), Enemy, Occurrence);
			const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
			for (const FRolledKitPiece &Piece : Kit.Pieces)
			{
				const bool bWeapon = Cast<UWeaponData>(Piece.Piece) != nullptr;
				TestTrue(TEXT("weapons stay empty; adapters hold Water"), bWeapon ? Piece.Crystal.Type == ECrystalType::None
																				  : CrystalTypeHelpers::GetElement(Piece.Crystal.Type) == ESpellElement::Water);
				TestTrue(TEXT("tier inside the zone"), Piece.Tier >= Input.ZoneRange.Min && Piece.Tier <= Input.ZoneRange.Max);
			}
			TestFalse(TEXT("no Fire spell"), Kit.Spells.Contains(FireSpell));
		}
	});

	It("rolls nothing without a pool, so the fight keeps the authored inventories", [this]()
	{
		Input.Pool.Empty();
		const TArray<UCharacterData *> Team = {Enemy, Enemy};
		const TArray<FRolledEnemyKit> Kits = EnemyKitRoll::RollTeam(Team, Input, RUN_SEED, TEXT("A"));
		TestEqual(TEXT("one per member"), Kits.Num(), 2);
		TestFalse(TEXT("no gear"), Kits[0].HasGear() || Kits[1].HasGear());
	});

	It("S-111: holds two rolled weapons that pair as main + off hand in the main set, and keeps two sets otherwise", [this]()
	{
		// wears a kit of these weapons on a fresh enemy of this class, through the real init path
		const auto Wear = [](const TArray<UWeaponData *> &Weapons, ECharacterClass Class)
		{
			UCharacterData *Data = NewObject<UCharacterData>(GetTransientPackage());
			Data->CharacterClass = Class;
			Data->Inventory = NewObject<UInventoryData>(Data);
			FRolledEnemyKit Kit;
			for (UWeaponData *Weapon : Weapons)
			{
				FRolledKitPiece &Piece = Kit.Pieces.AddDefaulted_GetRef();
				Piece.Piece = Weapon;
			}
			UInventoryComponent *Inventory = NewObject<UInventoryComponent>(GetTransientPackage());
			Inventory->SetRolledKit(Kit);
			Inventory->InitializeFromCharacterData(Data);
			return Inventory->SavedLoadouts.IsEmpty() ? FCombatLoadout() : Inventory->SavedLoadouts[0];
		};
		const auto MakeWeapon = [](EWeaponType Type, EWeaponHandling Handling)
		{
			UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Weapon->WeaponType = Type;
			Weapon->Handling = Handling;
			return Weapon;
		};
		UWeaponData *AxeA = MakeWeapon(EWeaponType::Axe, EWeaponHandling::SingleOrDual);
		UWeaponData *AxeB = MakeWeapon(EWeaponType::Axe, EWeaponHandling::SingleOrDual);

		const FCombatLoadout Pair = Wear({AxeA, AxeB}, ECharacterClass::Generic);
		TestTrue(TEXT("the first axe in the main hand"), Pair.PrimaryWeapon.WeaponEntry.Weapon == AxeA);
		TestTrue(TEXT("the second in the off hand"), Pair.PrimaryWeapon.OffHandEntry.Weapon == AxeB);
		TestFalse(TEXT("no second set"), Pair.SecondaryWeapon.WeaponEntry.IsValid());

		const auto KeepsTwoSets = [this, &Wear, AxeA](UWeaponData *Second, ECharacterClass Class, const TCHAR *Why)
		{
			const FCombatLoadout Loadout = Wear({AxeA, Second}, Class);
			TestTrue(*FString::Printf(TEXT("%s: the first in the main hand"), Why), Loadout.PrimaryWeapon.WeaponEntry.Weapon == AxeA);
			TestFalse(*FString::Printf(TEXT("%s: no off hand"), Why), Loadout.PrimaryWeapon.HasOffHand());
			// a Generic keeps it as its second set; other classes have none
			TestTrue(*FString::Printf(TEXT("%s: the second set, a Generic's only"), Why),
					 Class == ECharacterClass::Generic ? Loadout.SecondaryWeapon.WeaponEntry.Weapon == Second : !Loadout.SecondaryWeapon.WeaponEntry.IsValid());
		};
		KeepsTwoSets(MakeWeapon(EWeaponType::Sword, EWeaponHandling::SingleOrDual), ECharacterClass::Generic, TEXT("different types"));
		KeepsTwoSets(MakeWeapon(EWeaponType::Axe, EWeaponHandling::SingleOnly), ECharacterClass::Generic, TEXT("a weapon held only alone"));
		KeepsTwoSets(AxeB, ECharacterClass::Caster, TEXT("a Caster (only a Generic holds a pair)"));

		const FCombatLoadout Alone = Wear({AxeA}, ECharacterClass::Generic);
		TestTrue(TEXT("one weapon: main hand only"), Alone.PrimaryWeapon.WeaponEntry.Weapon == AxeA && !Alone.PrimaryWeapon.HasOffHand());
	});

	It("S-111b: rolls a pair's skills onto its main hand against the pair's slots, always-has first, so wearing it drops none", [this]()
	{
		constexpr EItemTier PAIR_TIER = EItemTier::E_Tier;
		constexpr int32 POOL_SKILLS = 4;
		const auto MakeAxe = []()
		{
			UWeaponData *Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Weapon->WeaponType = EWeaponType::Axe;
			Weapon->Handling = EWeaponHandling::SingleOrDual;
			return Weapon;
		};
		const auto MakeAxeSkill = []()
		{
			UAbilityData *Skill = NewObject<UAbilityData>(GetTransientPackage());
			Skill->RequiredWeaponType = EWeaponType::Axe;
			return Skill;
		};
		UWeaponData *AxeA = MakeAxe();
		UWeaponData *AxeB = MakeAxe();
		UAbilityData *AlwaysHas = MakeAxeSkill();
		Enemy->EnemyKit.Pieces = {{AxeA, PAIR_TIER}, {AxeB, PAIR_TIER}};
		Enemy->EnemyKit.Skills = {AlwaysHas};
		Input.Pool.Reset();
		for (int32 i = 0; i < POOL_SKILLS; ++i)
		{
			Input.Pool.Add(MakeAxeSkill());
		}
		const int32 PairSlots = WeaponSetRules::GetPairTierSlots(PAIR_TIER, PAIR_TIER);
		TestTrue(TEXT("the test needs more skills than the pair holds"), PairSlots < POOL_SKILLS + 1);

		const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
		if (!TestEqual(TEXT("two weapons"), Kit.Pieces.Num(), 2))
		{
			return;
		}
		TestEqual(TEXT("held as a pair: the second is the off hand"), EnemyKitRoll::FindPairedOffHand(Kit, ECharacterClass::Generic), 1);
		TestEqual(TEXT("not for a Caster"), EnemyKitRoll::FindPairedOffHand(Kit, ECharacterClass::Caster), static_cast<int32>(INDEX_NONE));
		TestEqual(TEXT("the main hand holds the pair's slots, not each axe's"), Kit.Pieces[0].Abilities.Num(), PairSlots);
		TestEqual(TEXT("the off hand holds none"), Kit.Pieces[1].Abilities.Num(), 0);
		TestEqual(TEXT("S-116: the kit's slot count is the pair's, as the roll filled it"), Kit.SlotCount, PairSlots);
		TestTrue(TEXT("the always-has skill first"), !Kit.Pieces[0].Abilities.IsEmpty() && Kit.Pieces[0].Abilities[0] == AlwaysHas);

		Enemy->Inventory = NewObject<UInventoryData>(Enemy);
		UInventoryComponent *Inventory = NewObject<UInventoryComponent>(GetTransientPackage());
		Inventory->SetRolledKit(Kit);
		Inventory->InitializeFromCharacterData(Enemy);
		TestTrue(TEXT("S-133b: still counts as rolled once the kit is worn (the weapon mesh keeps the rolled weapon on the stage)"), Inventory->HasRolledKit());
		if (!TestEqual(TEXT("one loadout"), Inventory->SavedLoadouts.Num(), 1))
		{
			return;
		}
		const TArray<UAbilityData *> Slotted = Inventory->SavedLoadouts[0].GetAllAbilities();
		for (const UAbilityData *Ability : Kit.Abilities)
		{
			TestTrue(TEXT("every rolled skill is slotted on the worn pair: none dropped"), Slotted.Contains(Ability));
		}
		TestTrue(TEXT("worn as main + off hand"), Inventory->SavedLoadouts[0].PrimaryWeapon.OffHandEntry.Weapon == AxeB);
	});

	It("S-116: a Refractor that always has two rings wears one, so the roll puts no spell on the second and every rolled spell is slotted", [this]()
	{
		constexpr EItemTier RING_TIER = EItemTier::D_Tier;
		Enemy->CharacterClass = ECharacterClass::Caster;
		URingData *SecondRing = NewObject<URingData>();
		Enemy->EnemyKit.Pieces = {{Adapter, RING_TIER}, {SecondRing, RING_TIER}};
		Enemy->EnemyKit.Skills = {FireSpell};
		USpellData *MoreFire = NewObject<USpellData>();
		MoreFire->Element = ESpellElement::Fire;
		Input.Pool = {FireSpell, MoreFire};
		AddExpectedMessage(TEXT("is past the gear its class wears"), EAutomationExpectedMessageFlags::Contains, 1);

		const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
		if (!TestEqual(TEXT("both always-has rings"), Kit.Pieces.Num(), 2))
		{
			return;
		}
		TestTrue(TEXT("the worn ring holds the always-has spell"), Kit.Pieces[0].Spells.Contains(FireSpell));
		TestEqual(TEXT("the second ring holds none"), Kit.Pieces[1].Spells.Num(), 0);
		TestEqual(TEXT("the slot count is the worn ring's only"), Kit.SlotCount, EnemyKitRoll::GetPieceSlots(Kit.Pieces[0]));

		Enemy->Inventory = NewObject<UInventoryData>(Enemy);
		UInventoryComponent *Inventory = NewObject<UInventoryComponent>(GetTransientPackage());
		Inventory->SetRolledKit(Kit);
		Inventory->InitializeFromCharacterData(Enemy);
		if (!TestEqual(TEXT("one loadout"), Inventory->SavedLoadouts.Num(), 1))
		{
			return;
		}
		const TArray<USpellData *> Slotted = Inventory->SavedLoadouts[0].GetAllSpells();
		for (const USpellData *Spell : Kit.Spells)
		{
			TestTrue(TEXT("every rolled spell is slotted: none found no slot"), Slotted.Contains(Spell));
		}
	});

	It("S-119: a ring that always has three spells, in a zone that rolls only F crystals, gets a crystal big enough to hold all three", [this]()
	{
		constexpr int32 ALWAYS_HAS_SPELLS = 3;
		Enemy->CharacterClass = ECharacterClass::Caster;
		Enemy->EnemyKit.Pieces = {{Adapter, EItemTier::F_Tier}};
		Enemy->EnemyKit.Skills.Reset();
		Input.Pool.Reset();
		for (int32 i = 0; i < ALWAYS_HAS_SPELLS; ++i)
		{
			USpellData *Spell = i == 0 ? FireSpell : NewObject<USpellData>();
			Spell->Element = ESpellElement::Fire;
			Enemy->EnemyKit.Skills.Add(Spell);
			Input.Pool.Add(Spell);
		}
		Input.ZoneRange = {EItemTier::F_Tier, EItemTier::F_Tier};

		const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
		if (!TestEqual(TEXT("the one ring"), Kit.Pieces.Num(), 1) || !TestNotEqual(TEXT("a crystal"), Kit.Pieces[0].Crystal.Type, ECrystalType::None))
		{
			return;
		}
		TestTrue(TEXT("the crystal raised past the zone's F"), Kit.Pieces[0].Crystal.Tier > EItemTier::F_Tier);
		TestTrue(TEXT("its slots hold all three"), EnemyKitRoll::GetPieceSlots(Kit.Pieces[0]) >= ALWAYS_HAS_SPELLS);
		TestTrue(TEXT("raised only as far as needed"), EnemyKitRoll::GetPieceSlots(Kit.Pieces[0]) == ALWAYS_HAS_SPELLS);
		for (const USkillDataBase *Skill : Enemy->EnemyKit.Skills)
		{
			TestTrue(TEXT("every always-has spell on the ring"), Kit.Pieces[0].Spells.Contains(Cast<USpellData>(Skill)));
		}
	});

	It("S-119: always-has spells past one ring's per-piece limit raise the next worn ring's crystal too", [this]()
	{
		constexpr int32 PER_PIECE = 2;
		constexpr int32 ALWAYS_HAS_SPELLS = 4;
		Enemy->CharacterClass = ECharacterClass::Resonator;
		URingData *SecondRing = NewObject<URingData>();
		Enemy->EnemyKit.Pieces = {{Adapter, EItemTier::F_Tier}, {SecondRing, EItemTier::F_Tier}};
		Enemy->EnemyKit.bLimitSkillsPerPiece = true;
		Enemy->EnemyKit.MostSkillsPerPiece = PER_PIECE;
		Enemy->EnemyKit.Skills.Reset();
		Input.Pool.Reset();
		for (int32 i = 0; i < ALWAYS_HAS_SPELLS; ++i)
		{
			USpellData *Spell = NewObject<USpellData>();
			Spell->Element = ESpellElement::Fire;
			Enemy->EnemyKit.Skills.Add(Spell);
			Input.Pool.Add(Spell);
		}
		Input.ZoneRange = {EItemTier::F_Tier, EItemTier::F_Tier};

		const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
		if (!TestEqual(TEXT("both rings"), Kit.Pieces.Num(), 2))
		{
			return;
		}
		for (int32 i = 0; i < Kit.Pieces.Num(); ++i)
		{
			TestEqual(*FString::Printf(TEXT("ring %d: slots for its share"), i), EnemyKitRoll::GetPieceSlots(Kit.Pieces[i]), PER_PIECE);
			TestEqual(*FString::Printf(TEXT("ring %d: holds its share"), i), Kit.Pieces[i].Spells.Num(), PER_PIECE);
		}
	});

	It("S-116: a Refractor with a ring listed before its weapon wears the weapon, so the weapon holds the skills, not the ring", [this]()
	{
		Enemy->CharacterClass = ECharacterClass::Caster;
		Enemy->EnemyKit.Pieces = {{Adapter, EItemTier::D_Tier}, {Sword, EItemTier::D_Tier}};
		Enemy->EnemyKit.Skills = {SwordSkill};
		Input.Pool = {SwordSkill, FireSpell};
		AddExpectedMessage(TEXT("is past the gear its class wears"), EAutomationExpectedMessageFlags::Contains, 1);

		const FRolledEnemyKit Kit = EnemyKitRoll::Roll(*Enemy, Input);
		if (!TestEqual(TEXT("ring and sword"), Kit.Pieces.Num(), 2))
		{
			return;
		}
		TestTrue(TEXT("the sword (worn first) holds its skill"), Kit.Pieces[1].Abilities.Contains(SwordSkill));
		TestEqual(TEXT("the ring holds none"), Kit.Pieces[0].Spells.Num(), 0);
		TestEqual(TEXT("the slot count is the sword's only"), Kit.SlotCount, EnemyKitRoll::GetPieceSlots(Kit.Pieces[1]));
	});
}

#endif
