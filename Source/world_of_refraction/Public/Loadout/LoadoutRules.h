// D-073

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Loadout/LoadoutConstants.h"
#include "LoadoutRules.generated.h"

struct FCombatLoadout;
struct FCrystalId;
struct FLoadoutSlot;
struct FRuntimeAttachedItem;
struct FSavedLoadout;
class UWeaponData;
class URingData;
class UEvolutionItemData;
class UAbilityData;
class USpellData;

/** Discriminates which loadout slot an FInvalidSlotFinding refers to. */
UENUM()
enum class ELoadoutSlotType : uint8
{
	None,
	PrimaryWeapon,
	PrimaryRing,
	PrimaryEvolution,
	SecondaryWeapon,
	ResonatorRing,
	InnateSpell,
	WeaponAbility,
	WeaponSpell,
	RingSpell,
	BDPoolSpell,
	// Category findings — bClearable, but cleared by re-derived rules rather
	// than nulling one addressable slot.
	EvolutionOverflow,
	RingOverflow,
	DuplicateItems,
	// B-159: dropped like the category findings above. AbilityOverflow: SlotIndex 0 primary /
	// 1 secondary weapon, SubIndex 0 abilities / 1 augment stone abilities. ItemSlot: a quantity
	// out of range (clamped). UtilityCrystalTierCap: too many utility crystals in a tier band (OBSOLETE (B-354):
	// D-143 retired the bands; nothing reports it). EquippedSTierCrystal (B-354, D-143, D-280): more than one S-tier crystal
	// used as an item (the item slots; socketed crystals don't count); clearable (the gems there are trimmed).
	AbilityOverflow,
	ItemSlot,
	UtilityCrystalTierCap,
	EquippedSTierCrystal,
	// The Refractor's budget finding: its one item's augment stone is dropped (back to the inventory, Q-159 = A) to get under 2. (D-206)
	PrimaryStone,
	// A weapon set's off hand that may not be there (a pair WeaponSetRules::CheckPair refuses, or a set on a class other than Generic); cleared by emptying the off hand. (D-209)
	OffHandWeapon,
	// An evolution on gear its class may not put one on (a Resonator's weapon, a Generic's adapter); cleared by taking the evolution off. (D-210)
	GearEvolution,
	// A pick in a gem ability slot whose element the gem doesn't take. (Q-098)
	WeaponGemSkill
};

/** One actionable validation finding, produced by FLoadoutRules — the structured counterpart to the human-readable strings from GetValidationErrors. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FInvalidSlotFinding
{
	GENERATED_BODY()

	UPROPERTY()
	ELoadoutSlotType SlotType = ELoadoutSlotType::None;

	/** Index within the slot category (ability index, spell index, ring index). -1 for non-indexed / single slots (primary weapon, primary ring, etc.). */
	UPROPERTY()
	int32 SlotIndex = 0;

	/** Secondary index for nested slots. For RingSpell: the spell index within
	 *  the ring's AssignedSpells. -1 when unused. */
	UPROPERTY()
	int32 SubIndex = -1;

	UPROPERTY()
	FString Reason;

	UPROPERTY()
	bool bClearable = true;
};

namespace LoadoutAbilityOverflowIndex
{
	constexpr int32 PRIMARY_WEAPON = 0;
	constexpr int32 SECONDARY_WEAPON = 1;
	constexpr int32 ABILITIES = 0;
}

namespace LoadoutGearEvolutionIndex
{
	constexpr int32 PRIMARY_WEAPON = -1;
	constexpr int32 PRIMARY_RING = -2;
}

struct WORLD_OF_REFRACTION_API FLoadoutRuleContext
{
	ECharacterClass CharacterClass = ECharacterClass::Generic;

	// D-073
	bool bBrokenDarkness = false;

	int32 SpellDiscount = 0;

	// Q-161
	bool bCheckSpellBudget = true;

	// D-240 (S-59): a party member's budget from its pillar levels; unset, the full 24 (48 for Broken Darkness)
	TOptional<int32> SpellBudget;

