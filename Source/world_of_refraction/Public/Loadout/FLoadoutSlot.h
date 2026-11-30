// D-110

#pragma once

#include "CoreMinimal.h"
#include "Loadout/FGearInstance.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "FLoadoutSlot.generated.h"

class UAbilityData;
class USkillDataBase;
class USpellData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FLoadoutSlot
{
	GENERATED_BODY()

	/** THE TRUTH (D-111, B-085): the owned item this slot holds, by its GUID; invalid only for an asset-built slot.
	 *  A slot never owns gear: an item that is gone or worn elsewhere leaves the slot empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	FGuid GearID;

	/** The second piece of a same-type pair (D-209 weapon sets); invalid for a piece alone. Replaces the old fields' off hands once the readers move (stage 2). (D-221) */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	FGuid OffHandID;

	/** A DERIVED cache of the owned item GearID names (today copied from the old loadout entry). */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	FGearInstance Gear;

	/** The weapon entry's skill picks, slot by slot (null = an empty slot). (D-224) */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	TArray<TObjectPtr<UAbilityData>> AssignedAbilities;

	/** The entry's spell picks, slot by slot, for a weapon's or an adapter's crystal. (D-224) */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	TArray<TObjectPtr<USpellData>> SpellOverrides;

	/** Weapon only: the per-loadout attack override. */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	TObjectPtr<USkillDataBase> OverrideAttack = nullptr;

	/** The WornGearLayout place (WornGear.h: the primary, the secondary, then the adapter loadout by index), so the old fields can be rebuilt from the slots (FCombatLoadout::RebuildLegacyFromSlots). */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	int32 Place = INDEX_NONE;

	/** A DERIVED cache of the off hand OffHandID names, as Gear is of GearID. */
	UPROPERTY(BlueprintReadOnly, Category = "Slot")
	FGearInstance OffHand;

	/** B-309d: the old weapon entry's own lists, carried so it rebuilds with no loss until the old fields go (B-309f):
	 *  OBSOLETE (B-351) the position-merge abilities, the entry's spell list and (OBSOLETE, B-392) the parry flag. */
	UPROPERTY()
	TArray<TObjectPtr<UAbilityData>> MergeAbilities;

	UPROPERTY()
	TArray<TObjectPtr<USpellData>> WeaponSpells;

	UPROPERTY()
	bool bUseWeaponParryAnimation = true;

	EGearKind Kind() const { return Gear.Kind; }
	bool IsEmpty() const { return !Gear.IsValid(); }

	static FLoadoutSlot FromWeaponLoadoutEntry(const FWeaponLoadoutEntry &Entry)
	{
		FLoadoutSlot Slot;
		Slot.Gear = FGearInstance::FromWeaponEntry(Entry.WeaponEntry);
		Slot.GearID = Slot.Gear.PersistentID;
		Slot.OffHandID = Entry.OffHandEntry.PersistentID;
		Slot.OffHand = FGearInstance::FromWeaponEntry(Entry.OffHandEntry);
		Slot.AssignedAbilities.Append(Entry.WeaponEntry.SkillPicks);
		Slot.SpellOverrides.Append(Entry.WeaponEntry.SpellPicks);
		Slot.OverrideAttack = Entry.OverrideAttack;
		Slot.MergeAbilities.Append(Entry.AssignedAbilities);
		Slot.WeaponSpells.Append(Entry.AssignedSpells);
		Slot.bUseWeaponParryAnimation = Entry.bUseWeaponParryAnimation;
		return Slot;
	}

	static FLoadoutSlot FromRingLoadoutEntry(const FRingLoadoutEntry &Entry)
	{
		FLoadoutSlot Slot;
		Slot.Gear = FGearInstance::FromRingEntry(Entry.RingEntry);
		Slot.GearID = Slot.Gear.PersistentID;
		Slot.SpellOverrides.Append(Entry.RingEntry.SpellPicks);
		return Slot;
	}

	// D-224
	FWeaponLoadoutEntry ToWeaponLoadoutEntry() const
	{
		FWeaponLoadoutEntry Entry;
		Entry.WeaponEntry = Gear.ToWeaponEntry();
		Entry.WeaponEntry.SkillPicks.Reset(AssignedAbilities.Num());
		Entry.WeaponEntry.SkillPicks.Append(AssignedAbilities);
		Entry.WeaponEntry.SpellPicks.Reset(SpellOverrides.Num());
		Entry.WeaponEntry.SpellPicks.Append(SpellOverrides);
		Entry.OffHandEntry = OffHand.ToWeaponEntry();
		Entry.OverrideAttack = OverrideAttack;
		Entry.AssignedAbilities.Append(MergeAbilities);
		Entry.AssignedSpells.Append(WeaponSpells);
		Entry.bUseWeaponParryAnimation = bUseWeaponParryAnimation;
		return Entry;
	}

	FRingLoadoutEntry ToRingLoadoutEntry() const
	{
		FRingLoadoutEntry Entry;
		Entry.RingEntry = Gear.ToRingEntry();
		Entry.RingEntry.SpellPicks.Reset(SpellOverrides.Num());
		Entry.RingEntry.SpellPicks.Append(SpellOverrides);
		return Entry;
	}
};
