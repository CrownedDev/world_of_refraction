// S-59, D-240, Q-S59

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Equipment/Crystals/CrystalInventoryComponent.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/LoadoutComponent.h"
#include "Loadout/SpellPoolConstants.h"
#include "Skills/Definitions/SpellData.h"

namespace
{
	// D-240: 3 to start, +1 per pillar point
	constexpr int32 BUDGET_AT_NOTHING = 3;
	constexpr int32 BUDGET_AT_ONES = 6;
	constexpr int32 BD_BUDGET_AT_ONE_SEVEN_ONE = 22;
	constexpr int32 POINTS_TWO_F_ONE_C = 6;
	constexpr int32 ENEMY_HEAVY_SPELLS = 4;  // 4 S spells: 28 points, over the full 24
}

BEGIN_DEFINE_SPEC(FPlayerSpellBudgetSpec, "WoR.Loadout.PlayerSpellBudget", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
	UCharacterDataComponent *Character = nullptr;
	UInventoryComponent *Inventory = nullptr;
	ULoadoutComponent *Loadout = nullptr;
	USpellData *SparkA = nullptr;
	USpellData *SparkB = nullptr;
	USpellData *Lance = nullptr;
	USpellData *Wave = nullptr;

	USpellData *NewSpell(const TCHAR *Name, EItemTier Tier)
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Name = Name;
		Spell->Tier = Tier;
		Spell->Element = ESpellElement::Generic;
		Inventory->LearnSpell(Spell);
		return Spell;
	}

	void SetLevels(int32 Mind, int32 Body, int32 Spirit)
	{
		Character->LiveWorldMind = Mind;
		Character->LiveWorldBody = Body;
		Character->LiveWorldSpirit = Spirit;
	}

	void Equip(const TArray<USpellData *> &Spells)
	{
		FCombatLoadout Worn;
		Worn.InnateSpells = Spells;
		Inventory->SavedLoadouts = {Worn};
		Inventory->ActiveLoadoutIndex = 0;
	}

	bool TryEquip(const TArray<USpellData *> &Spells, FText &OutRefusal)
	{
		return Loadout->TryChangeGear(0, [&Spells](FCombatLoadout &Changed) { Changed.InnateSpells = Spells; }, OutRefusal);
	}
END_DEFINE_SPEC(FPlayerSpellBudgetSpec)

void FPlayerSpellBudgetSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("Test world created"), TestWorld->Create());
		UCharacterData *Data = FWoRTestWorld::NewCharacterData();
		Data->Name = TEXT("Budget caster");
		Data->CharacterClass = ECharacterClass::Caster;
		AActor *Actor = TestWorld->SpawnCombatant(Data);
		if (!TestNotNull(TEXT("Caster spawned"), Actor)) return;
		FWoRTestWorld::AddComponent<UCrystalInventoryComponent>(Actor);
		FWoRTestWorld::AddComponent<UEvolutionInventoryComponent>(Actor);
		Inventory = FWoRTestWorld::AddComponent<UInventoryComponent>(Actor);
		Loadout = FWoRTestWorld::AddComponent<ULoadoutComponent>(Actor);
		Character = Actor->FindComponentByClass<UCharacterDataComponent>();
		Character->PartyMemberId = FGuid::NewGuid();
		SparkA = NewSpell(TEXT("Spark A"), EItemTier::F_Tier);
		SparkB = NewSpell(TEXT("Spark B"), EItemTier::F_Tier);
		Lance = NewSpell(TEXT("Lance"), EItemTier::C_Tier);
		Wave = NewSpell(TEXT("Wave"), EItemTier::D_Tier);
		SetLevels(0, 0, 0);
		Equip({});
	});

	AfterEach([this]()
	{
		Character = nullptr;
		Inventory = nullptr;
		Loadout = nullptr;
		TestWorld.Reset();
	});

	It("D-240: a party member's budget is 3 plus one per pillar point, up to 24", [this]()
	{
		if (!Loadout) return;
		TestEqual(TEXT("at 0 / 0 / 0"), Loadout->GetSpellBudget(), BUDGET_AT_NOTHING);
		SetLevels(1, 1, 1);
		TestEqual(TEXT("at 1 / 1 / 1"), Loadout->GetSpellBudget(), BUDGET_AT_ONES);
		SetLevels(7, 7, 7);
		TestEqual(TEXT("at 7 / 7 / 7: the full 24"), Loadout->GetSpellBudget(), SpellPoolConstants::INNATE_SPELL_BUDGET);
	});

	It("D-240: a Broken Darkness member counts 2 per point and 3 for a pillar's seventh", [this]()
	{
		if (!Loadout) return;
		Character->bIsBrokenDarkness = true;
		SetLevels(1, 7, 1);
		TestEqual(TEXT("at 1 / 7 / 1: 3 + 2 + 15 + 2"), Loadout->GetSpellBudget(), BD_BUDGET_AT_ONE_SEVEN_ONE);
		SetLevels(7, 7, 7);
		TestEqual(TEXT("at 7 / 7 / 7: the full 48"), Loadout->GetSpellBudget(), SpellPoolConstants::BD_SPELL_BUDGET);
	});

	It("D-240: someone not in the party (an enemy, fitted when its kit rolls) keeps the full 24", [this]()
	{
		if (!Loadout) return;
		Character->PartyMemberId.Invalidate();
		TestEqual(TEXT("no party member id"), Loadout->GetSpellBudget(), SpellPoolConstants::INNATE_SPELL_BUDGET);
	});

	It("Q-S59: over the budget, the spells past it are greyed and refused; the ones within stay castable", [this]()
	{
		if (!Loadout) return;
		Equip({SparkA, SparkB, Lance});
		TestEqual(TEXT("2 F spells and a C spell use 6 points"), Inventory->SavedLoadouts[0].GetSpellPointsUsed(0, false), POINTS_TWO_F_ONE_C);
		TestTrue(TEXT("the first F spell is castable"), Loadout->GetOverBudgetReason(SparkA).IsEmpty());
		TestTrue(TEXT("the second F spell is castable"), Loadout->GetOverBudgetReason(SparkB).IsEmpty());
		TestFalse(TEXT("the C spell past 3 points is greyed"), Loadout->GetOverBudgetReason(Lance).IsEmpty());
		SetLevels(1, 1, 1);
		TestTrue(TEXT("a pillar point later (budget 6) it fits again"), Loadout->GetOverBudgetReason(Lance).IsEmpty());
	});

	It("Q-S59: a spell within the budget in one place stays castable though it repeats past it", [this]()
	{
		if (!Loadout) return;
		SetLevels(1, 1, 1);
		Equip({Lance, SparkA, Lance});
		TestTrue(TEXT("the C spell fits first"), Loadout->GetOverBudgetReason(Lance).IsEmpty());
		TestTrue(TEXT("the F spell fits next"), Loadout->GetOverBudgetReason(SparkA).IsEmpty());
	});

	It("Q-S59: an enemy is never held to a budget in the fight (its kit is fitted when it rolls)", [this]()
	{
		if (!Loadout) return;
		Character->PartyMemberId.Invalidate();
		TArray<USpellData *> Heavy;
		for (int32 Index = 0; Index < ENEMY_HEAVY_SPELLS; ++Index)
		{
			Heavy.Add(NewSpell(*FString::Printf(TEXT("Heavy %d"), Index), EItemTier::S_Tier));
		}
		Equip(Heavy);
		TestTrue(TEXT("the last S spell past 24 points is still castable"), Loadout->GetOverBudgetReason(Heavy.Last()).IsEmpty());
	});

	It("Q-S59: over the budget, dropping or swapping down is allowed and spending more is refused", [this]()
	{
		if (!Loadout) return;
		Equip({SparkA, SparkB, Lance});
		FText Refusal;
		TestTrue(TEXT("a swap that spends less (C for D) is allowed"), TryEquip({SparkA, SparkB, Wave}, Refusal));
		TestTrue(TEXT("dropping a spell is allowed"), TryEquip({SparkA, SparkB}, Refusal));
		TestFalse(TEXT("adding past the budget is refused"), TryEquip({SparkA, SparkB, Lance}, Refusal));
		TestTrue(TEXT("with the budget's words"), Refusal.ToString().Contains(TEXT("spell budget")));
		TestEqual(TEXT("the loadout kept its two spells"), Inventory->SavedLoadouts[0].InnateSpells.Num(), 2);
	});
}

#endif