	// D-111, Q-313b
	bool bItemsInPouch = false;

	TFunction<bool(const UWeaponData *)> OwnsWeapon;
	TFunction<bool(const URingData *)> OwnsRing;
	TFunction<bool(const UEvolutionItemData *)> OwnsEvolution;
	TFunction<bool(const UAbilityData *)> KnowsAbility;
	TFunction<bool(const USpellData *)> KnowsSpell;
	TFunction<bool(ESpellElement)> CanCastElement;
};

// D-110, D-287
struct FLoadoutClassLimits
{
	int32 Budget = 0;
	int32 MaxItems = 0;
	int32 MaxWeapons = 0;
	int32 MaxAdapters = 0;
	// D-287
	int32 WeaponCost = 0;
	int32 AdapterCost = 0;
};

namespace LoadoutClassTable
{
	constexpr int32 NO_LIMIT = INDEX_NONE;

	// D-287
	constexpr FLoadoutClassLimits REFRACTOR{LoadoutConstants::LOADOUT_TOTAL_BUDGET, 1, 1, 1, LoadoutConstants::REFRACTOR_GEAR_COST,
											 LoadoutConstants::REFRACTOR_GEAR_COST};
	constexpr FLoadoutClassLimits GENERIC{LoadoutConstants::LOADOUT_TOTAL_BUDGET, LoadoutConstants::MAX_GENERIC_LOADOUT_ITEMS, 2, 1,
										   LoadoutConstants::GENERIC_WEAPON_COST, LoadoutConstants::GENERIC_ADAPTER_COST};
	// CL-10
	constexpr FLoadoutClassLimits RESONATOR{LoadoutConstants::LOADOUT_TOTAL_BUDGET, NO_LIMIT, 1, LoadoutConstants::MAX_RESONATOR_ADAPTERS,
											 LoadoutConstants::RESONATOR_WEAPON_COST, LoadoutConstants::RESONATOR_ADAPTER_COST};

	inline FLoadoutClassLimits Get(ECharacterClass Class)
	{
		switch (Class)
		{
		case ECharacterClass::Caster:
			return REFRACTOR;
		case ECharacterClass::Resonator:
			return RESONATOR;
		case ECharacterClass::Generic:
		default:
			return GENERIC;
		}
	}
}

struct WORLD_OF_REFRACTION_API FLoadoutRules
{
	// D-287
	static int32 SlotCost(const FLoadoutSlot &Slot, ECharacterClass Class);

	// D-287
	static int32 AttachmentCost(const FRuntimeAttachedItem &Attached);

	static int32 NonAdapterCost(const FCombatLoadout &Loadout, ECharacterClass Class);

	// D-110
	static TArray<FInvalidSlotFinding> CollectClassLimitFindings(const FCombatLoadout &Loadout, ECharacterClass Class);

	static TArray<FInvalidSlotFinding> CollectFindings(const FCombatLoadout &Loadout, const FLoadoutRuleContext &Context);

	static TArray<FString> CollectAuthoredShapeErrors(const FSavedLoadout &Saved);

	static TArray<FString> ToReasons(const TArray<FInvalidSlotFinding> &Findings);

	// D-143, Q-354, D-280
	static int32 CountEquippedSTierCrystals(const FCombatLoadout &Loadout, ECharacterClass Class);

	// D-280
	static void TrimSTierItemCrystals(FCombatLoadout &Loadout, ECharacterClass Class);

	// OBSOLETE (B-354, D-143): drops utility crystals from the item slots until every D-072 band is within its cap.
	static void TrimUtilityCrystalsToTierCaps(FCombatLoadout &Loadout);

	// OBSOLETE (B-354, D-143): the D-072 utility-crystal tier band an item counts toward, or INDEX_NONE.
	static int32 GetUtilityBandIndex(const FCrystalId &Id);

	// OBSOLETE (B-354, D-143): the D-072 band's cap; 0 for INDEX_NONE or an unknown index.
	static int32 GetUtilityBandCap(int32 BandIndex);
};
