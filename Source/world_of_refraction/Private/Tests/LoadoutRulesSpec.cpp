// LoadoutRulesSpec.cpp
// One loadout rule set (B-028, D-073 = A): the editor check now gives the fight's answers, BD rules
// follow the character, the cleaner-only checks are reported, and unset context checks pass.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Loadout/LoadoutRules.h"
#include "Loadout/WeaponSpellRules.h"
#include "Loadout/FCombatLoadout.h"
#include "Loadout/FSavedLoadout.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SpellData.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Loadout/LoadoutConstants.h"
#include "Loadout/SpellPoolConstants.h"
#include "Equipment/Crystals/CrystalEffectTable.h"
#include "Equipment/Rings/RingData.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Character/CharacterData.h"
#include "Inventory/InventoryData.h"

namespace
{
	/** S-tier innate spells: over the innate budget at full cost, under it with the full discount. */
	constexpr int32 LOADOUT_RULES_TEST_HEAVY_INNATE_SPELLS = 4;

	/** S-tier spells in each of a BD character's two pools: together over the BD budget. */
	constexpr int32 LOADOUT_RULES_TEST_HEAVY_BD_POOL_SPELLS = 6;

	/** An F-tier evolution holds 1 spell in the fight; the old editor check allowed 6. */
	constexpr int32 LOADOUT_RULES_TEST_EVOLUTION_SPELLS = 3;

	bool AnyReasonContains(const TArray<FString> &Reasons, const TCHAR *Text)
	{
		return Reasons.ContainsByPredicate([Text](const FString &Reason) { return Reason.Contains(Text); });
	}

	USpellData *NewSpell(ESpellElement Element)
	{
		USpellData *Spell = NewObject<USpellData>(GetTransientPackage());
		Spell->Element = Element;
		Spell->Name = TEXT("Test Spell");
		return Spell;
	}

	FCombatLoadout LoadoutWithItems(std::initializer_list<FItemLoadoutSlot> Slots)
	{
		FCombatLoadout Loadout;
		Loadout.ItemSlots.Append(Slots.begin(), Slots.size());
		return Loadout;
	}

	FItemLoadoutSlot ItemSlot(ECrystalType Type, EItemTier Tier, int32 Quantity)
	{
		FItemLoadoutSlot Slot;
		Slot.CrystalId = FCrystalId(Type, Tier);
		Slot.Quantity = Quantity;
		return Slot;
	}

	/** B-354: an equipped stack big enough to have been over D-072's A/B band (2). */
	constexpr int32 SEVERAL_A_CRYSTALS = 3;

	FLoadoutRuleContext ContextFor(ECharacterClass Class)
	{
		FLoadoutRuleContext Context;
		Context.CharacterClass = Class;
		return Context;
	}

	int32 CountSTierFindings(const FCombatLoadout &Loadout, ECharacterClass Class = ECharacterClass::Generic)
	{
		int32 Count = 0;
		for (const FInvalidSlotFinding &Finding : FLoadoutRules::CollectFindings(Loadout, ContextFor(Class)))
		{
			Count += Finding.SlotType == ELoadoutSlotType::EquippedSTierCrystal ? 1 : 0;
		}
		return Count;
	}

	int32 CountTierCapFindings(const FCombatLoadout &Loadout)
	{
		int32 Count = 0;
		for (const FInvalidSlotFinding &Finding : FLoadoutRules::CollectFindings(Loadout, FLoadoutRuleContext()))
		{
			Count += Finding.SlotType == ELoadoutSlotType::UtilityCrystalTierCap ? 1 : 0;
		}
		return Count;
	}

	FCombatLoadout SwordLoadoutWithAbility(EWeaponType AbilityWeaponType)
	{
		UWeaponData *Sword = NewObject<UWeaponData>(GetTransientPackage());
		Sword->WeaponType = EWeaponType::Sword;
		UAbilityData *Ability = NewObject<UAbilityData>(GetTransientPackage());
		Ability->Name = TEXT("Test Ability");
		Ability->RequiredWeaponType = AbilityWeaponType;
		Ability->RequiredWieldMode = Sword->WieldMode;

		FCombatLoadout Loadout;
		Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
		Loadout.PrimaryWeapon.WeaponEntry = FWeaponInventoryEntry::CreateFromWeapon(Sword);
		Loadout.PrimaryWeapon.AssignedAbilities.Add(Ability);
		return Loadout;
	}
}

