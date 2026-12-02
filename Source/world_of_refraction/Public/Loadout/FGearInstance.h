// D-110

#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "FGearInstance.generated.h"

class UEquipmentDataBase;
class UWeaponData;
class URingData;
class USpellData;
struct FWeaponInventoryEntry;
struct FRingInventoryEntry;

/** What a piece of gear is. Append-only (saved, B-308). Adapter = today's ring (D-107). */
UENUM(BlueprintType)
enum class EGearKind : uint8
{
	Weapon = 0,
	Adapter = 1
};

class UAbilityData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FGearInstance
{
	GENERATED_BODY()

	/** The template: a UWeaponData for a weapon, a URingData for an adapter. Read-only outside C++ so it can't
	 *  disagree with Kind (both are set together by the From* converters). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gear")
	TObjectPtr<UEquipmentDataBase> Asset = nullptr;

	/** Set from the asset's class when built; stored so a save can say what it holds. */
	UPROPERTY(BlueprintReadOnly, Category = "Gear")
	EGearKind Kind = EGearKind::Weapon;

	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	int32 InstanceID = 0;

	/** The owned instance (B-085: owned is the truth); invalid for a loadout-inflated copy. */
	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	FGuid PersistentID;

	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	EItemTier Tier = EItemTier::F_Tier;

	UPROPERTY(BlueprintReadOnly, Category = "Identity")
	EItemQuality Quality = EItemQuality::F_Quality;

	/** The attachment lives on the item and travels with it; the slot only references the item. (D-110) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	FRuntimeAttachedItem AttachedItem;

	/** The stone socket, mirrored from the entry. (D-141) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	FRuntimeAttachedItem StoneSocket;

	/** Mirrored from the entry (granted built; whether its own crystal may come out). (D-231) */
	UPROPERTY(BlueprintReadOnly, Category = "Gear")
	bool bPrebuilt = false;

	UPROPERTY(BlueprintReadOnly, Category = "Gear")
	bool bCrystalRemovable = false;

	/** Mirrored from a weapon entry: a Gate starting set's weapon (D-305). */
	UPROPERTY(BlueprintReadOnly, Category = "Gear")
	bool bGateStarter = false;

	/** OBSOLETE (D-224, B-517; deleted in stage 6): the picks live on the worn entry (FLoadoutSlot), so an owned piece's
	 *  are empty. B-351 (D-145): a weapon's skill-slot picks and whether its one list is active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	TArray<TObjectPtr<UAbilityData>> SkillPicks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	bool bSkillSlotsActive = false;

	/** An adapter's spells (a weapon's go when B-098 lands, D-027). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	TArray<TObjectPtr<USpellData>> AssignedSpells;

	/** OBSOLETE (D-224, B-517; deleted in stage 6), as SkillPicks. B-351d (D-145): the crystal's one spell list. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	TArray<TObjectPtr<USpellData>> SpellPicks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gear")
	bool bSpellSlotsActive = false;

	UPROPERTY(BlueprintReadWrite, Category = "Rolls")
	FEquipmentStatBonus StatBonus;

	UPROPERTY(BlueprintReadWrite, Category = "Rolls")
	FResistanceBonus ResistanceBonus;

	UPROPERTY(BlueprintReadWrite, Category = "Rolls")
	int32 StatPool = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Rolls")
	int32 StatMaxPool = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Rolls")
	int32 ResistancePool = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Rolls")
	int32 ResistanceMaxPool = 0;

	bool IsValid() const { return Asset != nullptr; }
	bool IsWeapon() const { return Kind == EGearKind::Weapon; }
	bool IsAdapter() const { return Kind == EGearKind::Adapter; }
	bool HasAttachment() const { return !AttachedItem.IsEmpty(); }

	UWeaponData *GetWeapon() const;
	URingData *GetAdapter() const;

	// CL-24, D-110
	ESpellElement GetElement() const;

	static FGearInstance FromWeaponEntry(const FWeaponInventoryEntry &Entry);
	static FGearInstance FromRingEntry(const FRingInventoryEntry &Entry);

	FWeaponInventoryEntry ToWeaponEntry() const;
	FRingInventoryEntry ToRingEntry() const;

	FString GetGearString() const;
};