BEGIN_DEFINE_SPEC(FLoadoutRulesSpec, "WoR.Loadout.Rules",
				  EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLoadoutRulesSpec)

void FLoadoutRulesSpec::Define()
{
	Describe("the editor check", [this]()
	{
		It("caps evolution spells by the evolution's tier, as the fight does", [this]()
		{
			UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
			Evolution->Tier = EItemTier::F_Tier;
			FSavedLoadout Saved;
			Saved.RequiredClass = ECharacterClass::Generic;
			Saved.PrimarySlotType = EPrimarySlotType::Evolution;
			Saved.PrimaryEvolution = Evolution;
			for (int32 i = 0; i < LOADOUT_RULES_TEST_EVOLUTION_SPELLS; ++i)
			{
				Saved.EvolutionSpells.Add(FSpellRef(NewSpell(ESpellElement::Fire)));
			}

			TestTrue(TEXT("now flagged"), AnyReasonContains(Saved.GetValidationErrors(), TEXT("Too many evolution spells")));
		});

		It("lets an evolution carry exactly its tier's spell count (D-039)", [this]()
		{
			UEvolutionItemData *Evolution = NewObject<UEvolutionItemData>(GetTransientPackage());
			Evolution->Tier = EItemTier::C_Tier;
			FSavedLoadout Saved;
			Saved.RequiredClass = ECharacterClass::Generic;
			Saved.PrimarySlotType = EPrimarySlotType::Evolution;
			Saved.PrimaryEvolution = Evolution;
			const int32 TierCount = CrystalEffectTable::SlotsForContainerTier(Evolution->Tier);
			for (int32 i = 0; i < TierCount; ++i)
			{
				Saved.EvolutionSpells.Add(FSpellRef(NewSpell(ESpellElement::Fire)));
			}
			TestFalse(TEXT("at the count: passes"), AnyReasonContains(Saved.GetValidationErrors(), TEXT("Too many evolution spells")));
			Saved.EvolutionSpells.Add(FSpellRef(NewSpell(ESpellElement::Fire)));
			TestTrue(TEXT("one over: refused"), AnyReasonContains(Saved.GetValidationErrors(), TEXT("Too many evolution spells")));
		});

		It("caps an evolution attached to a weapon or ring by its own tier, not the holder's (Q-147 = B)", [this]()
		{
			FRuntimeAttachedItem Attached;
			Attached.Kind = EAttachedItemKind::Evolution;
			Attached.Evolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			for (const EItemTier Tier : {EItemTier::F_Tier, EItemTier::S_Tier})
			{
				Attached.Evolution.Tier = Tier;
				TestEqual(TEXT("weapon: the evolution's tier count"),
						  CrystalEffectTable::ResolveSpellSlotCap(Attached, LoadoutConstants::MAX_SPELL_SLOTS),
						  CrystalEffectTable::SlotsForContainerTier(Tier));
				TestEqual(TEXT("ring: the evolution's tier count"),
						  CrystalEffectTable::ResolveSpellSlotCap(Attached, LoadoutConstants::MAX_RING_SPELLS),
						  CrystalEffectTable::SlotsForContainerTier(Tier));
			}
			TestTrue(TEXT("an F evolution holds fewer than the weapon ceiling"),
					 CrystalEffectTable::SlotsForContainerTier(EItemTier::F_Tier) < LoadoutConstants::MAX_SPELL_SLOTS);
		});

		It("lists only an F evolution's spell count on an S weapon; an S ring lists the evolution's too (Q-147, D-226)", [this]()
		{
			FRuntimeAttachedItem Attached;
			Attached.Kind = EAttachedItemKind::Evolution;
			Attached.Evolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			Attached.Evolution.Tier = EItemTier::F_Tier;
			Attached.Evolution.CurrentDurability = 1; // intact: a broken one offers no spells (D-083)
			const int32 FCount = CrystalEffectTable::SlotsForContainerTier(EItemTier::F_Tier);
			TestTrue(TEXT("the S holder alone would hold more"), CrystalEffectTable::SlotsForContainerTier(EItemTier::S_Tier) > FCount);

			FWeaponLoadoutEntry Weapon;
			Weapon.WeaponEntry.Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Weapon.WeaponEntry.Tier = EItemTier::S_Tier;
			Weapon.WeaponEntry.AttachedItem = Attached;
			FRingLoadoutEntry Ring;
			Ring.RingEntry.Ring = NewObject<URingData>(GetTransientPackage());
			Ring.RingEntry.Tier = EItemTier::S_Tier;
			Ring.RingEntry.AttachedItem = Attached;
			for (int32 i = 0; i < LoadoutConstants::MAX_SPELL_SLOTS; ++i)
			{
				Weapon.WeaponEntry.SpellPicks.Add(NewSpell(ESpellElement::Fire)); // B-518: the lists are the picks
				Ring.RingEntry.SpellPicks.Add(NewSpell(ESpellElement::Fire));
			}

			WeaponSpellRules::FScopedWeaponSpells OldWeaponSpells(true); // B-098: the old weapon-spell path, until the sweep
			TestEqual(FString::Printf(TEXT("weapon lists the evolution's count: got %d"), Weapon.GetAllSpells().Num()), Weapon.GetAllSpells().Num(), FCount);
			// D-226 (3): a ring's count comes from its socket, the F evolution, not the built average.
			TestEqual(FString::Printf(TEXT("ring lists the evolution's count: got %d"), Ring.GetAllSpells().Num()), Ring.GetAllSpells().Num(), FCount);
			TestEqual(FString::Printf(TEXT("ring offers the evolution's count to fill: got %d"), Ring.GetCustomizableSpellCount()), Ring.GetCustomizableSpellCount(), FCount);
		});

		It("uses BD rules when the character is BD, whatever pools are authored", [this]()
		{
			FSavedLoadout Saved;
			Saved.RequiredClass = ECharacterClass::Caster;
			Saved.InnateSpells.Add(FSpellRef(NewSpell(ESpellElement::Fire)));

			TestTrue(TEXT("BD character: a Fire spell in the Darkness pool is flagged"), Saved.GetValidationErrors(true).Num() > 0);
			TestEqual(TEXT("ordinary character: fine"), Saved.GetValidationErrors(false).Num(), 0);
		});

		It("weighs spells with the owning character's authored discount (D-080 = D)", [this]()
		{
			FSavedLoadout Saved;
			Saved.RequiredClass = ECharacterClass::Caster;
			for (int32 i = 0; i < LOADOUT_RULES_TEST_HEAVY_INNATE_SPELLS; ++i)
			{
				USpellData *Spell = NewSpell(ESpellElement::Fire);
				Spell->Tier = EItemTier::S_Tier;
				Saved.InnateSpells.Add(FSpellRef(Spell));
			}
			UCharacterData *Master = NewObject<UCharacterData>(GetTransientPackage());
			Master->WorldMindLevel = SpellPoolConstants::SPELL_DISCOUNT_MIND_THRESHOLD;
			Master->WorldBodyLevel = SpellPoolConstants::SPELL_DISCOUNT_BODY_THRESHOLD;
			Master->WorldSpiritLevel = SpellPoolConstants::SPELL_DISCOUNT_SPIRIT_THRESHOLD;

			TestTrue(TEXT("no character: over the budget"), AnyReasonContains(Saved.GetValidationErrors(false), TEXT("Innate spell budget exceeded")));
			TestFalse(TEXT("a high-stat owner: fits"), AnyReasonContains(Saved.GetValidationErrors(false, Master->GetAuthoredSpellDiscount()), TEXT("Innate spell budget exceeded")));
		});

		It("warns, not errors, about the spell budget for an inventory on its own (Q-161 = D)", [this]()
		{
			UInventoryData *Inventory = NewObject<UInventoryData>(GetTransientPackage());
			FSavedLoadout Heavy;
			Heavy.RequiredClass = ECharacterClass::Caster;
			for (int32 i = 0; i < LOADOUT_RULES_TEST_HEAVY_INNATE_SPELLS; ++i)
			{
				USpellData *Spell = NewSpell(ESpellElement::Fire);
				Spell->Tier = EItemTier::S_Tier;
				Heavy.InnateSpells.Add(FSpellRef(Spell));
				Inventory->Spells.Add(Spell);
			}
			FSavedLoadout Broken;
			Broken.RequiredClass = ECharacterClass::Generic;
			Broken.PrimarySlotType = EPrimarySlotType::Weapon;
			Inventory->SavedLoadouts = {Heavy, Broken};

			TArray<FString> Errors;
			TArray<FString> Warnings;
			Inventory->GetStandaloneValidation(Errors, Warnings);
			TestTrue(TEXT("budget is a warning"), AnyReasonContains(Warnings, TEXT("Innate spell budget exceeded")));
			TestFalse(TEXT("budget is no error"), AnyReasonContains(Errors, TEXT("Innate spell budget exceeded")));
			TestTrue(TEXT("other problems stay errors"), AnyReasonContains(Errors, TEXT("no weapon assigned")));
			TestFalse(TEXT("and are not repeated as warnings"), AnyReasonContains(Warnings, TEXT("no weapon assigned")));
		});

		It("warns, not errors, about the Broken Darkness spell budget on its own too", [this]()
		{
			UInventoryData *Inventory = NewObject<UInventoryData>(GetTransientPackage());
			FSavedLoadout Heavy;
			Heavy.RequiredClass = ECharacterClass::Caster;
			FSavedBDElementSpellPool FirePool;
			FirePool.Element = ESpellElement::Fire;
			for (int32 i = 0; i < LOADOUT_RULES_TEST_HEAVY_BD_POOL_SPELLS; ++i)
			{
				USpellData *Dark = NewSpell(ESpellElement::Darkness);
				USpellData *Fire = NewSpell(ESpellElement::Fire);
				Dark->Tier = EItemTier::S_Tier;
				Fire->Tier = EItemTier::S_Tier;
				Heavy.InnateSpells.Add(FSpellRef(Dark));
				FirePool.Spells.Add(FSpellRef(Fire));
				Inventory->Spells.Append({Dark, Fire});
			}
			Heavy.BDSpellPools = {FirePool};
			Inventory->SavedLoadouts = {Heavy};

			TArray<FString> Errors;
			TArray<FString> Warnings;
			Inventory->GetStandaloneValidation(Errors, Warnings);
			TestTrue(TEXT("BD budget is a warning"), AnyReasonContains(Warnings, TEXT("Broken Darkness spell budget exceeded")));
			TestFalse(TEXT("BD budget is no error"), AnyReasonContains(Errors, TEXT("Broken Darkness spell budget exceeded")));
		});

		It("still reports what only an authored loadout can get wrong", [this]()
		{
			FSavedLoadout Saved;
			Saved.RequiredClass = ECharacterClass::Generic;
			Saved.PrimarySlotType = EPrimarySlotType::Weapon;
			TestTrue(TEXT("weapon slot with no weapon"), AnyReasonContains(Saved.GetValidationErrors(), TEXT("no weapon assigned")));
		});
	});

	Describe("the shared rules", [this]()
	{
		It("report an ability for the wrong weapon type (once a cleaner-only check)", [this]()
		{
			const TArray<FInvalidSlotFinding> Findings = FLoadoutRules::CollectFindings(SwordLoadoutWithAbility(EWeaponType::Spear), FLoadoutRuleContext());
			TestEqual(TEXT("one finding"), Findings.Num(), 1);
			if (Findings.Num() == 1)
			{
				TestEqual(TEXT("on the weapon ability"), Findings[0].SlotType, ELoadoutSlotType::WeaponAbility);
				TestTrue(TEXT("clearable"), Findings[0].bClearable);
			}
		});

		It("pass a coherent loadout, and check ownership only when the context can", [this]()
		{
			const FCombatLoadout Loadout = SwordLoadoutWithAbility(EWeaponType::Sword);
			TestEqual(TEXT("no context checks: clean"), FLoadoutRules::CollectFindings(Loadout, FLoadoutRuleContext()).Num(), 0);

			FLoadoutRuleContext Owning;
			Owning.OwnsWeapon = [](const UWeaponData *) { return false; };
			Owning.KnowsAbility = [](const UAbilityData *) { return false; };
			const TArray<FString> Reasons = FLoadoutRules::ToReasons(FLoadoutRules::CollectFindings(Loadout, Owning));
			TestTrue(TEXT("weapon not owned"), AnyReasonContains(Reasons, TEXT("Primary weapon not in inventory")));
			TestTrue(TEXT("ability not learned"), AnyReasonContains(Reasons, TEXT("not learned")));
		});
	});

	Describe("the spell cap (B-196)", [this]()
	{
		// An S holder with an intact F evolution: the fight keeps the F count and drops the rest.
		auto FEvolution = []()
		{
			FRuntimeAttachedItem Attached;
			Attached.Kind = EAttachedItemKind::Evolution;
			Attached.Evolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			Attached.Evolution.Tier = EItemTier::F_Tier;
			Attached.Evolution.CurrentDurability = 1;
			return Attached;
		};
		auto CountOverCap = [](const FCombatLoadout &Loadout, ELoadoutSlotType Type)
		{
			int32 Count = 0;
			for (const FInvalidSlotFinding &Finding : FLoadoutRules::CollectFindings(Loadout, FLoadoutRuleContext()))
			{
				Count += Finding.SlotType == Type && Finding.bClearable && Finding.Reason.Contains(TEXT("over the holder's spell cap")) ? 1 : 0;
			}
			return Count;
		};
		const int32 FCount = CrystalEffectTable::SlotsForContainerTier(EItemTier::F_Tier);

		It("never reports a spell over the cap: the one list holds only its slots (B-518)", [this, FEvolution, CountOverCap, FCount]()
		{
			WeaponSpellRules::FScopedWeaponSpells OldWeaponSpells(true); // B-098: the old weapon-spell path, until the sweep
			FCombatLoadout Loadout;
			Loadout.PrimarySlotType = EPrimarySlotType::Weapon;
			Loadout.PrimaryWeapon.WeaponEntry.Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Loadout.PrimaryWeapon.WeaponEntry.Tier = EItemTier::S_Tier;
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem = FEvolution();
			FCombatLoadout RingLoadout;
			RingLoadout.PrimarySlotType = EPrimarySlotType::Ring;
			RingLoadout.PrimaryRing.RingEntry.Ring = NewObject<URingData>(GetTransientPackage());
			RingLoadout.PrimaryRing.RingEntry.Tier = EItemTier::S_Tier;
			RingLoadout.PrimaryRing.RingEntry.AttachedItem = FEvolution();
			for (int32 i = 0; i < LoadoutConstants::MAX_SPELL_SLOTS; ++i)
			{
				Loadout.PrimaryWeapon.WeaponEntry.SpellPicks.Add(NewSpell(ESpellElement::Fire));
				RingLoadout.PrimaryRing.RingEntry.SpellPicks.Add(NewSpell(ESpellElement::Fire));
			}
			TestEqual(TEXT("the weapon lists the evolution's count"), Loadout.PrimaryWeapon.GetAllSpells().Num(), FCount);
			TestEqual(TEXT("the ring lists the evolution's count (D-226)"), RingLoadout.PrimaryRing.GetAllSpells().Num(), FCount);
			TestEqual(TEXT("no weapon finding"), CountOverCap(Loadout, ELoadoutSlotType::WeaponSpell), 0);
			TestEqual(TEXT("no ring finding"), CountOverCap(RingLoadout, ELoadoutSlotType::RingSpell), 0);
		});
	});

	Describe("one S-tier crystal used as an item per battle loadout (B-354, D-143, D-280)", [this]()
	{
		It("allows one S gem as an item and several A crystals, with an S crystal in a socket beside them", [this]()
		{
			FCombatLoadout Loadout = SwordLoadoutWithAbility(EWeaponType::Sword);
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal.Id = FCrystalId(ECrystalType::Garnet, EItemTier::S_Tier);
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Emerald, EItemTier::S_Tier, 1));
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Sapphire, EItemTier::A_Tier, SEVERAL_A_CRYSTALS));
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Citrine, EItemTier::A_Tier, SEVERAL_A_CRYSTALS));
			TestEqual(TEXT("the one S used as an item counts; the socketed S doesn't (D-280)"),
					  FLoadoutRules::CountEquippedSTierCrystals(Loadout, ECharacterClass::Generic), LoadoutConstants::MAX_EQUIPPED_S_TIER_CRYSTALS);
			TestEqual(TEXT("no S finding"), CountSTierFindings(Loadout), 0);
			TestEqual(TEXT("the D-072 bands are gone"), CountTierCapFindings(Loadout), 0);
		});

		It("refuses a second S gem as an item, and clears it from the item slots", [this]()
		{
			FCombatLoadout Loadout = SwordLoadoutWithAbility(EWeaponType::Sword);
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal.Id = FCrystalId(ECrystalType::Garnet, EItemTier::S_Tier);
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Sapphire, EItemTier::S_Tier, 1));
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Citrine, EItemTier::S_Tier, 1));
			TestEqual(TEXT("a second S item is reported"), CountSTierFindings(Loadout), 1);
			const TArray<FInvalidSlotFinding> Findings = FLoadoutRules::CollectFindings(Loadout, FLoadoutRuleContext());
			const FInvalidSlotFinding *Found = Findings.FindByPredicate([](const FInvalidSlotFinding &F) { return F.SlotType == ELoadoutSlotType::EquippedSTierCrystal; });
			if (!TestNotNull(TEXT("the finding"), Found)) return;
			TestTrue(TEXT("clearable: the gems are in the item slots"), Found->bClearable);
			FLoadoutRules::TrimSTierItemCrystals(Loadout, ECharacterClass::Generic);
			TestEqual(TEXT("the last S gem is cleared"), CountSTierFindings(Loadout), 0);
			TestEqual(TEXT("the first stays"), Loadout.ItemSlots[0].Quantity, 1);
			TestEqual(TEXT("the second is gone"), Loadout.ItemSlots[1].Quantity, 0);
			TestTrue(TEXT("the socketed S crystal stays"),
					 Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal.Id.Tier == EItemTier::S_Tier);
		});

		It("D-280: doesn't count S crystals in sockets (gem, stone, fusion half, evolution, the evolution seat), nor S stones as items", [this]()
		{
			FCombatLoadout Loadout = SwordLoadoutWithAbility(EWeaponType::Sword);
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal.Id = FCrystalId(ECrystalType::Garnet, EItemTier::S_Tier);
			Loadout.PrimaryWeapon.WeaponEntry.StoneSocket.Kind = EAttachedItemKind::AugmentStone;
			Loadout.PrimaryWeapon.WeaponEntry.StoneSocket.Crystal.Id = FCrystalId(ECrystalType::DamageStone, EItemTier::S_Tier);
			Loadout.SecondarySlotType = ESecondarySlotType::Weapon;
			Loadout.SecondaryWeapon.WeaponEntry.Weapon = NewObject<UWeaponData>(GetTransientPackage());
			Loadout.SecondaryWeapon.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Fusion;
			Loadout.SecondaryWeapon.WeaponEntry.AttachedItem.Fusion.Id.HalfA = FCrystalId(ECrystalType::Garnet, EItemTier::A_Tier);
			Loadout.SecondaryWeapon.WeaponEntry.AttachedItem.Fusion.Id.HalfB = FCrystalId(ECrystalType::Sapphire, EItemTier::S_Tier);
			FRingLoadoutEntry Adapter;
			Adapter.RingEntry.Ring = NewObject<URingData>(GetTransientPackage());
			Adapter.RingEntry.AttachedItem.Kind = EAttachedItemKind::Evolution;
			Adapter.RingEntry.AttachedItem.Evolution.Tier = EItemTier::S_Tier;
			Loadout.RingLoadout = {Adapter};
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::DamageStone, EItemTier::S_Tier, SEVERAL_A_CRYSTALS));
			for (const ECharacterClass Class : {ECharacterClass::Generic, ECharacterClass::Resonator, ECharacterClass::Caster})
			{
				TestEqual(FString::Printf(TEXT("class %d: no S counted"), static_cast<int32>(Class)), FLoadoutRules::CountEquippedSTierCrystals(Loadout, Class), 0);
				TestEqual(FString::Printf(TEXT("class %d: no S finding"), static_cast<int32>(Class)), CountSTierFindings(Loadout, Class), 0);
			}
			Loadout.PrimarySlotType = EPrimarySlotType::Evolution;
			Loadout.PrimaryEvolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			Loadout.PrimaryEvolution.Tier = EItemTier::S_Tier;
			TestEqual(TEXT("the S evolution seat doesn't count"), FLoadoutRules::CountEquippedSTierCrystals(Loadout, ECharacterClass::Generic), 0);
		});

		It("D-280 (Crown's PIE): an entry holding only an S evolution reports no S finding", [this]()
		{
			FCombatLoadout Loadout;
			Loadout.PrimarySlotType = EPrimarySlotType::Evolution;
			Loadout.PrimaryEvolution.Item = NewObject<UEvolutionItemData>(GetTransientPackage());
			Loadout.PrimaryEvolution.Tier = EItemTier::S_Tier;
			TestEqual(TEXT("the S evolution seat isn't counted"), FLoadoutRules::CountEquippedSTierCrystals(Loadout, ECharacterClass::Generic), 0);
			TestEqual(TEXT("no S finding"), CountSTierFindings(Loadout), 0);
		});

		It("counts each S gem used as an item for every class, a pouch member's none", [this]()
		{
			FCombatLoadout Loadout = SwordLoadoutWithAbility(EWeaponType::Sword);
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Citrine, EItemTier::S_Tier, SEVERAL_A_CRYSTALS));
			for (const ECharacterClass Class : {ECharacterClass::Generic, ECharacterClass::Resonator, ECharacterClass::Caster})
			{
				TestEqual(FString::Printf(TEXT("class %d: the stack counts"), static_cast<int32>(Class)), FLoadoutRules::CountEquippedSTierCrystals(Loadout, Class), SEVERAL_A_CRYSTALS);
				TestEqual(FString::Printf(TEXT("class %d: reported"), static_cast<int32>(Class)), CountSTierFindings(Loadout, Class), 1);
			}
			FLoadoutRuleContext Pouch;
			Pouch.bItemsInPouch = true;
			const TArray<FInvalidSlotFinding> Findings = FLoadoutRules::CollectFindings(Loadout, Pouch);
			TestFalse(TEXT("a pouch member's item slots hold no items (B-313b): no S finding"),
					  Findings.ContainsByPredicate([](const FInvalidSlotFinding &F) { return F.SlotType == ELoadoutSlotType::EquippedSTierCrystal; }));
		});

		It("trims an S stack in the item slots down to the cap", [this]()
		{
			FCombatLoadout Loadout = SwordLoadoutWithAbility(EWeaponType::Sword);
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Kind = EAttachedItemKind::Crystal;
			Loadout.PrimaryWeapon.WeaponEntry.AttachedItem.Crystal.Id = FCrystalId(ECrystalType::Garnet, EItemTier::S_Tier);
			Loadout.ItemSlots.Add(ItemSlot(ECrystalType::Sapphire, EItemTier::S_Tier, SEVERAL_A_CRYSTALS));
			FLoadoutRules::TrimSTierItemCrystals(Loadout, ECharacterClass::Generic);
			TestEqual(TEXT("the cap's worth stays (the socketed S takes no room)"), Loadout.ItemSlots[0].Quantity, LoadoutConstants::MAX_EQUIPPED_S_TIER_CRYSTALS);
			TestEqual(TEXT("within the cap"), FLoadoutRules::CountEquippedSTierCrystals(Loadout, ECharacterClass::Generic), LoadoutConstants::MAX_EQUIPPED_S_TIER_CRYSTALS);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
